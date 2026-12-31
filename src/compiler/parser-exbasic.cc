/*
 * exBASIC - BASIC compiler for the Atari 8-bit computers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>
 */

// parser-exbasic.cc: exBASIC language features.
//
// FUNC
// ----
//   FUNC Name[$|%]( [param[$|%], ...] ) [result[$|%], ...]
//     LOCAL var[$|%], ...
//     RETURN [value, ...]
//   ENDFUNC
//
// Parameters, named results and LOCAL variables are private variables of the
// function (stored with a key that can't be a BASIC name). Every call saves
// its private state in the downward-growing runtime frame area and restores
// it on exit, so nested and recursive calls share the same memory model.
//
// Calling convention:
//  - integer and string arguments are pushed in the interpreter stack, the
//    floating point arguments in the floating point stack.  The function pops
//    them into the parameters.
//  - results are stored in "result slots", private variables of the function
//    that are not saved/restored; the caller reads them right after the call.
//
// The function signatures are registered by a pre-scan of the source, so
// functions can be called before they are defined.

#include "parser-exbasic.h"
#include "peephole.h"
#include "parser-actions.h"
#include "parser.h"
#include <functional>

static int string_expr_capacity(
    const parse &s, const std::vector<codew> &code, size_t begin, size_t end,
    const std::map<std::string, unsigned> &inferred);

// Variable keys of FUNC private variables: "0<len>_<func>_<name>".  The key
// starts with a digit, so it can't be a BASIC name, and the length prefix
// makes it unique.
std::string exb_local_key(const std::string &func, const std::string &name)
{
    return "0" + std::to_string(func.size()) + "_" + func + "_" + name;
}

static std::string local_display_name(const std::string &key)
{
    if(key.empty() || key[0] != '0')
        return key;
    auto split = key.find('_');
    auto length = std::stoul(key.substr(1, split - 1));
    return key.substr(split + 1 + length + 1);
}

// Name of a variable declared with "AS", without the internal type suffix
static std::string display_typed_name(const std::string &key)
{
    auto name = local_display_name(key);
    if(!name.empty() && std::string("!#^&").find(name.back()) != std::string::npos)
        name.pop_back();
    return name;
}

// Key of a typed name: the name with its type suffix
static std::string vkey(const parse::typed_name &t);

// Result slot "n" of a function
static std::string slot_key(const std::string &func, size_t n)
{
    return exb_local_key(func, std::to_string(n) + "R");
}

std::string exb_var_key(parse &s, const std::string &name)
{
    if(!s.cur_func.empty())
    {
        auto k = exb_local_key(s.cur_func, name);
        if(s.vars.count(k))
            return k;
    }
    return name;
}

static std::string typed_scope_key(const std::string &func, const std::string &name)
{
    return "\x1f" + func + "\x1f" + name;
}

std::string exb_typed_var_key(parse &s, const std::string &name)
{
    if(!s.cur_func.empty())
    {
        auto scoped = typed_scope_key(s.cur_func, name);
        auto local = s.typed_vars.find(scoped);
        if(local != s.typed_vars.end())
            return local->second;
        // An untyped parameter or LOCAL hides the global
        if(s.vars.count(exb_local_key(s.cur_func, name)))
            return std::string();
    }
    auto global = s.typed_vars.find(name);
    return global == s.typed_vars.end() ? std::string() : global->second;
}

static std::string type_suffix(VarType t)
{
    if(t == VT_STRING)
        return "$";
    if(t == VT_FLOAT)
        return "%";
    if(t == VT_BLOB)
        return "#";
    if(t == VT_TEXT)
        return "!";
    if(t == VT_UWORD)
        return "^";
    if(t == VT_LONG)
        return "&";
    return "";
}

static std::string vkey(const parse::typed_name &t)
{
    return t.name + type_suffix(t.type);
}

static std::string type_name(VarType t)
{
    if(t == VT_STRING)
        return "string";
    if(t == VT_FLOAT)
        return "floating point";
    if(t == VT_BLOB)
        return "blob";
    if(t == VT_TEXT)
        return "text";
    if(t == VT_UWORD)
        return "uword";
    if(t == VT_LONG)
        return "long";
    return "integer";
}

static VarType parse_suffix(parse &s)
{
    if(s.peek('$'))
    {
        s.pos++;
        return VT_STRING;
    }
    if(s.peek('%'))
    {
        s.pos++;
        return VT_FLOAT;
    }
    return VT_WORD;
}

static bool at_statement_end(parse &s)
{
    s.skipws();
    if(s.eos() || s.peek(':') || s.peek('\'') || line_if_else_next(s))
        return true;
    char c = s.str[s.pos];
    return c == '\n' || c == '\r' || c == '\x9B';
}

// Creates a variable with the given key and type, if not already existing
static void create_var(parse &s, const std::string &key, VarType type)
{
    auto &v = s.vars;
    if(v.count(key))
        return;
    int num = v.size();
    v[key] = (num << 8) + type;
    // Floating point variables use three variable slots
    if(type == VT_FLOAT)
    {
        v["-fake-" + std::to_string(v.size())] = 0;
        v["-fake-" + std::to_string(v.size())] = 0;
    }
}

static VarType var_type(parse &s, const std::string &key)
{
    return VarType(s.vars[key] & 0xFF);
}

// Name of the FUNC being parsed, empty in the main code
static std::string current_routine(parse &s)
{
    if(!s.cur_func.empty())
        return s.cur_func;
    for(auto i = s.block_stack.rbegin(); i != s.block_stack.rend(); ++i)
    {
        auto it = s.block_names.find(*i);
        if(it != s.block_names.end())
            return it->second;
    }
    return std::string();
}

static void note_call(parse &s, const std::string &callee)
{
    s.call_graph[current_routine(s)].insert(callee);
}

// Parses a list of "name[$|%]" separated by commas. Returns false if there
// is no name.
static bool parse_decl_type(parse &s, VarType &type, std::string &text)
{
    std::string name;
    if(!s.get_ident(name))
        return false;
    if(name == "WORD")
        type = VT_WORD;
    else if(name == "UWORD")
        type = VT_UWORD;
    else if(name == "LONG")
        type = VT_LONG;
    else if(name == "STRING")
        type = VT_STRING;
    else if(name == "FLOAT")
        type = VT_FLOAT;
    else if(name == "BLOB")
        type = VT_BLOB;
    else if(name == "TEXT")
        type = VT_TEXT;
    else
        return false;
    text += name;
    return true;
}

static bool parse_decl_name(parse &s, parse::typed_name &decl, std::string &text,
                            bool allow_mode)
{
    std::string name;
    if(!s.get_ident(name))
        return false;
    if(allow_mode && (name == "BYREF" || name == "CONST"))
    {
        decl.mode = name == "BYREF" ? parse::PM_BYREF : parse::PM_CONST;
        text += name + " ";
        name.clear();
        if(!s.get_ident(name))
            return false;
    }
    decl.name = name;
    text += name;

    if(s.peek('$') || s.peek('%'))
    {
        decl.type = parse_suffix(s);
        text += type_suffix(decl.type);
    }
    else
    {
        decl.type = VT_WORD;
        auto before_as = s.pos;
        std::string as;
        if(s.get_ident(as) && as == "AS")
        {
            decl.explicit_type = true;
            text += " AS ";
            if(!parse_decl_type(s, decl.type, text))
                return false;
        }
        else
            s.pos = before_as;
    }
    if(decl.mode != parse::PM_VALUE && decl.type != VT_STRING && decl.type != VT_BLOB &&
       decl.type != VT_TEXT)
        return false;
    return true;
}

static bool parse_name_list(parse &s, std::vector<parse::typed_name> &list,
                            std::string &text, bool allow_mode = false)
{
    while(1)
    {
        parse::typed_name decl;
        if(!parse_decl_name(s, decl, text, allow_mode))
            return false;
        list.push_back(decl);
        s.skipws();
        if(!s.peek(','))
            return true;
        s.pos++;
        text += ", ";
    }
}

// Parses a FUNC header, after the FUNC keyword
static std::string parse_header(parse &s, parse::func_info &f, std::string &text)
{
    if(!s.get_ident(f.name))
        return "expected FUNC name";
    bool suffixed_name = s.peek('$') || s.peek('%');
    f.type = parse_suffix(s);
    text = f.name + type_suffix(f.type) + "(";
    s.skipws();
    if(!s.peek('('))
        return "expected '(' after FUNC name";
    s.pos++;
    s.skipws();
    if(s.peek(')'))
        s.pos++;
    else
    {
        if(!parse_name_list(s, f.params, text, true))
            return "expected parameter name";
        s.skipws();
        if(!s.peek(')'))
            return "expected ')' after parameters";
        s.pos++;
    }
    text += ")";
    if(!at_statement_end(s))
    {
        auto after_params = s.pos;
        std::string as;
        if(s.get_ident(as) && as == "AS")
        {
            if(suffixed_name)
                return "a FUNC with an AS result type must not use a type suffix";
            text += " AS ";
            parse::typed_name result;
            result.explicit_type = true;
            if(!parse_decl_type(s, result.type, text))
                return "expected result type after AS";
            f.type = result.type;
            f.results.push_back(result);
            f.explicit_return_type = true;
        }
        else
        {
            s.pos = after_params;
            text += " ";
            if(!parse_name_list(s, f.results, text))
                return "expected result name";
            f.named_results = true;
            // The type of the function is the one of its first result
            if(!suffixed_name && f.results[0].explicit_type)
            {
                f.type = f.results[0].type;
                f.explicit_return_type = true;
            }
        }
        if(!at_statement_end(s))
            return "expected end of FUNC definition";
    }
    return std::string();
}

std::string exb_register_func(parse &s, int line, bool returns_value)
{
    parse::func_info f;
    std::string text;
    auto err = parse_header(s, f, text);
    if(err.size())
        return err;
    f.line = line;
    for(const auto &param : f.params)
        if((param.type == VT_BLOB || param.type == VT_TEXT) && param.mode == parse::PM_VALUE)
            return type_name(param.type) + " parameters must be declared BYREF or CONST";
    for(const auto &result : f.results)
        if(result.type == VT_BLOB || result.type == VT_TEXT)
            return type_name(result.type) +
                   " function results are not supported; pass it BYREF instead";
    if(s.funcs.count(f.name))
        return "FUNC '" + f.name + "' already defined at line " +
               std::to_string(s.funcs[f.name].line);
    if(s.native_funcs.count(f.name))
        return "FUNC '" + f.name + "' already declared NATIVE at line " +
               std::to_string(s.native_funcs[f.name].line);
    // Check repeated names
    std::set<std::string> names;
    for(auto &p : f.params)
        if(!names.insert(p.name).second)
            return "repeated parameter name '" + p.name + "'";
    for(auto &r : f.results)
        if(!names.insert(r.name).second)
            return "repeated result name '" + r.name + "'";
    if(f.named_results)
    {
        if(f.results[0].type != f.type)
            return "FUNC name '" + f.name + type_suffix(f.type) +
                   "' must have the type of its first result '" + f.results[0].name +
                   type_suffix(f.results[0].type) + "'";
    }
    else if(f.explicit_return_type)
    {
        if(!returns_value)
            return "FUNC '" + f.name + "' must return a value";
    }
    else if(returns_value)
        f.results.push_back({std::string(), f.type});
    else if(f.type != VT_WORD)
        return "FUNC '" + f.name + type_suffix(f.type) + "' must return a value";
    // Create private variables and result slots
    for(auto &p : f.params)
    {
        auto k = exb_local_key(f.name, vkey(p));
        create_var(s, k, p.type);
        f.locals.push_back(k);
        if(p.explicit_type)
            s.typed_vars[typed_scope_key(f.name, p.name)] = k;
        if(p.mode != parse::PM_VALUE &&
           (p.type == VT_STRING || p.type == VT_BLOB || p.type == VT_TEXT))
            f.reference_locals.insert(k);
        if(p.mode == parse::PM_CONST)
            s.read_only_vars.insert(k);
    }
    if(f.named_results)
        for(auto &r : f.results)
        {
            auto k = exb_local_key(f.name, vkey(r));
            create_var(s, k, r.type);
            f.locals.push_back(k);
            if(r.explicit_type)
                s.typed_vars[typed_scope_key(f.name, r.name)] = k;
        }
    // Each result has a hidden frame member containing the address of the
    // caller-owned destination for this invocation.
    for(size_t i = 0; i < f.results.size(); i++)
    {
        auto key = slot_key(f.name, i);
        create_var(s, key, VT_WORD);
        f.locals.push_back(key);
    }
    s.funcs[f.name] = f;
    return std::string();
}

static bool take_keyword(parse &s, const std::string &expected)
{
    auto start = s.pos;
    std::string word;
    if(s.get_ident(word) && word == expected)
        return true;
    s.pos = start;
    return false;
}

static bool parse_native_type(parse &s, VarType &type, std::string &name)
{
    if(!s.get_ident(name))
        return false;
    if(name == "WORD" || name == "ADDRESS")
    {
        type = VT_WORD;
        return true;
    }
    if(name == "UWORD")
    {
        type = VT_UWORD;
        return true;
    }
    return false;
}

static std::string parse_native_declaration(parse &s, parse::native_info &decl)
{
    if(!take_keyword(s, "NATIVE") || !take_keyword(s, "FUNC"))
        return "expected NATIVE FUNC after DECLARE";
    if(!s.get_ident(decl.name))
        return "expected native function name";
    if(s.peek('$') || s.peek('%'))
        return "native function names do not use type suffixes";
    if(!s.peek('('))
        return "expected '(' after native function name";
    s.pos++;
    s.skipws();
    std::set<std::string> names;
    if(!s.peek(')'))
    {
        while(1)
        {
            parse::typed_name param;
            if(!s.get_ident(param.name))
                return "expected native parameter name";
            if(!names.insert(param.name).second)
                return "repeated native parameter name '" + param.name + "'";
            if(!take_keyword(s, "AS"))
                return "native parameters require AS WORD, AS UWORD, or AS ADDRESS";
            std::string type;
            if(!parse_native_type(s, param.type, type))
                return "native parameters initially support only WORD, UWORD, and ADDRESS";
            param.explicit_type = true;
            decl.params.push_back(param);
            if(!s.peek(','))
                break;
            s.pos++;
            s.skipws();
        }
    }
    if(!s.peek(')'))
        return "expected ')' after native parameters";
    s.pos++;
    s.skipws();
    if(take_keyword(s, "AS"))
    {
        std::string type;
        if(!parse_native_type(s, decl.result_type, type) || type == "ADDRESS")
            return "native results initially support only WORD or UWORD";
        decl.returns_value = true;
    }
    if(!take_keyword(s, "AT"))
        return "expected AT @symbol in native declaration";
    if(!s.peek('@'))
        return "expected '@' before native assembly symbol";
    s.pos++;
    if(!s.get_ident(decl.symbol))
        return "expected native assembly symbol after '@'";
    if(!take_keyword(s, "USING"))
        return "expected USING LEGACY or USING FASTCALL";
    std::string abi;
    if(!s.get_ident(abi) || (abi != "LEGACY" && abi != "FASTCALL"))
        return "native convention must be LEGACY or FASTCALL";
    decl.abi = abi == "LEGACY" ? parse::NA_LEGACY : parse::NA_FASTCALL;
    if(!at_statement_end(s))
        return "unexpected text after native declaration";
    return std::string();
}

std::string exb_register_native(parse &s, int line)
{
    parse::native_info decl;
    auto error = parse_native_declaration(s, decl);
    if(!error.empty())
        return error;
    decl.line = line;
    if(s.funcs.count(decl.name))
        return "native FUNC '" + decl.name + "' conflicts with FUNC defined at line " +
               std::to_string(s.funcs[decl.name].line);
    auto old = s.native_funcs.find(decl.name);
    if(old != s.native_funcs.end())
    {
        if(old->second.line != line)
            return "native FUNC '" + decl.name + "' already declared at line " +
                   std::to_string(old->second.line);
        return std::string();
    }
    s.native_funcs[decl.name] = decl;
    return std::string();
}

bool exb_E_NATIVE_DECL(parse &s)
{
    auto start = s.pos;
    if(!take_keyword(s, "NATIVE"))
    {
        s.pos = start;
        return false;
    }
    s.pos = start;
    parse::native_info decl;
    auto error = parse_native_declaration(s, decl);
    if(!error.empty())
        throw parse_error(error, s.pos);
    if(!s.native_funcs.count(decl.name))
        throw parse_error("native declaration was not registered by the prescan", s.pos);
    s.add_source(s.str.substr(start, s.pos - start));
    return true;
}

// Emits code to set a variable to zero / empty string
static void emit_zero(parse &s, const std::string &key, VarType t)
{
    if(t == VT_LONG)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(key);
        s.emit_tok("TOK_LONG_ZERO");
        s.emit_tok("TOK_LONG_STORE");
    }
    else if(t == VT_FLOAT)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(key);
        s.emit_tok("TOK_FLOAT");
        s.emit_fp(atari_fp(0.0));
        s.emit_tok("TOK_FP_STORE");
    }
    else if(t == VT_STRING)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(key);
        s.emit_tok("TOK_CSTRING");
        s.emit_str(std::string());
        s.emit_tok("TOK_COPY_STR");
    }
    else
    {
        s.emit_tok("TOK_VAR_STORE_0");
        s.emit_varn(key);
    }
}

// Emits code to copy variable "src" to "dst", both of type t.
static void emit_copy(parse &s, const std::string &dst, const std::string &src, VarType t)
{
    if(t == VT_LONG)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(dst);
        s.emit_tok("TOK_LONG_LOAD");
        s.emit_varn(src);
        s.emit_tok("TOK_LONG_STORE");
    }
    else if(t == VT_FLOAT)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(dst);
        s.emit_tok("TOK_VAR_ADDR");
        s.emit_varn(src);
        s.emit_tok("TOK_FP_LOAD");
        s.emit_tok("TOK_FP_STORE");
    }
    else if(t == VT_STRING)
    {
        s.emit_tok("TOK_VAR_SADDR");
        s.emit_varn(dst);
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(src);
        s.emit_tok("TOK_COPY_STR");
    }
    else
    {
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(src);
        s.emit_tok("TOK_VAR_STORE");
        s.emit_varn(dst);
    }
}

static void emit_result_destination(parse &s, const std::string &func, size_t index)
{
    s.emit_tok("TOK_VAR_LOAD");
    s.emit_varn(slot_key(func, index));
    s.emit_tok("TOK_SADDR");
}

static void emit_named_result(parse &s, const parse::func_info &f, size_t index)
{
    auto type = f.results[index].type;
    auto source = exb_local_key(f.name, vkey(f.results[index]));
    if(type == VT_WORD || type == VT_UWORD)
    {
        // This order has a shorter form, see make_frame_rules
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(source);
        s.emit_tok("TOK_PUSH");
        emit_result_destination(s, f.name, index);
        s.emit_tok("TOK_POP");
        s.emit_tok("TOK_DPOKE");
        return;
    }
    emit_result_destination(s, f.name, index);
    if(type == VT_LONG)
    {
        s.emit_tok("TOK_LONG_LOAD");
        s.emit_varn(source);
        s.emit_tok("TOK_LONG_STORE");
    }
    else if(type == VT_FLOAT)
    {
        s.emit_tok("TOK_VAR_ADDR");
        s.emit_varn(source);
        s.emit_tok("TOK_FP_LOAD");
        s.emit_tok("TOK_FP_STORE");
    }
    else if(type == VT_STRING)
    {
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(source);
        s.emit_tok("TOK_COPY_STR");
    }
    else
    {
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(source);
        s.emit_tok("TOK_DPOKE");
    }
}

static bool inside_routine(parse &s)
{
    for(auto &j : s.jumps)
        if(j.type == LT_FUNC)
            return true;
    return false;
}

// Keywords must be followed by a space, so "LOCALX = 1" is an assignment
static bool space_after_keyword(parse &s)
{
    // Not needed after an abbreviation
    if(s.pos && s.pos < s.str.size() && s.str[s.pos - 1] == '.')
        return true;
    return s.pos < s.str.size() && (s.str[s.pos] == ' ' || s.str[s.pos] == '\t');
}

bool exb_E_FUNC_DEF(parse &s)
{
    s.debug("E_FUNC_DEF");
    if(!space_after_keyword(s))
        return false;
    if(inside_routine(s))
        throw parse_error("FUNC can't be inside another FUNC", s.pos);
    parse::func_info hdr;
    std::string text;
    auto err = parse_header(s, hdr, text);
    if(err.size())
        return s.loop_error(err);
    auto it = s.funcs.find(hdr.name);
    if(it == s.funcs.end())
        return s.loop_error("FUNC definition must be in its own line");
    auto &f = it->second;
    if(f.defined)
        return s.loop_error("FUNC '" + f.name + "' already defined");
    auto &lbl = s.labels[f.name];
    if(lbl.is_defined())
        return s.loop_error("FUNC name '" + f.name + "' already used by DATA");
    lbl.define();
    s.add_source(text);

    // Move function code out of the main code
    auto l = s.push_loop(LT_BLOCK);
    s.push_block(l);
    s.block_names[l] = f.name;
    s.emit_label(s.label_prefix + f.name);
    s.cur_func_loop = s.push_loop(LT_FUNC);
    s.cur_func = f.name;
    f.defined = true;

    // Saves this call's frame, resolved after parsing by exb_finalize.
    s.emit_tok("TOK__FRAME_SAVE");
    s.emit_word("eb_frame_" + f.name);

    // Pop parameters, in reverse order
    for(auto p = f.params.rbegin(); p != f.params.rend(); ++p)
    {
        auto k = exb_local_key(f.name, vkey(*p));
        if(p->type == VT_LONG)
        {
            s.emit_tok("TOK_VAR_SADDR");
            s.emit_varn(k);
            s.emit_tok("TOK_LONG_POP");
            s.emit_tok("TOK_LONG_STORE");
        }
        else if(p->type == VT_FLOAT)
        {
            s.emit_tok("TOK_VAR_SADDR");
            s.emit_varn(k);
            s.emit_tok("TOK_FP_STORE");
        }
        else if(p->type == VT_STRING && p->mode == parse::PM_VALUE)
        {
            s.emit_tok("TOK_VAR_SADDR");
            s.emit_varn(k);
            s.emit_tok("TOK_POP");
            s.emit_tok("TOK_COPY_STR");
        }
        else
        {
            s.emit_tok("TOK_POP");
            s.emit_tok("TOK_VAR_STORE");
            s.emit_varn(k);
        }
    }
    // Result destination pointers were pushed by the caller before the
    // arguments. Store them in this invocation's frame in reverse order.
    for(size_t i = f.results.size(); i-- > 0;)
    {
        s.emit_tok("TOK_POP");
        s.emit_tok("TOK_VAR_STORE");
        s.emit_varn(slot_key(f.name, i));
    }
    // Named results start as zero
    if(f.named_results)
        for(auto &r : f.results)
            // The strings of a new frame are empty
            if(r.type != VT_STRING)
                emit_zero(s, exb_local_key(f.name, vkey(r)), r.type);
    return true;
}

bool exb_E_FUNC_LOCAL(parse &s)
{
    s.debug("E_FUNC_LOCAL");
    if(!space_after_keyword(s))
        return false;
    if(s.cur_func.empty())
        throw parse_error("LOCAL can only be used inside a FUNC", s.pos);
    std::vector<parse::typed_name> list;
    std::string text;
    if(!parse_name_list(s, list, text))
        return false;
    auto &f = s.funcs[s.cur_func];
    for(auto &v : list)
    {
        if(v.type == VT_BLOB || v.type == VT_TEXT)
            return s.loop_error("LOCAL " + type_name(v.type) +
                                " needs owned capacity; use DIM name AS " +
                                (v.type == VT_BLOB ? std::string("BLOB(n)") : std::string("TEXT(n)")) +
                                " inside the FUNC or a BYREF/CONST parameter");
        auto k = exb_local_key(f.name, vkey(v));
        if(s.vars.count(k))
            return s.loop_error("'" + v.name + "' is already a local variable");
        create_var(s, k, v.type);
        f.locals.push_back(k);
        if(v.explicit_type)
            s.typed_vars[typed_scope_key(f.name, v.name)] = k;
        // The strings of a new frame are empty, but in a loop this statement can
        // be executed again
        if(v.type != VT_STRING || s.jumps.empty() || s.jumps.back().type != LT_FUNC)
            emit_zero(s, k, v.type);
    }
    s.add_source(text);
    return true;
}

bool exb_E_TYPED_DIM(parse &s)
{
    auto start = s.pos;
    if(!space_after_keyword(s))
        return false;
    std::string name;
    if(!s.get_ident(name))
        return false;
    if(!take_keyword(s, "AS"))
    {
        s.pos = start;
        return false;
    }
    std::string type_name;
    if(!s.get_ident(type_name) ||
       (type_name != "WORD" && type_name != "UWORD" && type_name != "LONG" &&
        type_name != "FLOAT" && type_name != "STRING" && type_name != "BLOB" && type_name != "TEXT"))
        return s.loop_error("expected WORD, UWORD, LONG, FLOAT, STRING(n), TEXT(n), or BLOB(n) after AS");
    if(type_name == "WORD" || type_name == "UWORD" || type_name == "LONG" || type_name == "FLOAT")
    {
        if(!at_statement_end(s))
            return s.loop_error("unexpected text after scalar declaration");
        auto scoped_name = s.cur_func.empty() ? name : typed_scope_key(s.cur_func, name);
        VarType scalar_type = type_name == "WORD" ? VT_WORD
                              : type_name == "UWORD" ? VT_UWORD
                              : type_name == "FLOAT" ? VT_FLOAT
                                                     : VT_LONG;
        auto raw_key = name + type_suffix(scalar_type);
        auto key = s.cur_func.empty() ? raw_key : exb_local_key(s.cur_func, raw_key);
        if(s.typed_vars.count(scoped_name) || s.vars.count(key))
            return s.loop_error("variable '" + name + "' is already declared");
        create_var(s, key, scalar_type);
        s.typed_vars[scoped_name] = key;
        if(!s.cur_func.empty())
            s.funcs[s.cur_func].locals.push_back(key);
        emit_zero(s, key, scalar_type);
        s.add_source(name + " AS " + type_name);
        return true;
    }
    VarType var_type = type_name == "STRING" ? VT_STRING
                       : type_name == "TEXT" ? VT_TEXT
                                              : VT_BLOB;
    if(!s.peek('('))
        return s.loop_error("expected '(' after " + type_name);
    s.pos++;
    s.skipws();
    size_t begin = s.pos;
    while(s.pos < s.str.size() && std::isdigit((unsigned char)s.str[s.pos]))
        s.pos++;
    auto maximum = var_type == VT_STRING ? 255ul : 65533ul;
    if(begin == s.pos)
        return s.loop_error(type_name + " capacity must be a constant from 0 to " +
                            std::to_string(maximum));
    unsigned long capacity = maximum + 1;
    try { capacity = std::stoul(s.str.substr(begin, s.pos - begin)); } catch(...) { }
    s.skipws();
    if(!s.peek(')') || capacity > maximum)
        return s.loop_error(type_name + " capacity must be a constant from 0 to " +
                            std::to_string(maximum));
    s.pos++;
    if(!at_statement_end(s))
        return s.loop_error("unexpected text after bounded data declaration");
    auto scoped_name = s.cur_func.empty() ? name : typed_scope_key(s.cur_func, name);
    auto raw_key = var_type == VT_STRING ? name + "$"
                   : var_type == VT_TEXT ? name + "!"
                                         : name + "#";
    auto key = s.cur_func.empty() ? raw_key : exb_local_key(s.cur_func, raw_key);
    if(s.typed_vars.count(scoped_name) || s.vars.count(key))
        return s.loop_error("variable '" + name + "' is already declared");
    create_var(s, key, var_type);
    s.typed_vars[scoped_name] = key;
    s.bounded_buffers[key] = {var_type, unsigned(capacity)};
    if(!s.cur_func.empty())
    {
        s.funcs[s.cur_func].locals.push_back(key);
        s.add_source(name + " AS " + type_name + "(" + std::to_string(capacity) + ")");
        return true;
    }
    // The variable is linked with the address of its buffer
    s.add_source(name + " AS " + type_name + "(" + std::to_string(capacity) + ")");
    return true;
}

bool exb_E_TYPED_STRING_VAR(parse &s)
{
    auto position = s.pos;
    std::string name;
    if(!s.get_ident(name) || s.peek('$'))
    {
        s.pos = position;
        return false;
    }
    auto key = exb_typed_var_key(s, name);
    if(key.empty() || !s.vars.count(key) || VarType(s.vars[key] & 0xFF) != VT_STRING)
    {
        s.pos = position;
        return false;
    }
    s.emit_varn(key);
    s.add_text(name);
    s.add_s_var(name);
    return true;
}

bool exb_E_TYPED_BLOB_VAR(parse &s)
{
    auto position = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    auto key = exb_typed_var_key(s, name);
    if(key.empty() || !s.vars.count(key) || VarType(s.vars[key] & 0xFF) != VT_BLOB)
    {
        s.pos = position;
        return false;
    }
    s.emit_varn(key);
    s.add_text(name);
    s.add_s_var(name);
    return true;
}

bool exb_E_TYPED_TEXT_VAR(parse &s)
{
    auto position = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    auto key = exb_typed_var_key(s, name);
    if(key.empty() || !s.vars.count(key) || VarType(s.vars[key] & 0xFF) != VT_TEXT)
    {
        s.pos = position;
        return false;
    }
    s.emit_varn(key);
    s.add_text(name);
    s.add_s_var(name);
    return true;
}

// Slot of a FUNC result in the variables of its caller
static std::string result_slot_key(const std::string &caller, unsigned call, size_t n,
                                   VarType type)
{
    return exb_local_key(caller, std::to_string(call) + "C" + std::to_string(n) + "R" +
                                     type_suffix(type));
}

// True if this statement has a string result in this slot that can be read
// after another call
static bool string_result_live(parse &s, const std::string &key)
{
    static const std::set<std::string> copies = {
        "TOK_PRINT_STR", "TOK_TSTR_SET", "TOK_TSTR_ADD", "TOK_COPY_STR", "TOK_CAT_STR",
        "TOK_TEXT_COPY_STR", "TOK_TEXT_CAT_STR", "TOK_PEEK", "TOK_VAL", "TOK_ASC"};
    auto &c = *s.code;
    for(size_t i = std::min(s.statement_code, c.size()); i + 1 < c.size(); i++)
    {
        if(!c[i].is_tok("TOK_VAR_LOAD") || !c[i + 1].is_varn() ||
           c[i + 1].get_varname() != key)
            continue;
        // VAR_LOAD key  POP_SADDR  user of the string
        if(i + 3 >= c.size() || !c[i + 2].is_tok("TOK_POP_SADDR") || !c[i + 3].is_tok() ||
           !copies.count(c[i + 3].get_tok()))
            return true;
    }
    return false;
}

static bool typed_scalar_var(parse &s, VarType expected)
{
    auto position = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    auto key = exb_typed_var_key(s, name);
    if(key.empty() || !s.vars.count(key) || VarType(s.vars[key] & 0xFF) != expected)
    {
        s.pos = position;
        return false;
    }
    s.emit_varn(key);
    s.add_text(name);
    s.add_s_var(name);
    return true;
}

bool exb_E_TYPED_UWORD_VAR(parse &s) { return typed_scalar_var(s, VT_UWORD); }
bool exb_E_TYPED_LONG_VAR(parse &s) { return typed_scalar_var(s, VT_LONG); }
bool exb_E_TYPED_FLOAT_VAR(parse &s)
{
    auto position = s.pos;
    if(!typed_scalar_var(s, VT_FLOAT))
        return false;
    if(!s.peek('%') && !s.peek('$'))
        return true;
    s.pos = position; // Written with the suffix
    return false;
}

static bool typed_integer_literal(parse &s, char suffix, uint64_t positive_max,
                                  uint64_t negative_max, uint32_t &result)
{
    auto start = s.pos;
    s.skipws();
    auto token_start = s.pos;
    bool negative = false;
    if(s.pos < s.str.size() && s.str[s.pos] == '-')
    {
        negative = true;
        s.pos++;
    }
    bool hex = s.pos < s.str.size() && s.str[s.pos] == '$';
    if(hex)
        s.pos++;
    auto digits = s.pos;
    uint64_t value = 0;
    while(s.pos < s.str.size())
    {
        unsigned digit = 99;
        char c = s.str[s.pos];
        if(c >= '0' && c <= '9') digit = unsigned(c - '0');
        else if(hex && c >= 'A' && c <= 'F') digit = unsigned(c - 'A' + 10);
        else if(hex && c >= 'a' && c <= 'f') digit = unsigned(c - 'a' + 10);
        else break;
        if(digit >= (hex ? 16u : 10u)) break;
        value = value * (hex ? 16u : 10u) + digit;
        if(value > 0xFFFFFFFFull)
        {
            s.pos = start;
            return false;
        }
        s.pos++;
    }
    if(s.pos == digits || s.pos >= s.str.size() || s.str[s.pos] != suffix ||
       (suffix == 'U' && negative))
    {
        s.pos = start;
        return false;
    }
    s.pos++;
    if((!negative && value > positive_max) || (negative && value > negative_max))
        throw parse_error(std::string(1, suffix) + " literal out of range", token_start);
    result = negative ? uint32_t(0u - uint32_t(value)) : uint32_t(value);
    s.add_source(s.str.substr(token_start, s.pos - token_start));
    s.skipws();
    return true;
}

bool exb_E_UWORD_LITERAL(parse &s)
{
    uint32_t value;
    if(!typed_integer_literal(s, 'U', 65535, 0, value))
        return false;
    return s.emit_word(int(value));
}

// Decimal numbers from 32768 to 65535 do not fit in a WORD: they keep their
// value in LONG expressions without the "L".
bool exb_E_LONG_DECIMAL(parse &s)
{
    auto start = s.pos;
    s.skipws();
    auto first = s.pos;
    uint32_t value = 0;
    while(s.pos < s.str.size() && s.str[s.pos] >= '0' && s.str[s.pos] <= '9' &&
          value <= 65535)
        value = value * 10 + uint32_t(s.str[s.pos++] - '0');
    char next = s.pos < s.str.size() ? char(std::toupper((unsigned char)s.str[s.pos])) : 0;
    if(value < 32768 || value > 65535 || next == '.' || next == 'E')
    {
        s.pos = start;
        return false;
    }
    s.add_source(s.str.substr(first, s.pos - first));
    s.skipws();
    return s.emit_dword(value);
}

bool exb_E_LONG_LITERAL(parse &s)
{
    uint32_t value;
    if(!typed_integer_literal(s, 'L', 0xFFFFFFFFull, 0x80000000ull, value))
        return false;
    return s.emit_dword(value);
}

static bool parse_blob_name(parse &s, std::string &key)
{
    auto position = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    key = exb_typed_var_key(s, name);
    if(key.empty() || !s.vars.count(key) || VarType(s.vars[key] & 0xFF) != VT_BLOB)
    {
        s.pos = position;
        return false;
    }
    s.add_text(name);
    s.add_s_var(name);
    return true;
}

static void emit_blob_data_address(parse &s, const std::string &key)
{
    s.emit_tok("TOK_VAR_LOAD");
    s.emit_varn(key);
    s.emit_tok("TOK_PUSH");
    s.emit_tok("TOK_BYTE");
    s.emit_byte(2);
    s.emit_tok("TOK_ADD");
}

bool exb_E_BLOB_BGET(parse &s)
{
    std::string key;
    if(!parse_blob_name(s, key))
        return false;
    if(s.read_only_vars.count(key))
        throw parse_error("CONST parameter '" + local_display_name(key) + "' is read-only",
                          s.pos);
    // Channel, data address, declared capacity.
    s.emit_tok("TOK_PUSH");
    emit_blob_data_address(s, key);
    s.emit_tok("TOK_PUSH");
    s.emit_tok("TOK_VAR_LOAD");
    s.emit_varn(key);
    s.emit_tok("TOK_PUSH");
    s.emit_tok("TOK_BYTE");
    s.emit_byte(2);
    s.emit_tok("TOK_SUB");
    s.emit_tok("TOK_DPEEK");
    s.emit_tok("TOK_BGET");
    // A partial read becomes the blob's new current length.
    s.emit_tok("TOK_VAR_LOAD");
    s.emit_varn(key);
    s.emit_tok("TOK_SADDR");
    s.emit_tok("TOK_NUM");
    s.emit_word("IOCOUNT");
    s.emit_tok("TOK_DPEEK");
    s.emit_tok("TOK_DPOKE");
    return true;
}

bool exb_E_BLOB_BPUT(parse &s)
{
    std::string key;
    if(!parse_blob_name(s, key))
        return false;
    // Channel, data address, current blob length.
    s.emit_tok("TOK_PUSH");
    emit_blob_data_address(s, key);
    s.emit_tok("TOK_PUSH");
    s.emit_tok("TOK_VAR_LOAD");
    s.emit_varn(key);
    s.emit_tok("TOK_DPEEK");
    s.emit_tok("TOK_BPUT");
    return true;
}

// "T = ... + ..." is built in T, so T can only be read by the first term
bool exb_E_TEXT_TARGET(parse &s)
{
    s.text_target = s.code->back().get_varname();
    return true;
}

bool exb_E_TEXT_CHECK(parse &s)
{
    auto &c = *s.code;
    bool stored = false;
    for(size_t i = std::min(s.statement_code, c.size()); i < c.size(); i++)
    {
        if(c[i].is_tok("TOK_VAR_SADDR") && i + 1 < c.size() && c[i + 1].is_varn() &&
           c[i + 1].get_varname() == s.text_target)
        {
            stored = false;
            i++;
        }
        else if(c[i].is_tok("TOK_TEXT_COPY") || c[i].is_tok("TOK_TEXT_COPY_STR"))
            stored = true;
        else if(stored && c[i].is_varn() && c[i].get_varname() == s.text_target)
        {
            // "T = T + T" adds the unchanged value
            if(i >= 3 && c[i - 1].is_tok("TOK_VAR_LOAD") && c[i - 2].is_tok("TOK_TEXT_COPY") &&
               c[i - 3].is_varn() && c[i - 3].get_varname() == s.text_target)
                continue;
            throw parse_error("TEXT '" + display_typed_name(s.text_target) +
                                  "' can only be the first term of its own assignment, use "
                                  "another TEXT variable for the result",
                              s.pos);
        }
    }
    return true;
}

// The address of the string at the end of the code is used as a number or
// passed BYREF: it can be changed through the pointer.
bool exb_E_STRING_POINTER(parse &s)
{
    if(!s.code->empty() && s.code->back().is_varn())
        s.string_pointers.insert(s.code->back().get_varname());
    return true;
}

// Changes "VAR_LOAD x" to a reference that allocates the string, if it can be
// not assigned: not needed in the ones with a fixed buffer.
bool exb_E_STRING_REF(parse &s)
{
    auto &c = *s.code;
    if(c.size() < 2 || !c.back().is_varn())
        return true;
    auto key = c.back().get_varname();
    if(key[0] == '0' || s.bounded_buffers.count(key))
        return true;
    c[c.size() - 2] = codew::ctok("TOK_VAR_ADDR", c.back().linenum());
    s.emit_tok("TOK_STR_REF");
    return true;
}

bool exb_E_STRING_MUTABLE(parse &s)
{
    if(!s.code->empty() && s.code->back().is_varn())
    {
        const auto key = s.code->back().get_varname();
        if(s.read_only_vars.count(key))
            throw parse_error("CONST parameter '" + local_display_name(key) +
                                  "' is read-only",
                              s.pos);
    }
    return true;
}

bool exb_E_BOUNDED_ASSIGN_BEGIN(parse &s)
{
    s.bounded_assignment_capacity = -1;
    s.bounded_assignment_name.clear();
    s.bounded_assignment_type = VT_UNDEF;
    if(!s.code->empty() && s.code->back().is_varn())
    {
        const auto key = s.code->back().get_varname();
        auto found = s.bounded_buffers.find(key);
        if(found != s.bounded_buffers.end() &&
           (found->second.type == VT_STRING || found->second.type == VT_TEXT))
        {
            s.bounded_assignment_capacity = int(found->second.capacity);
            s.bounded_assignment_name = key;
            s.bounded_assignment_type = found->second.type;
        }
    }
    s.bounded_assignment_expr_start = s.code->size();
    return true;
}

bool exb_E_BOUNDED_ASSIGN_END(parse &s)
{
    if(s.bounded_assignment_capacity >= 0 &&
       s.code->size() == s.bounded_assignment_expr_start + 2)
    {
        auto &token = (*s.code)[s.bounded_assignment_expr_start];
        auto &value = (*s.code)[s.bounded_assignment_expr_start + 1];
        if(token.is_tok("TOK_CSTRING") && value.is_string() &&
           value.get_str().size() > size_t(s.bounded_assignment_capacity))
            throw parse_error("constant string assigned to '" +
                                  s.bounded_assignment_name.substr(
                                      0, s.bounded_assignment_name.size() - 1) +
                                  "' is " + std::to_string(value.get_str().size()) +
                                  " bytes, exceeding its " +
                                  (s.bounded_assignment_type == VT_TEXT ? "TEXT(" : "STRING(") +
                                  std::to_string(s.bounded_assignment_capacity) + ") capacity",
                              s.pos);
    }
    s.bounded_assignment_capacity = -1;
    s.bounded_assignment_type = VT_UNDEF;
    return true;
}

// Emits a FOR_EXIT for each FOR loop open inside the current FUNC
static void emit_for_exits(parse &s)
{
    for(auto i = s.jumps.rbegin(); i != s.jumps.rend(); ++i)
    {
        if(i->type == LT_FUNC)
            break;
        if(i->type == LT_FOR_1)
            s.emit_tok("TOK_FOR_EXIT");
    }
}

bool exb_E_FUNC_END(parse &s)
{
    s.debug("E_FUNC_END");
    if(s.cur_func.empty())
        return s.loop_error("ENDFUNC without FUNC");
    auto &f = s.funcs[s.cur_func];
    f.end_line = s.linenum;
    auto l = s.pop_loop(LT_FUNC);
    if(l.empty())
        return false;
    // Exit point: copy named results to the result slots
    s.emit_label(l + "_x");
    if(f.named_results)
        for(size_t i = 0; i < f.results.size(); i++)
            emit_named_result(s, f, i);
    // Return point: restore private variables and return
    s.emit_label(l + "_r");
    s.emit_tok("TOK__FRAME_LOAD");
    s.emit_word("eb_frame_" + f.name);
    s.emit_tok("TOK_RET");
    auto p = s.pop_loop(LT_BLOCK);
    if(p.empty())
        return false;
    s.pop_block(p);
    s.cur_func.clear();
    return true;
}

bool exb_E_IN_FUNC(parse &s)
{
    if(s.cur_func.empty())
        throw parse_error("RETURN outside FUNC", s.pos);
    s.ret_vals.clear();
    return true;
}

// Removes values that were discarded by the parser backtracking
static void heal_ret(parse &s)
{
    while(!s.ret_vals.empty() && s.ret_vals.back().second > s.code->size())
        s.ret_vals.pop_back();
}

static bool ret_is(parse &s, VarType t)
{
    if(s.cur_func.empty())
        return false;
    heal_ret(s);
    auto &f = s.funcs[s.cur_func];
    auto i = s.ret_vals.size();
    return i < f.results.size() && f.results[i].type == t;
}

bool exb_E_RET_INT(parse &s) { return ret_is(s, VT_WORD); }
bool exb_E_RET_UWORD(parse &s) { return ret_is(s, VT_UWORD); }
bool exb_E_RET_LONG(parse &s) { return ret_is(s, VT_LONG); }
bool exb_E_RET_STR(parse &s) { return ret_is(s, VT_STRING); }
bool exb_E_RET_FP(parse &s) { return ret_is(s, VT_FLOAT); }

static bool ret_value(parse &s, VarType t)
{
    heal_ret(s);
    if(t == VT_LONG)
        s.emit_tok("TOK_LONG_PUSH");
    else if(t != VT_FLOAT)
        s.emit_tok("TOK_PUSH");
    s.ret_vals.push_back({t, s.code->size()});
    return true;
}

bool exb_E_RET_VI(parse &s) { return ret_value(s, VT_WORD); }
bool exb_E_RET_VU(parse &s) { return ret_value(s, VT_UWORD); }
bool exb_E_RET_VL(parse &s) { return ret_value(s, VT_LONG); }
bool exb_E_RET_VS(parse &s) { return ret_value(s, VT_STRING); }
bool exb_E_RET_VF(parse &s) { return ret_value(s, VT_FLOAT); }

bool exb_E_FUNC_RETURN(parse &s)
{
    s.debug("E_FUNC_RETURN");
    heal_ret(s);
    auto &f = s.funcs[s.cur_func];
    auto n = s.ret_vals.size();
    if(!at_statement_end(s))
    {
        if(n < f.results.size())
            throw parse_error("RETURN value " + std::to_string(n + 1) + " must be " +
                                  type_name(f.results[n].type),
                              s.pos);
        throw parse_error("FUNC '" + f.name + "' returns " +
                              std::to_string(f.results.size()) + " value(s)",
                          s.pos);
    }
    if(n == 0)
    {
        if(!f.named_results && !f.results.empty())
            throw parse_error("RETURN needs a value in FUNC '" + f.name +
                                  type_suffix(f.type) + "'",
                              s.pos);
        emit_for_exits(s);
        s.emit_tok("TOK_JUMP");
        s.emit_word(s.cur_func_loop + "_x");
        return true;
    }
    if(n != f.results.size())
        throw parse_error("FUNC '" + f.name + "' returns " +
                              std::to_string(f.results.size()) + " value(s)",
                          s.pos);
    // Values are in the stacks, store into the result slots in reverse order
    for(size_t i = n; i-- > 0;)
    {
        emit_result_destination(s, f.name, i);
        if(f.results[i].type == VT_LONG)
        {
            s.emit_tok("TOK_LONG_POP");
            s.emit_tok("TOK_LONG_STORE");
        }
        else if(f.results[i].type == VT_FLOAT)
        {
            s.emit_tok("TOK_FP_STORE");
        }
        else if(f.results[i].type == VT_STRING)
        {
            // Copy the text: the value can be a private string, which is
            // restored when the FUNC returns
            s.emit_tok("TOK_POP");
            s.emit_tok("TOK_COPY_STR");
        }
        else
        {
            s.emit_tok("TOK_POP");
            s.emit_tok("TOK_DPOKE");
        }
    }
    emit_for_exits(s);
    s.emit_tok("TOK_JUMP");
    s.emit_word(s.cur_func_loop + "_r");
    return true;
}

// Removes call contexts that were discarded by the parser backtracking: a
// live call always starts before the current position.
static void heal_calls(parse &s)
{
    while(!s.fcalls.empty() && s.fcalls.back().start >= s.pos)
        s.fcalls.pop_back();
}

static size_t live_args(parse &s, parse::fcall_ctx &c)
{
    while(!c.args.empty() && c.args.back() > s.code->size())
        c.args.pop_back();
    return c.args.size();
}

static bool fcall_start(parse &s, parse::fcall_kind kind)
{
    heal_calls(s);
    s.skipws();
    auto start = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    auto it = s.funcs.find(name);
    if(it == s.funcs.end())
        return false;
    auto &f = it->second;
    VarType t;
    switch(kind)
    {
    case parse::FC_INT:
        if(s.peek('$') || s.peek('%'))
            return false;
        t = VT_WORD;
        break;
    case parse::FC_UWORD:
        if(s.peek('$') || s.peek('%'))
            return false;
        t = VT_UWORD;
        break;
    case parse::FC_LONG:
        if(s.peek('$') || s.peek('%'))
            return false;
        t = VT_LONG;
        break;
    case parse::FC_STRING:
        if(s.peek('$'))
            s.pos++;
        else if(!f.explicit_return_type)
            return false;
        t = VT_STRING;
        break;
    case parse::FC_FLOAT:
        if(s.peek('%'))
            s.pos++;
        else if(!f.explicit_return_type)
            return false;
        t = VT_FLOAT;
        break;
    default:
        if(f.explicit_return_type && !s.peek('$') && !s.peek('%'))
            t = f.type;
        else
            t = parse_suffix(s);
        break;
    }
    if(t != f.type)
        return false;
    s.skipws();
    if(!s.peek('('))
        return false;
    if(kind == parse::FC_INT || kind == parse::FC_UWORD || kind == parse::FC_LONG ||
       kind == parse::FC_STRING || kind == parse::FC_FLOAT)
    {
        // A FUNC name can only be a function call, so these are always errors
        if(f.results.empty())
            throw parse_error("FUNC '" + name + "' does not return a value", start);
        if(f.results.size() > 1)
            throw parse_error("FUNC '" + name + "' returns " +
                                  std::to_string(f.results.size()) +
                                  " values, use 'A, B = " + name + "(...)'",
                              start);
        s.emit_tok("TOK_PUSH_SADDR");
    }
    else if(kind == parse::FC_MULTI)
    {
        if(f.results.size() != s.multi_targets.size())
            return s.loop_error("FUNC '" + name + "' returns " +
                                std::to_string(f.results.size()) + " value(s), but there are " +
                                std::to_string(s.multi_targets.size()) + " variables");
    }

    // Allocate return storage at this call site. A call in a FUNC places the
    // storage in that caller's frame; a call in MAIN gets a private global.
    // The callee receives the addresses before its ordinary arguments.
    std::vector<std::string> result_keys;
    auto caller = current_routine(s);
    std::string slot_shape = caller + "|" + name + "|" + std::to_string(int(kind));
    for(const auto &active : s.fcalls)
        slot_shape += "|" + active.name + ":" + std::to_string(active.args.size());
    // A string result is used from its slot, so another call to the same FUNC
    // in this statement needs a new one while the first can still be read.
    unsigned call_id = 0;
    for(unsigned ordinal = 0;; ordinal++)
    {
        auto inserted = s.call_result_slots.emplace(
            slot_shape + "|" + std::to_string(ordinal), s.call_result_id + 1);
        if(inserted.second)
            ++s.call_result_id;
        call_id = inserted.first->second;
        if(kind != parse::FC_STRING ||
           !string_result_live(s, result_slot_key(caller, call_id, 0, VT_STRING)))
            break;
    }
    for(size_t i = 0; i < f.results.size(); i++)
    {
        auto key = result_slot_key(caller, call_id, i, f.results[i].type);
        create_var(s, key, f.results[i].type);
        if(!caller.empty())
        {
            auto &locals = s.funcs[caller].locals;
            if(std::find(locals.begin(), locals.end(), key) == locals.end())
                locals.push_back(key);
        }
        result_keys.push_back(key);
        s.emit_tok("TOK_VAR_ADDR");
        s.emit_varn(key);
        s.emit_tok("TOK_PUSH");
    }
    s.fcalls.push_back({name, kind, start, {}, result_keys, s.code->size()});
    s.add_source(name + (f.explicit_return_type ? std::string() : type_suffix(t)));
    return true;
}

bool exb_E_FCALL_I(parse &s) { return fcall_start(s, parse::FC_INT); }
bool exb_E_FCALL_U(parse &s) { return fcall_start(s, parse::FC_UWORD); }
bool exb_E_FCALL_L(parse &s) { return fcall_start(s, parse::FC_LONG); }
bool exb_E_FCALL_S(parse &s) { return fcall_start(s, parse::FC_STRING); }
bool exb_E_FCALL_F(parse &s) { return fcall_start(s, parse::FC_FLOAT); }
bool exb_E_FCALL_STMT(parse &s) { return fcall_start(s, parse::FC_STATEMENT); }
bool exb_E_FCALL_MULTI(parse &s) { return fcall_start(s, parse::FC_MULTI); }

static void heal_native_calls(parse &s)
{
    while(!s.native_calls.empty() && s.native_calls.back().start >= s.pos)
        s.native_calls.pop_back();
}

static size_t live_native_args(parse &s, parse::native_call_ctx &call)
{
    while(!call.args.empty() && call.args.back() > s.code->size())
        call.args.pop_back();
    return call.args.size();
}

static bool native_call_start(parse &s, bool statement, VarType expected = VT_UNDEF)
{
    heal_native_calls(s);
    s.skipws();
    auto start = s.pos;
    std::string name;
    if(!s.get_ident(name))
        return false;
    auto found = s.native_funcs.find(name);
    if(found == s.native_funcs.end())
        return false;
    auto &decl = found->second;
    if(!statement && !decl.returns_value)
        throw parse_error("native FUNC '" + name + "' does not return a value", start);
    if(!statement && decl.result_type != expected)
    {
        s.pos = start;
        return false;
    }
    if(!s.peek('('))
        return false;
    s.emit_tok("TOK_NUM");
    s.emit_word(decl.symbol);
    s.emit_tok("TOK_USR_ADDR");
    s.native_calls.push_back({name, statement, start, {}});
    s.add_source(name);
    return true;
}

bool exb_E_NCALL_I(parse &s) { return native_call_start(s, false, VT_WORD); }
bool exb_E_NCALL_U(parse &s) { return native_call_start(s, false, VT_UWORD); }
bool exb_E_NCALL_STMT(parse &s) { return native_call_start(s, true); }

bool exb_E_NARG_INT(parse &s)
{
    heal_native_calls(s);
    if(s.native_calls.empty())
        return false;
    auto &call = s.native_calls.back();
    auto &decl = s.native_funcs[call.name];
    auto index = live_native_args(s, call);
    if(index >= decl.params.size())
        return s.loop_error("native FUNC '" + decl.name + "' needs " +
                            std::to_string(decl.params.size()) + " argument(s)");
    return decl.params[index].type == VT_WORD;
}

bool exb_E_NARG_UWORD(parse &s)
{
    heal_native_calls(s);
    if(s.native_calls.empty())
        return false;
    auto &call = s.native_calls.back();
    auto &decl = s.native_funcs[call.name];
    auto index = live_native_args(s, call);
    if(index >= decl.params.size())
        return s.loop_error("native FUNC '" + decl.name + "' needs " +
                            std::to_string(decl.params.size()) + " argument(s)");
    return decl.params[index].type == VT_UWORD;
}

bool exb_E_NARG_NEXT(parse &s)
{
    heal_native_calls(s);
    if(s.native_calls.empty())
        return false;
    auto &call = s.native_calls.back();
    auto &decl = s.native_funcs[call.name];
    auto index = live_native_args(s, call);
    if(decl.abi == parse::NA_LEGACY)
        s.emit_tok("TOK_USR_PARAM");
    else if(index == 0)
        s.emit_tok("TOK_PUSH");
    else
        s.emit_tok("TOK_USR_PARAM");
    call.args.push_back(s.code->size());
    return true;
}

bool exb_E_NARG_BAD(parse &s)
{
    heal_native_calls(s);
    s.skipws();
    if(s.native_calls.empty() || s.peek(')'))
        return false;
    auto &call = s.native_calls.back();
    auto &decl = s.native_funcs[call.name];
    auto index = live_native_args(s, call);
    if(index >= decl.params.size())
        return false;
    throw parse_error("argument " + std::to_string(index + 1) + " of native FUNC '" +
                           decl.name + "' must be WORD, UWORD, or ADDRESS",
                      s.pos);
}

bool exb_E_NCALL_END(parse &s)
{
    heal_native_calls(s);
    if(s.native_calls.empty())
        return false;
    auto call = s.native_calls.back();
    auto &decl = s.native_funcs[call.name];
    auto count = live_native_args(s, call);
    if(count != decl.params.size())
        throw parse_error("native FUNC '" + decl.name + "' needs " +
                              std::to_string(decl.params.size()) + " argument(s), got " +
                              std::to_string(count),
                          s.pos);
    if(decl.abi == parse::NA_FASTCALL && count)
        s.emit_tok("TOK_POP");
    s.emit_tok("TOK_USR_CALL");
    s.native_calls.pop_back();
    return true;
}

static bool arg_is(parse &s, VarType t, parse::param_mode mode = parse::PM_VALUE)
{
    heal_calls(s);
    if(s.fcalls.empty())
        return false;
    auto &c = s.fcalls.back();
    auto &f = s.funcs[c.name];
    auto i = live_args(s, c);
    if(i >= f.params.size())
        return s.loop_error("FUNC '" + f.name + type_suffix(f.type) + "' needs " +
                            std::to_string(f.params.size()) + " argument(s)");
    if(f.params[i].type != t || f.params[i].mode != mode)
        return s.error(type_name(f.params[i].type) + " argument for '" +
                       f.params[i].name + type_suffix(f.params[i].type) + "'");
    return true;
}

bool exb_E_ARG_INT(parse &s) { return arg_is(s, VT_WORD); }
bool exb_E_ARG_UWORD(parse &s) { return arg_is(s, VT_UWORD); }
bool exb_E_ARG_LONG(parse &s) { return arg_is(s, VT_LONG); }
bool exb_E_ARG_STR(parse &s) { return arg_is(s, VT_STRING); }
bool exb_E_ARG_STR_REF(parse &s) { return arg_is(s, VT_STRING, parse::PM_BYREF); }
bool exb_E_ARG_STR_CONST(parse &s) { return arg_is(s, VT_STRING, parse::PM_CONST); }
bool exb_E_ARG_BLOB_REF(parse &s) { return arg_is(s, VT_BLOB, parse::PM_BYREF); }
bool exb_E_ARG_BLOB_CONST(parse &s) { return arg_is(s, VT_BLOB, parse::PM_CONST); }
bool exb_E_ARG_TEXT_REF(parse &s) { return arg_is(s, VT_TEXT, parse::PM_BYREF); }
bool exb_E_ARG_TEXT_CONST(parse &s) { return arg_is(s, VT_TEXT, parse::PM_CONST); }
bool exb_E_ARG_FP(parse &s) { return arg_is(s, VT_FLOAT); }

// Called when an argument could not be parsed with the parameter type
bool exb_E_ARG_BAD(parse &s)
{
    heal_calls(s);
    s.skipws();
    if(s.fcalls.empty() || s.peek(')'))
        return false;
    auto &c = s.fcalls.back();
    auto &f = s.funcs[c.name];
    auto i = live_args(s, c);
    if(i >= f.params.size())
        return false;
    std::string expected;
    if(f.params[i].mode == parse::PM_BYREF)
        expected = "a mutable " + type_name(f.params[i].type) +
                   " lvalue for BYREF parameter '" + f.params[i].name + "'";
    else if(f.params[i].mode == parse::PM_CONST)
        expected = "a " + type_name(f.params[i].type) +
                   " value for CONST parameter '" + f.params[i].name + "'";
    else
        expected = type_name(f.params[i].type);
    throw parse_error("argument " + std::to_string(i + 1) + " of '" + f.name +
                          type_suffix(f.type) + "' must be " + expected,
                      s.pos);
}

bool exb_E_ARG_NEXT(parse &s)
{
    heal_calls(s);
    if(s.fcalls.empty())
        return false;
    auto &c = s.fcalls.back();
    auto index = live_args(s, c);
    const auto &param = s.funcs[c.name].params[index];
    if(param.type == VT_STRING &&
       (param.mode == parse::PM_VALUE || param.mode == parse::PM_CONST))
    {
        static const std::map<std::string, unsigned> no_inferred_capacities;
        auto begin = c.args.empty() ? c.code_start : c.args.back();
        int capacity = string_expr_capacity(s, *s.code, begin, s.code->size(),
                                            no_inferred_capacities);
        auto &capacities = s.funcs[c.name].string_argument_capacities;
        if(capacities.empty())
            capacities.resize(s.funcs[c.name].params.size(), -1);
        auto &known = capacities[index];
        if(capacity < 0)
            known = -2;
        else if(known != -2)
            known = std::max(known, capacity);
    }
    c.args.push_back(s.code->size());
    return true;
}

bool exb_E_FCALL_END(parse &s)
{
    s.debug("E_FCALL_END");
    heal_calls(s);
    if(s.fcalls.empty())
        return false;
    auto c = s.fcalls.back();
    auto &f = s.funcs[c.name];
    auto n = live_args(s, c);
    if(n != f.params.size())
        throw parse_error("FUNC '" + f.name + type_suffix(f.type) + "' needs " +
                              std::to_string(f.params.size()) + " argument(s), got " +
                              std::to_string(n),
                          s.pos);
    s.emit_tok("TOK_CALL");
    s.emit_word(s.label_prefix + f.name);
    note_call(s, f.name);
    switch(c.kind)
    {
    case parse::FC_INT:
    case parse::FC_UWORD:
    case parse::FC_STRING:
        s.emit_tok("TOK_VAR_LOAD");
        s.emit_varn(c.result_keys[0]);
        s.emit_tok("TOK_POP_SADDR");
        break;
    case parse::FC_LONG:
        s.emit_tok("TOK_LONG_LOAD");
        s.emit_varn(c.result_keys[0]);
        s.emit_tok("TOK_POP_SADDR");
        break;
    case parse::FC_FLOAT:
        s.emit_tok("TOK_VAR_ADDR");
        s.emit_varn(c.result_keys[0]);
        s.emit_tok("TOK_FP_LOAD");
        s.emit_tok("TOK_POP_SADDR");
        break;
    case parse::FC_STATEMENT:
        break;
    case parse::FC_MULTI:
        for(size_t i = 0; i < s.multi_targets.size(); i++)
        {
            auto &t = s.multi_targets[i];
            if(t.name == "_")
                continue;
            auto rtype = f.results[i].type;
            // A name without suffix can be a variable declared with "AS"
            auto typed = t.type == VT_WORD && !t.explicit_type ? exb_typed_var_key(s, t.name)
                                                               : std::string();
            auto k = typed.empty() ? exb_var_key(s, vkey(t)) : typed;
            if(!typed.empty())
                t.type = var_type(s, typed);
            if(t.type != rtype)
                return s.loop_error("result " + std::to_string(i + 1) + " of '" + f.name +
                                    "' is " + type_name(rtype) + ", but '" + t.name +
                                    (typed.empty() ? type_suffix(t.type) : std::string()) +
                                    "' is " + type_name(t.type));
            if(s.read_only_vars.count(k))
                throw parse_error("CONST parameter '" + local_display_name(k) +
                                      "' is read-only",
                                  s.pos);
            if(s.funcs.count(k))
                return s.loop_error("'" + k + "' is a FUNC");
            if(!s.vars.count(k))
                create_var(s, k, t.type);
            else if(var_type(s, k) != t.type)
                return s.loop_error("variable '" + t.name + "' is not " + type_name(t.type));
            emit_copy(s, k, c.result_keys[i], t.type);
        }
        break;
    }
    s.fcalls.pop_back();
    return true;
}

// Reports calls to functions that are not defined: an identifier followed
// by '(' that is not a function, a variable or an array.
bool exb_E_FUNC_UNKNOWN(parse &s)
{
    std::string name;
    if(!s.get_ident(name))
        return false;
    s.skipws();
    if(!s.peek('(') || s.funcs.count(name) || s.native_funcs.count(name) ||
       s.vars.count(exb_var_key(s, name)) ||
       s.labels.count(name))
        return false;
    return s.loop_error("FUNC '" + name + "' is not defined");
}

bool exb_E_MULTI_TARGETS(parse &s)
{
    s.debug("E_MULTI_TARGETS");
    std::vector<parse::typed_name> list;
    std::string text;
    if(!parse_name_list(s, list, text) || list.size() < 2)
        return false;
    s.multi_targets = list;
    s.add_source(text);
    return true;
}

bool exb_E_LOOP_EXIT(parse &s)
{
    if(s.jumps.empty())
        return false;
    return s.emit_word(s.jumps.back().label + "_x");
}

bool exb_E_EMPTY_STRING(parse &s)
{
    s.emit_tok("TOK_CSTRING");
    return s.emit_str(std::string());
}

bool exb_E_COMMON(parse &s)
{
    s.debug("E_COMMON");
    if(!space_after_keyword(s))
        return false;
    if(s.has_common)
        throw parse_error("only one COMMON statement is allowed", s.pos);
    if(inside_routine(s))
        throw parse_error("COMMON can't be inside a FUNC", s.pos);
    std::vector<parse::typed_name> list;
    std::string text;
    if(!parse_name_list(s, list, text))
        return false;
    for(auto &v : list)
    {
        if(s.funcs.count(v.name))
            throw parse_error("'" + v.name + "' is a FUNC, it can't be in COMMON", s.pos);
        if(v.type == VT_BLOB || v.type == VT_TEXT)
            throw parse_error(type_name(v.type) + " variables can't be in COMMON", s.pos);
        if(!s.vars.count(vkey(v)))
            create_var(s, vkey(v), v.type);
        else if(var_type(s, vkey(v)) != v.type)
            throw parse_error("variable '" + v.name + "' is not " + type_name(v.type), s.pos);
        if(v.explicit_type)
            s.typed_vars[v.name] = vkey(v);
    }
    s.common_vars = list;
    s.has_common = true;
    s.add_source(text);
    s.emit_tok("TOK_NUM");
    s.emit_word("DO_COMMON_LOAD");
    s.emit_tok("TOK_USR_ADDR");
    s.emit_tok("TOK_NUM");
    s.emit_word("eb_common_tbl");
    s.emit_tok("TOK_USR_CALL");
    return true;
}

bool exb_E_RUN_CALL(parse &s)
{
    s.uses_run = true;
    s.emit_tok("TOK_NUM");
    s.emit_word("DO_RUN");
    s.emit_tok("TOK_USR_ADDR");
    s.emit_tok("TOK_NUM");
    s.emit_word("eb_common_tbl");
    s.emit_tok("TOK_USR_CALL");
    return true;
}

static int16_t wrap_word(int value)
{
    return int16_t(uint16_t(value));
}

struct known_value
{
    bool known = false;
    int value = 0;
};

static void propagate_startup_constants(parse &s, std::vector<codew> &code)
{
    std::map<std::string, size_t> labels;
    for(size_t i = 0; i < code.size(); i++)
        if(code[i].is_label())
            labels[code[i].get_str()] = i;

    // Last use of each label.  A label used after its own position is the
    // head of a loop: the variables can have other values there.
    std::map<std::string, size_t> last_use;
    for(size_t i = 0; i < code.size(); i++)
        if(code[i].is_sword())
            last_use[code[i].get_str()] = i;

    std::map<std::string, int> values;
    std::map<size_t, int> constant_loads;
    std::map<size_t, bool> branch_rewrites;
    std::map<size_t, int> boolean_constants;
    std::vector<bool> dead(code.size(), false);
    known_value accumulator;
    std::vector<known_value> stack;
    auto binary = [&](const std::string &name) {
        if(stack.empty() || !accumulator.known)
        {
            accumulator.known = false;
            if(!stack.empty())
                stack.pop_back();
            return;
        }
        auto lhs = stack.back();
        stack.pop_back();
        if(!lhs.known)
        {
            accumulator.known = false;
            return;
        }
        int a = lhs.value, b = accumulator.value;
        if(name == "TOK_ADD") accumulator.value = wrap_word(a + b);
        else if(name == "TOK_SUB") accumulator.value = wrap_word(a - b);
        else if(name == "TOK_MUL") accumulator.value = wrap_word(a * b);
        else if(name == "TOK_DIV" && b) accumulator.value = wrap_word(a / b);
        else if(name == "TOK_MOD" && b) accumulator.value = wrap_word(a % b);
        else if(name == "TOK_BIT_AND") accumulator.value = a & b;
        else if(name == "TOK_BIT_OR") accumulator.value = a | b;
        else if(name == "TOK_BIT_EXOR") accumulator.value = a ^ b;
        else if(name == "TOK_EQ") accumulator.value = a == b;
        else if(name == "TOK_NEQ") accumulator.value = a != b;
        else if(name == "TOK_LT") accumulator.value = a < b;
        else if(name == "TOK_GT") accumulator.value = a > b;
        else
            accumulator.known = false;
    };
    auto scalar_word = [&](const std::string &name) {
        auto found = s.vars.find(name);
        if(found == s.vars.end())
            return false;
        auto type = VarType(found->second & 0xFF);
        return type == VT_WORD;
    };

    size_t pc = 0;
    size_t steps = 0;
    const size_t step_limit = code.size() * 4 + 16;
    while(pc < code.size() && steps++ < step_limit)
    {
        if(code[pc].is_label())
        {
            auto use = last_use.find(code[pc].get_str());
            if(use != last_use.end() && use->second > pc)
            {
                values.clear();
                accumulator.known = false;
                for(auto &value : stack)
                    value.known = false;
            }
        }
        if(!code[pc].is_tok())
        {
            pc++;
            continue;
        }
        auto name = code[pc].get_tok();
        auto next = pc + 1;
        auto operand = [&]() -> const codew * {
            return pc + 1 < code.size() ? &code[pc + 1] : nullptr;
        };
        auto jump_target = [&](size_t &target) {
            if(!operand() || !operand()->is_sword())
                return false;
            auto label = *operand();
            auto found = labels.find(label.get_str());
            if(found == labels.end())
                return false;
            target = found->second;
            return true;
        };
        auto follow_branch = [&](bool take) {
            size_t target;
            if(!jump_target(target))
                return false;
            if(take)
            {
                if(target <= pc)
                    return false;
                next = target;
            }
            else
                next = pc + 2;
            return true;
        };

        if(name == "TOK_NUM" || name == "TOK_BYTE")
        {
            if(operand() && (operand()->is_word() || operand()->is_byte()))
                accumulator = {true, wrap_word(operand()->get_val())};
            else
                accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_0")
            accumulator = {true, 0};
        else if(name == "TOK_1")
            accumulator = {true, 1};
        else if(name == "TOK_VAR_LOAD" && operand() && operand()->is_varn())
        {
            auto variable = operand()->get_varname();
            if(scalar_word(variable) && values.count(variable))
            {
                accumulator = {true, values[variable]};
                constant_loads[pc] = accumulator.value;
            }
            else
                accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_VAR_STORE" && operand() && operand()->is_varn())
        {
            auto variable = operand()->get_varname();
            if(scalar_word(variable))
            {
                if(accumulator.known)
                    values[variable] = wrap_word(accumulator.value);
                else
                    values.erase(variable);
            }
            accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_VAR_STORE_0" && operand() && operand()->is_varn())
        {
            auto variable = operand()->get_varname();
            if(scalar_word(variable))
                values[variable] = 0;
            accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_PUSH")
            stack.push_back(accumulator);
        else if(name == "TOK_POP")
        {
            if(stack.empty())
                accumulator.known = false;
            else
            {
                accumulator = stack.back();
                stack.pop_back();
            }
        }
        else if(name == "TOK_EQ_BYTE")
        {
            if(operand() && operand()->is_byte() && accumulator.known)
            {
                accumulator.value = accumulator.value == operand()->get_val();
                boolean_constants[pc] = accumulator.value;
            }
            else
                accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_USHL")
        {
            if(accumulator.known)
                accumulator.value = wrap_word(accumulator.value * 2);
        }
        else if(name == "TOK_MUL6")
        {
            if(accumulator.known)
                accumulator.value = wrap_word(accumulator.value * 6);
        }
        else if(name == "TOK_NEG")
        {
            if(accumulator.known)
                accumulator.value = wrap_word(-accumulator.value);
        }
        else if(name == "TOK_L_NOT" || name == "TOK_COMP_0")
        {
            if(accumulator.known)
            {
                accumulator.value = name == "TOK_COMP_0"
                                        ? accumulator.value != 0
                                        : !accumulator.value;
                boolean_constants[pc] = accumulator.value;
            }
        }
        else if(name == "TOK_ADD" || name == "TOK_SUB" || name == "TOK_MUL" ||
                name == "TOK_DIV" || name == "TOK_MOD" || name == "TOK_BIT_AND" ||
                name == "TOK_BIT_OR" || name == "TOK_BIT_EXOR" || name == "TOK_EQ" ||
                name == "TOK_NEQ" || name == "TOK_LT" || name == "TOK_GT")
        {
            binary(name);
        }
        else if(name == "TOK_DIM_CHK")
        {
            if(operand() && operand()->is_byte() && accumulator.known)
            {
                auto maximum = operand()->get_val() * 256 + 255;
                if(accumulator.value >= 0 && accumulator.value <= maximum)
                    accumulator.value++;
                else
                    accumulator.known = false;
            }
            else
                accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_DIM" && operand() && operand()->is_varn())
        {
            const auto &variable = operand()->get_varname();
            auto line = unsigned(operand()->linenum());
            if(accumulator.known && accumulator.value)
                for(auto &array : s.startup_arrays)
                    if(array.name == variable && array.line == line)
                    {
                        // The operand is the size in bytes
                        array.bytes = uint16_t(accumulator.value);
                        array.elements = array.bytes / array.element_size;
                        array.known = true;
                    }
            accumulator.known = false;
            next = pc + 2;
        }
        else if(name == "TOK_SC_OR" || name == "TOK_SC_AND" ||
                name == "TOK_CJUMP" || name == "TOK_CNJUMP")
        {
            if(!accumulator.known)
                break;
            bool take = name == "TOK_SC_OR" ? accumulator.value != 0
                        : name == "TOK_SC_AND" ? accumulator.value == 0
                        : name == "TOK_CJUMP" ? accumulator.value == 0
                                                 : accumulator.value != 0;
            if(!follow_branch(take))
                break;
            branch_rewrites[pc] = take;
            if(take)
            {
                size_t target;
                if(!jump_target(target))
                    break;
                bool has_inner_label = false;
                for(size_t skipped = pc + 2; skipped < target; skipped++)
                    has_inner_label = has_inner_label || code[skipped].is_label();
                if(!has_inner_label)
                    for(size_t skipped = pc + 2; skipped < target; skipped++)
                        dead[skipped] = true;
            }
        }
        else if(name == "TOK_JUMP")
        {
            if(!follow_branch(true))
                break;
            size_t target;
            if(!jump_target(target))
                break;
            bool has_inner_label = false;
            for(size_t skipped = pc + 2; skipped < target; skipped++)
                has_inner_label = has_inner_label || code[skipped].is_label();
            if(!has_inner_label)
                for(size_t skipped = pc + 2; skipped < target; skipped++)
                    dead[skipped] = true;
            accumulator.known = false;
        }
        else if(name == "TOK_CALL" || name == "TOK_USR_CALL" ||
                name == "TOK_NUM_POKE" || name == "TOK_BYTE_POKE" ||
                name == "TOK_DPOKE" || name == "TOK_POKE" ||
                name == "TOK_INCVAR" || name == "TOK_DECVAR" ||
                name == "TOK_VAR_ADD_VAR")
            break;
        else if(name == "TOK_END" || name == "TOK_RET" || name == "TOK_CRET" ||
                name == "TOK_CNRET")
            break;
        else
            break;
        pc = next;
    }

    std::vector<codew> optimized;
    for(size_t i = 0; i < code.size(); i++)
    {
        if(dead[i])
            continue;
        auto branch = branch_rewrites.find(i);
        if(branch != branch_rewrites.end())
        {
            if(branch->second)
                optimized.push_back(codew::ctok("TOK_JUMP", code[i].linenum()));
            i++;
            if(branch->second && i < code.size())
                optimized.push_back(code[i]);
            continue;
        }
        auto boolean = boolean_constants.find(i);
        if(boolean != boolean_constants.end())
        {
            optimized.push_back(codew::ctok(boolean->second ? "TOK_1" : "TOK_0",
                                            code[i].linenum()));
            if(code[i].is_tok("TOK_EQ_BYTE"))
                i++;
            continue;
        }
        auto constant = constant_loads.find(i);
        if(constant != constant_loads.end())
        {
            int line = code[i].linenum();
            optimized.push_back(codew::ctok("TOK_NUM", line));
            optimized.push_back(codew::cword(constant->second, line));
            i++;
            continue;
        }
        optimized.push_back(code[i]);
    }
    code.swap(optimized);
}

// Marks the DIMs and the FUNC calls that the main code executes in every run:
// the ones not skipped by a branch and before any possible end of the program.
static void mark_startup_path(parse &s, std::vector<codew> &code)
{
    std::map<std::string, size_t> labels;
    for(size_t i = 0; i < code.size(); i++)
        if(code[i].is_label())
            labels[code[i].get_str()] = i;
    auto ends_program = [](const codew &c) {
        return c.is_tok("TOK_END") || c.is_sword("DO_RUN");
    };
    bool func_ends = false;
    for(const auto &block : s.blocks)
        if(!block.first.empty())
            func_ends = func_ends || std::any_of(block.second.begin(), block.second.end(),
                                                 ends_program);
    const std::string prefix = s.label_prefix;
    size_t skipped = 0; // Up to here, the code can be skipped
    for(size_t i = 0; i < code.size() && !ends_program(code[i]); i++)
    {
        bool always = i >= skipped;
        if(i + 1 >= code.size() || !code[i].is_tok())
            continue;
        auto &arg = code[i + 1];
        if(code[i].is_tok("TOK_DIM") && arg.is_varn() && always)
        {
            for(auto &array : s.startup_arrays)
                if(array.name == arg.get_varname() && array.line == unsigned(arg.linenum()))
                    array.always = true;
        }
        else if(arg.is_sword())
        {
            auto label = arg.get_str();
            if(code[i].is_tok("TOK_CALL"))
            {
                auto func = label.compare(0, prefix.size(), prefix) == 0
                                ? s.funcs.find(label.substr(prefix.size()))
                                : s.funcs.end();
                if(always && func != s.funcs.end())
                    func->second.always_called = true;
                if(func_ends)
                    break;
                continue;
            }
            auto target = labels.find(label);
            if(target == labels.end())
                continue;
            if(target->second > i)
                skipped = std::max(skipped, target->second);
            else if(code[i].is_tok("TOK_JUMP") && always)
                break; // Endless loop
        }
    }
}

static int pushed_string_bound(const std::vector<codew> &code, size_t op)
{
    if(op >= 2 && code[op - 2].is_tok("TOK_PUSH_BYTE") && code[op - 1].is_byte())
        return code[op - 1].get_val();
    if(op >= 3 && code[op - 3].is_tok("TOK_PUSH") &&
       code[op - 2].is_tok("TOK_BYTE") && code[op - 1].is_byte())
        return code[op - 1].get_val();
    if(op >= 2 && code[op - 2].is_tok("TOK_PUSH_NUM") && code[op - 1].is_word())
    {
        int value = int16_t(code[op - 1].get_val());
        if(value >= 0)
            return value;
    }
    if(op >= 3 && code[op - 3].is_tok("TOK_PUSH") &&
       code[op - 2].is_tok("TOK_NUM") && code[op - 1].is_word())
    {
        int value = int16_t(code[op - 1].get_val());
        if(value >= 0)
            return value;
    }
    return -1;
}

using string_write = std::function<void(const std::string &, unsigned)>;

// Follows the string values in a range of code, and returns the maximum length
// of the string in the accumulator at the end, or -1 if it is not known.
// Calls "written" for each string that can be stored in a variable.
static int string_flow(const parse &s, const std::vector<codew> &code, size_t begin,
                       size_t end, const std::map<std::string, unsigned> &capacities,
                       const string_write &written)
{
    auto capacity_of = [&](const std::string &key) {
        auto bounded = s.bounded_buffers.find(key);
        if(bounded != s.bounded_buffers.end())
            return int(bounded->second.capacity);
        auto known = capacities.find(key);
        return int(known != capacities.end() ? known->second : 255u);
    };
    auto store = [&](const std::string &key, int size) {
        if(written && !key.empty())
            written(key, size < 0 ? 255u : unsigned(size));
    };
    int value = -1;
    // Current length of the "+" chains
    std::map<std::string, int> chains;
    // Variable in SADDR, until it is written by a string copy
    std::string target;
    std::vector<std::string> saved_targets;
    auto set_target = [&](const std::string &key) {
        // Written by an unknown instruction
        store(target, -1);
        target = key;
    };
    end = std::min(end, code.size());
    for(size_t i = begin; i < end; i++)
    {
        if(code[i].is_label())
            value = -1;
        if(!code[i].is_tok())
            continue;
        auto tok = code[i].get_tok();
        std::string key;
        if(i + 1 < end && code[i + 1].is_varn())
        {
            key = code[i + 1].get_varname();
            auto var = s.vars.find(key);
            if(var == s.vars.end() || VarType(var->second & 0xFF) != VT_STRING)
                key.clear();
        }
        if(tok == "TOK_CSTRING" && i + 1 < end && code[i + 1].is_string())
        {
            auto text = code[i + 1];
            value = int(std::min<size_t>(255, text.get_str().size()));
        }
        else if(tok == "TOK_VAR_LOAD" || tok == "TOK_PUSH_VAR_LOAD")
            value = key.empty() ? -1 : capacity_of(key);
        else if(tok == "TOK_VAR_SADDR")
            set_target(key);
        else if(tok == "TOK_SADDR")
            set_target(std::string());
        else if(tok == "TOK_PUSH_SADDR")
        {
            saved_targets.push_back(target);
            target.clear();
        }
        else if(tok == "TOK_POP_SADDR")
        {
            set_target(std::string());
            if(!saved_targets.empty())
            {
                target = saved_targets.back();
                saved_targets.pop_back();
            }
        }
        else if(tok == "TOK_POP" && i >= 2 && code[i - 2].is_tok("TOK_VAR_SADDR") &&
                i + 1 < end && code[i + 1].is_tok("TOK_COPY_STR"))
        {
            // Start of a FUNC, copy of an argument: the length is known from
            // the calls
            target.clear();
        }
        else if(tok == "TOK_COPY_STR")
        {
            store(target, value);
            target.clear();
        }
        else if(tok == "TOK_CAT_STR")
        {
            if(!target.empty())
                store(target, value < 0 ? -1 : std::min(255, capacity_of(target) + value));
            target.clear();
        }
        else if(tok == "TOK_TSTR_SET" || tok == "TOK_TSTR_ADD")
        {
            if(tok == "TOK_TSTR_ADD" && value >= 0)
                value = chains.count(key) && chains[key] >= 0
                            ? std::min(255, chains[key] + value)
                            : -1;
            chains[key] = value;
            store(key, value);
        }
        else if(tok == "TOK__TSTR_TEXT")
        {
            chains[key] = value = 255;
            store(key, value);
        }
        else if(tok == "TOK_STR_IDX")
        {
            auto bound = pushed_string_bound(code, i);
            value = bound >= 0 ? std::min(bound, 255) : -1;
        }
        else if(tok == "TOK_STR_LEFT" || tok == "TOK_STR_RIGHT" || tok == "TOK_STR_MID")
        {
            // At most the given characters.  Case conversion and trimming can't
            // enlarge a string.
            auto bound = pushed_string_bound(code, i);
            value = bound >= 0 ? std::min(bound, 255) : -1;
        }
        else if(tok == "TOK_STR_INSTR" || tok == "TOK_STR_MIDSET")
            value = -1;
        else if(tok == "TOK_CHR")
            value = 1;
        else if(tok == "TOK_INT_STR" || tok == "TOK_UINT_STR")
            value = 6;
        else if(tok == "TOK_LONG_STR")
            value = 11;
        else if(tok == "TOK_TEXT_TO_STRING")
        {
            // Uses the assigned variable as the buffer
            store(target, -1);
            value = -1;
        }
        else if(tok != "TOK_PUSH")
        {
            // Any other use of a string variable can change it
            store(key, -1);
            value = -1;
        }
    }
    set_target(std::string());
    for(const auto &key : saved_targets)
        store(key, -1);
    return value;
}

static int string_expr_capacity(
    const parse &s, const std::vector<codew> &code, size_t begin, size_t end,
    const std::map<std::string, unsigned> &capacities)
{
    return string_flow(s, code, begin, end, capacities, string_write());
}

// Finds the maximum length of the private strings of each FUNC, to reserve
// only the memory needed.  The code is analyzed until the lengths don't
// change: a string can depend on others assigned later, or on itself.
static void infer_string_storage(parse &s, bool module_mode)
{
    std::map<std::string, unsigned> capacities;
    std::set<std::string> owned;
    for(const auto &routine : s.funcs)
    {
        const auto &f = routine.second;
        for(const auto &key : f.locals)
            if(var_type(s, key) == VT_STRING && !f.reference_locals.count(key) &&
               !s.bounded_buffers.count(key))
            {
                owned.insert(key);
                capacities[key] = 0;
            }
        // The arguments are stored by the calls
        for(size_t i = 0; i < f.params.size(); i++)
            if(f.params[i].type == VT_STRING && f.params[i].mode != parse::PM_BYREF)
            {
                bool known = !module_mode && i < f.string_argument_capacities.size() &&
                             f.string_argument_capacities[i] >= 0;
                capacities[exb_local_key(routine.first, vkey(f.params[i]))] =
                    known ? unsigned(f.string_argument_capacities[i]) : 255u;
            }
    }
    // Strings with its address in a pointer can be changed at any place
    for(const auto &key : s.string_pointers)
        if(owned.count(key))
            capacities[key] = 255;

    // After this number of passes, a string that still grows is built in a loop
    const int widen_after = 4;
    bool changed = true;
    for(int pass = 0; changed; pass++)
    {
        changed = false;
        for(const auto &block : s.blocks)
        {
            const auto &code = block.second;
            string_flow(s, code, 0, code.size(), capacities,
                        [&](const std::string &key, unsigned size) {
                            if(!owned.count(key))
                                return;
                            auto &capacity = capacities[key];
                            if(size <= capacity)
                                return;
                            capacity = pass < widen_after ? size : 255u;
                            changed = true;
                        });
        }
    }

    for(const auto &key : owned)
        if(capacities[key] < 255)
            s.bounded_buffers[key] = {VT_STRING, capacities[key]};
}

std::string exb_finalize(parse &s, std::vector<codew> &code,
                         bool module_mode, bool optimize)
{
    propagate_startup_constants(s, code);
    mark_startup_path(s, code);
    infer_string_storage(s, module_mode);

    // Whole-program reachability: function blocks reachable from the BASIC
    // entry block (or every public function in module mode) are retained.
    // The pass is conservative for indirect/native boundaries: module entry
    // functions are roots, and a routine already entered from the call graph
    // remains root-reachable through its callees.
    std::set<std::string> reachable;
    std::vector<std::string> roots;
    if(module_mode)
    {
        for(const auto &entry : s.funcs)
            if(entry.second.defined)
                roots.push_back(entry.first);
    }
    else
    {
        for(const auto &callee : s.call_graph[std::string()])
            roots.push_back(callee);
    }
    while(!roots.empty())
    {
        auto name = roots.back();
        roots.pop_back();
        if(!reachable.insert(name).second)
            continue;
        auto calls = s.call_graph.find(name);
        if(calls != s.call_graph.end())
            for(const auto &callee : calls->second)
                roots.push_back(callee);
    }
    for(auto &entry : s.funcs)
    {
        entry.second.reachable = reachable.count(entry.first) != 0;
        entry.second.emitted = entry.second.defined && entry.second.reachable;
        if(!entry.second.emitted)
            for(auto block = s.blocks.begin(); block != s.blocks.end();)
            {
                auto name = s.block_names.find(block->first);
                if(name != s.block_names.end() && name->second == entry.first)
                    block = s.blocks.erase(block);
                else
                    ++block;
            }
    }

    // The call above intentionally runs before full_code() has flattened
    // function blocks into the main bytecode vector.
    code = s.full_code();
    // Before removing the hidden strings that this leaves without use
    if(optimize)
        optimize_appends(code);

    // Parsing a numeric expression can tentatively enter STR_EXPR.  For
    // example, the '+' after LEN(S$) first looks like concatenation; parser
    // backtracking removes the emitted TSTR bytecode, but semantic actions
    // are not part of the saved parser position and have already registered
    // the hidden string in the function frame.  Remove only concatenation
    // temporaries which have no surviving variable operand.  Doing this here
    // also covers a complete string alternative discarded by a later rule.
    std::set<std::string> referenced_vars;
    for(const auto &c : code)
        if(c.is_varn())
            referenced_vars.insert(c.get_varname());
    auto unused_temp = [&](const std::string &key) {
        auto name = local_display_name(key);
        size_t i = 0;
        while(i < name.size() && std::isdigit((unsigned char)name[i]))
            i++;
        return i && i + 1 == name.size() && name[i] == 'T' && !referenced_vars.count(key);
    };
    for(auto &entry : s.funcs)
    {
        auto &locals = entry.second.locals;
        locals.erase(std::remove_if(locals.begin(), locals.end(), unused_temp), locals.end());
    }
    // The same for the ones in the main code
    for(auto var = s.vars.begin(); var != s.vars.end();)
        var = unused_temp(var->first) ? s.vars.erase(var) : std::next(var);

    // Assign true 16-bit frame offsets. Numeric values and reference
    // descriptors use their representation width. An owned legacy STRING
    // has a two-byte descriptor followed by capacity, length and 255 data
    // bytes, matching the managed bounded-string layout.
    for(auto &entry : s.funcs)
    {
        auto &f = entry.second;
        unsigned offset = 0;
        // The values first, as the first 256 bytes have shorter code
        auto order = f.locals;
        std::stable_partition(order.begin(), order.end(), [&](const std::string &key) {
            return !s.bounded_buffers.count(key) &&
                   (var_type(s, key) != VT_STRING || f.reference_locals.count(key));
        });
        for(const auto &key : order)
        {
            auto t = var_type(s, key);
            f.frame_offsets[key] = offset;
            auto bounded = s.bounded_buffers.find(key);
            if(bounded != s.bounded_buffers.end())
                offset += bounded->second.capacity +
                          (bounded->second.type == VT_STRING ? 4u : 6u);
            else
                offset += t == VT_STRING && !f.reference_locals.count(key)
                              ? 259u
                              : unsigned(get_vt_size(t));
            if(offset > 65535)
                return "FUNC '" + entry.first + "' frame exceeds 65535 bytes";
        }
        // A FUNC without variables does not need a frame
        f.frame_size = offset;
    }

    return std::string();
}

void exb_lower_frames(parse &s, std::vector<codew> &code)
{
    std::map<std::string, unsigned> offsets;
    for(const auto &f : s.funcs)
        offsets.insert(f.second.frame_offsets.begin(), f.second.frame_offsets.end());

    const std::string prefix = "eb_frame_";
    std::vector<codew> out;
    int line = 0;
    auto tok = [&](const char *name) { out.push_back(codew::ctok(name, line)); };
    auto word = [&](unsigned value) { out.push_back(codew::cword(int(value), line)); };
    auto byte = [&](unsigned value) { out.push_back(codew::cbyte(int(value), line)); };
    auto addr = [&](unsigned offset) { tok("TOK_FRAME_ADDR"); word(offset); };
    auto saddr = [&](unsigned offset) { addr(offset); tok("TOK_SADDR"); };
    // Loads a word, replacing AX
    auto load = [&](unsigned offset) {
        if(offset < 255)
        {
            tok("TOK_FRAME_LOAD");
            byte(offset);
        }
        else
        {
            addr(offset);
            tok("TOK_DPEEK");
        }
    };
    auto push_load = [&](unsigned offset) {
        if(offset < 255)
        {
            tok("TOK_PUSH_FRAME_LOAD");
            byte(offset);
        }
        else
        {
            tok("TOK_PUSH");
            load(offset);
        }
    };
    // Stores AX and keeps its value
    auto store = [&](unsigned offset) {
        if(offset < 255)
        {
            tok("TOK_FRAME_STORE");
            byte(offset);
        }
        else
        {
            tok("TOK_PUSH");
            saddr(offset);
            tok("TOK_POP");
            tok("TOK_DPOKE");
            load(offset);
        }
    };
    // Prepares the strings and TEXT buffers of a new frame: the address of the
    // buffer, that follows it, the capacity and the length
    auto init_buffers = [&](const parse::func_info &f) {
        for(const auto &key : f.locals)
        {
            unsigned offset = f.frame_offsets.at(key);
            auto bounded = s.bounded_buffers.find(key);
            if(bounded != s.bounded_buffers.end() && bounded->second.type != VT_STRING)
            {
                saddr(offset);
                addr(offset + 4);
                tok("TOK_DPOKE");
                saddr(offset + 2);
                tok("TOK_NUM");
                word(bounded->second.capacity);
                tok("TOK_DPOKE");
                saddr(offset + 4);
                tok("TOK_0");
                tok("TOK_DPOKE");
            }
            else if(bounded != s.bounded_buffers.end() ||
                    (var_type(s, key) == VT_STRING && !f.reference_locals.count(key)))
            {
                tok("TOK_FRAME_STRING");
                word(offset);
                byte(bounded != s.bounded_buffers.end() ? unsigned(bounded->second.capacity)
                                                        : 255u);
            }
        }
    };
    for(size_t i = 0; i < code.size(); i++)
    {
        line = code[i].linenum();
        bool enter = code[i].is_tok("TOK__FRAME_SAVE");
        if((enter || code[i].is_tok("TOK__FRAME_LOAD")) && i + 1 < code.size() &&
           code[i + 1].is_sword())
        {
            auto &f = s.funcs[code[i + 1].get_str().substr(prefix.size())];
            i++;
            if(!f.frame_size)
                continue;
            tok(enter ? "TOK_FRAME_ENTER" : "TOK_FRAME_LEAVE");
            word(f.frame_size);
            if(enter)
                init_buffers(f);
            continue;
        }

        if(code[i].is_tok("TOK__TSTR_TEXT") && i + 1 < code.size() && code[i + 1].is_varn())
        {
            auto local = offsets.find(code[i + 1].get_varname());
            tok("TOK_PUSH");
            tok("TOK_PUSH_SADDR");
            if(local != offsets.end())
                saddr(local->second);
            else
            {
                tok("TOK_VAR_SADDR");
                out.push_back(code[i + 1]);
            }
            tok("TOK_POP");
            tok("TOK_TEXT_TO_STRING");
            tok("TOK_POP_SADDR");
            i++;
            continue;
        }

        auto found = code[i].is_tok() && i + 1 < code.size() && code[i + 1].is_varn()
                         ? offsets.find(code[i + 1].get_varname())
                         : offsets.end();
        if(found == offsets.end())
        {
            out.push_back(code[i]);
            continue;
        }
        auto name = code[i].get_tok();
        unsigned offset = found->second;
        i++;
        if(name == "TOK_VAR_LOAD")
            load(offset);
        else if(name == "TOK_PUSH_VAR_LOAD")
            push_load(offset);
        else if(name == "TOK_ADD_VAR")
        {
            push_load(offset);
            tok("TOK_ADD");
        }
        else if(name == "TOK_VAR_ADDR")
            addr(offset);
        else if(name == "TOK_VAR_SADDR")
            saddr(offset);
        else if(name == "TOK_INCVAR" || name == "TOK_DECVAR")
        {
            addr(offset);
            tok(name == "TOK_INCVAR" ? "TOK_INC" : "TOK_DEC");
        }
        else if(name == "TOK_VAR_STORE")
            store(offset);
        else if(name == "TOK_VAR_STORE_0")
        {
            tok("TOK_0");
            store(offset);
        }
        else if(name == "TOK_LONG_LOAD")
        {
            addr(offset);
            tok("TOK_LONG_DPEEK");
        }
        else if(name == "TOK_TSTR_SET" || name == "TOK_TSTR_ADD")
        {
            // PUSH_SADDR uses A while saving the destination, so save
            // the string expression first.  Reversing these two tokens
            // silently replaced the source pointer's low byte with the
            // high byte of SADDR for frame-local concatenations.
            tok("TOK_PUSH");
            tok("TOK_PUSH_SADDR");
            saddr(offset);
            tok("TOK_POP");
            tok(name == "TOK_TSTR_SET" ? "TOK_COPY_STR" : "TOK_CAT_STR");
            load(offset);
            tok("TOK_POP_SADDR");
        }
        else
            throw std::runtime_error("internal error: unsupported frame operand " + name);
    }
    code.swap(out);
}

void exb_screen_memory(parse &s, bool module_mode, unsigned &gap, unsigned &pages)
{
    // Bytes from the MEMTOP of each graphics mode to RAMTOP, the largest of
    // the ones with and without text window (measured in the XL OS).
    static const unsigned mode_gap[16] = {993,  675,  425,  435,  697,  1177, 2185, 4201,
                                          8139, 8139, 8139, 8139, 1155, 665,  4297, 8139};
    // FUNCs that can be executed with a frame active.  In a module, the
    // callers are not known.
    std::set<std::string> framed;
    for(const auto &f : s.funcs)
        if(module_mode || f.second.frame_size)
            framed.insert(f.first);
    for(bool changed = true; changed;)
    {
        changed = false;
        for(const auto &caller : s.call_graph)
            if(framed.count(caller.first))
                for(const auto &callee : caller.second)
                    changed = framed.insert(callee).second || changed;
    }
    std::string routine;
    const auto &code = s.full_code();
    for(size_t i = 0; i < code.size(); i++)
    {
        if(code[i].is_label())
        {
            auto name = codew(code[i]).get_str();
            const std::string prefix = s.label_prefix;
            if(name.compare(0, prefix.size(), prefix) == 0 &&
               s.funcs.count(name.substr(prefix.size())))
                routine = name.substr(prefix.size());
            continue;
        }
        bool screen = code[i].is_tok("TOK_GRAPHICS");
        if((!screen && !code[i].is_tok("TOK_PMGRAPHICS")) || !framed.count(routine))
            continue;
        int mode = -1;
        if(i && code[i - 1].is_tok("TOK_0"))
            mode = 0;
        else if(i && code[i - 1].is_tok("TOK_1"))
            mode = 1;
        else if(i > 1 && (code[i - 2].is_tok("TOK_BYTE") || code[i - 2].is_tok("TOK_NUM")) &&
                (code[i - 1].is_byte() || code[i - 1].is_word()))
            mode = code[i - 1].get_val();
        if(screen)
            gap = std::max(gap, mode_gap[mode < 0 ? 8 : mode & 15]);
        else if(mode != 0)
            pages = std::max(pages, mode == 1 || mode < 0 ? 8u : 4u);
    }
}

std::string exb_common_table(parse &s)
{
    if(!s.has_common && !s.uses_run)
        return std::string();
    // Signature, to check that both programs declare the same COMMON
    unsigned sig = 0x5A17 + s.common_vars.size();
    std::string vars;
    for(auto &v : s.common_vars)
    {
        int t = v.type == VT_FLOAT ? 1
                : v.type == VT_STRING ? 2
                : v.type == VT_UWORD ? 3
                : v.type == VT_LONG ? 4
                                    : 0;
        sig = (sig * 31 + t + 1) & 0xFFFF;
        vars += "\t.byte\t" + std::to_string(t) + "\n\t.word\t" + var_symbol(v.name + type_suffix(v.type)) + "\n";
    }
    return "; COMMON variables table\neb_common_tbl:\n\t.word\t" + std::to_string(sig) +
           "\n\t.byte\t" + std::to_string(s.common_vars.size()) + "\n" + vars;
}

// String concatenation: "A$ + B$ + C$" compiles to
//      A$ TSTR_SET t  B$ TSTR_ADD t  C$ TSTR_ADD t
// where "t" is a hidden string variable.  Each chain in a statement uses its
// own variable, as the results of two chains can be in use at the same time
// (as in "IF A$ + B$ = C$ + D$"); the variables are reused in the next
// statement.  The main code and each FUNC have their own variables, so a
// call in a chain does not overwrite the result being built.
static std::string cat_key(parse &s, size_t k)
{
    return exb_local_key(s.cur_func, std::to_string(k) + "T");
}

// Removes the chains discarded by parser backtracking
static void heal_cat(parse &s)
{
    auto &c = *s.code;
    while(!s.cat_chains.empty())
    {
        size_t k = s.cat_chains.size() - 1, p = s.cat_chains[k];
        if(p + 1 < c.size() &&
           (c[p].is_tok("TOK_TSTR_SET") || c[p].is_tok("TOK__TSTR_TEXT")) && c[p + 1].is_varn() &&
           s.vars.count(cat_key(s, k)) &&
           c[p + 1].get_varn() == (s.vars[cat_key(s, k)] >> 8))
            break;
        s.cat_chains.pop_back();
    }
    while(!s.cat_open.empty() && s.cat_open.back() >= s.cat_chains.size())
        s.cat_open.pop_back();
}

static void start_chain(parse &s, const char *token)
{
    heal_cat(s);
    size_t k = s.cat_chains.size();
    auto key = cat_key(s, k);
    // In a FUNC, the hidden strings are saved in recursive calls as its
    // local variables
    if(!s.vars.count(key) && !s.cur_func.empty() && s.funcs.count(s.cur_func))
        s.funcs[s.cur_func].locals.push_back(key);
    create_var(s, key, VT_STRING);
    s.string_temp_lines[key] = s.linenum;
    s.cat_chains.push_back(s.code->size());
    s.cat_open.push_back(k);
    s.emit_tok(token);
    s.emit_varn(key);
}

bool exb_E_CAT_SET(parse &s)
{
    start_chain(s, "TOK_TSTR_SET");
    return true;
}

// Converts the TEXT to a hidden string, replaced in exb_finalize
bool exb_E_TEXT_STRING(parse &s)
{
    start_chain(s, "TOK__TSTR_TEXT");
    return exb_E_CAT_END(s);
}

bool exb_E_CAT_ADD(parse &s)
{
    heal_cat(s);
    if(s.cat_open.empty())
        return false;
    s.emit_tok("TOK_TSTR_ADD");
    s.emit_varn(cat_key(s, s.cat_open.back()));
    return true;
}

bool exb_E_CAT_END(parse &s)
{
    heal_cat(s);
    if(!s.cat_open.empty())
        s.cat_open.pop_back();
    return true;
}
