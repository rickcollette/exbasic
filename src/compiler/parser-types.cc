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


// parser-types.cc: types of the integer expressions
//
// The parsing tables read an expression with the rules of only one type: WORD,
// UWORD, LONG or floating point.  These functions look at the source to find
// the type before parsing it:
//  - with a floating point value, all is floating point
//  - with a LONG, or with UWORD and signed values, all is LONG
//  - with UWORD and constants from 0 to 65535, all is UWORD
//  - WORD in other cases
// The arguments of functions and the indexes of arrays don't count, as they
// are other expressions.

#include "parser-exbasic.h"
#include "parser.h"

namespace
{
class type_scanner
{
    parse &s;
    size_t p;

  public:
    bool is_long = false;   // a LONG value
    bool is_uword = false;  // an UWORD value
    bool is_float = false;  // a floating point value
    bool is_signed = false; // a WORD value or a negative number
    bool is_other = false;  // strings and other things

    type_scanner(parse &s) : s(s), p(s.pos) {}

    VarType type() const
    {
        if(is_other)
            return VT_UNDEF;
        if(is_float)
            return VT_FLOAT;
        if(is_long || (is_uword && is_signed))
            return VT_LONG;
        return is_uword ? VT_UWORD : VT_WORD;
    }

    // Values and arithmetic operators
    void sum()
    {
        operand();
        while(!is_other && arithmetic())
            operand();
    }

    // Also the right side of a comparison
    void comparison()
    {
        sum();
        if(!is_other && compare())
            sum();
    }

    void operand()
    {
        char c = cur();
        if(c == '-' || c == '+')
        {
            is_signed = is_signed || c == '-';
            p++;
            return operand();
        }
        if(c == '(')
            return group();
        if(is_digit(c) || c == '.')
            return number();
        if(c == '$')
        {
            // Hexadecimal number, or pointer to string
            p++;
            if(!hex_digit(peek()))
                is_other = true;
            while(hex_digit(peek()))
                p++;
            return suffix();
        }
        if(c == '%')
        {
            is_float = true;
            p++;
            if(cur() == '(')
                skip_parens();
            else
                name();
            return;
        }
        if(c == '&' || c == '@')
        {
            // Address of a variable or label
            is_signed = true;
            p++;
            if(peek() == '@')
                p++;
            name();
            if(peek() == '$' || peek() == '%')
                p++;
            if(cur() == '(')
                skip_parens();
            return;
        }
        if(c == '"')
        {
            // "text"$9B"more"
            do
            {
                for(p++; p < s.str.size() && s.str[p] != '"'; p++)
                    ;
                for(p++; peek() == '$' && p + 2 < s.str.size(); p += 3)
                    ;
            } while(peek() == '"');
            return string_value();
        }
        if(!parse::is_word_char(c))
        {
            is_other = true;
            return;
        }
        identifier();
    }

  private:
    char peek() const { return p < s.str.size() ? s.str[p] : 0; }
    char cur()
    {
        while(peek() == ' ' || peek() == '\t')
            p++;
        return peek();
    }
    static bool is_digit(char c) { return c >= '0' && c <= '9'; }
    static bool hex_digit(char c)
    {
        return is_digit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
    }
    std::string name()
    {
        std::string ret;
        while(parse::is_word_char(peek()))
            ret += char(std::toupper((unsigned char)s.str[p++]));
        return ret;
    }

    // "U" or "L" after a number
    void suffix()
    {
        char c = char(std::toupper((unsigned char)peek()));
        char n = p + 1 < s.str.size() ? s.str[p + 1] : 0;
        if((c != 'U' && c != 'L') || parse::is_word_char(n))
            return;
        p++;
        (c == 'U' ? is_uword : is_long) = true;
    }

    void number()
    {
        while(is_digit(peek()))
            p++;
        if(peek() == '.')
        {
            is_float = true;
            p++;
            while(is_digit(peek()))
                p++;
        }
        if(peek() == 'E' || peek() == 'e')
        {
            auto e = p + 1;
            if(e < s.str.size() && (s.str[e] == '-' || s.str[e] == '+'))
                e++;
            if(e < s.str.size() && is_digit(s.str[e]))
            {
                is_float = true;
                p = e;
                while(is_digit(peek()))
                    p++;
            }
        }
        suffix();
    }

    // The abbreviation that ends at the dot includes the parenthesis: "CW.X)",
    // "CU.X)", "CL.X)", "T.X)" for TOSTRING, and "L.X)" with a TEXT or BLOB
    bool hides_paren(size_t dot) const
    {
        size_t b = dot;
        while(b > 0 && parse::is_word_char(s.str[b - 1]))
            b--;
        std::string word;
        for(auto i = b; i < dot; i++)
            word += char(std::toupper((unsigned char)s.str[i]));
        for(auto full : {"CWORD", "CUWORD", "CLONG"})
            if(word.size() >= 2 && is_prefix(word, full))
                return true;
        return (is_prefix(word, "TOSTRING") || is_prefix(word, "LEN")) && buffer_at(dot + 1);
    }
    static bool is_prefix(const std::string &word, const std::string &full)
    {
        return !word.empty() && full.compare(0, word.size(), word) == 0;
    }

    // There is a TEXT or BLOB variable in the position
    bool buffer_at(size_t i) const
    {
        std::string ident;
        while(i < s.str.size() && s.str[i] == ' ')
            i++;
        for(; i < s.str.size() && parse::is_word_char(s.str[i]); i++)
            ident += char(std::toupper((unsigned char)s.str[i]));
        auto variable = s.vars.find(exb_typed_var_key(s, ident));
        if(variable == s.vars.end())
            return false;
        auto type = VarType(variable->second & 0xFF);
        return type == VT_TEXT || type == VT_BLOB;
    }

    // Skips from the parenthesis to the one that closes it
    void skip_parens()
    {
        int depth = 0;
        bool in_string = false;
        for(; p < s.str.size(); p++)
        {
            char c = s.str[p];
            if(c == '"')
                in_string = !in_string;
            else if(in_string)
                continue;
            else if(c == '(' || c == '[')
                depth++;
            else if(c == '.' && hides_paren(p))
                depth++;
            else if((c == ')' || c == ']') && --depth <= 0)
            {
                p++;
                return;
            }
        }
        is_other = true;
    }

    // After the name or the constant
    void string_value()
    {
        is_other = true;
        if(cur() == '(')
            skip_parens();
        while(cur() == '[')
            skip_parens();
    }

    void group()
    {
        auto start = p++;
        type_scanner inner(s);
        inner.p = p;
        inner.sum();
        if(inner.cur() == ')')
        {
            p = inner.p + 1;
            is_long = is_long || inner.is_long;
            is_uword = is_uword || inner.is_uword;
            is_float = is_float || inner.is_float;
            is_signed = is_signed || inner.is_signed;
            is_other = is_other || inner.is_other;
            return;
        }
        // A condition, the value is a WORD
        p = start;
        skip_parens();
        is_signed = true;
    }

    // Skips a word of the language if it is next, also abbreviated: the
    // letters in lower case are optional
    bool take(const char *word)
    {
        cur();
        size_t i = p;
        for(auto w = word; *w; w++, i++)
        {
            char c = i < s.str.size() ? s.str[i] : 0;
            if(c == '.' && std::islower((unsigned char)*w))
            {
                p = i + 1;
                return true;
            }
            if(std::toupper((unsigned char)c) != std::toupper((unsigned char)*w))
                return false;
        }
        char c = i < s.str.size() ? s.str[i] : 0;
        if(parse::is_word_char(c) || c == '.' || c == '$' || c == '%')
            return false;
        p = i;
        return true;
    }

    bool arithmetic()
    {
        char c = cur();
        if(c == '+' || c == '-' || c == '*' || c == '/' || c == '&' || c == '!' || c == '^')
        {
            is_float = is_float || c == '^';
            p++;
            return true;
        }
        return take("Mod") || take("Exor");
    }

    bool compare()
    {
        char c = cur();
        if(c != '=' && c != '<' && c != '>')
            return false;
        p++;
        if((c == '<' && (peek() == '=' || peek() == '>')) || (c == '>' && peek() == '='))
            p++;
        return true;
    }

    void add(VarType t)
    {
        switch(t)
        {
        case VT_LONG:
        case VT_ARRAY_LONG:
            is_long = true;
            break;
        case VT_UWORD:
        case VT_ARRAY_UWORD:
            is_uword = true;
            break;
        case VT_FLOAT:
        case VT_ARRAY_FLOAT:
            is_float = true;
            break;
        case VT_STRING:
        case VT_ARRAY_STRING:
        case VT_TEXT:
            is_other = true;
            break;
        default:
            is_signed = true;
            break;
        }
    }

    // A function, "closed" if its name includes the parenthesis, so that the
    // abbreviation does not have it: "CW.X)"
    void function(VarType t, bool closed = false)
    {
        add(t);
        if(closed && p > 0 && s.str[p - 1] == '.')
        {
            type_scanner argument(s);
            argument.p = p;
            argument.sum();
            if(argument.cur() == ')')
                argument.p++;
            p = argument.p;
        }
        else if(cur() == '(')
            skip_parens();
        else
        {
            // As in "PEEK X"
            type_scanner argument(s);
            argument.p = p;
            argument.operand();
            p = argument.p;
        }
    }

    // "ERR()", the abbreviation "E." does not have the parentheses
    void constant(VarType t)
    {
        add(t);
        if(s.str[p - 1] != '.' && cur() == '(')
            skip_parens();
    }

    void length()
    {
        function(VT_WORD, s.str[p - 1] == '.' && hides_paren(p - 1));
    }

    void identifier()
    {
        auto start = p;
        auto ident = name();
        if(peek() == '$')
        {
            p++;
            return string_value();
        }
        if(peek() == '%')
        {
            p++;
            is_float = true;
        }
        else if(peek() == '.')
            return keyword(start);
        else
        {
            auto f = s.funcs.find(ident);
            auto n = s.native_funcs.find(ident);
            auto typed = exb_typed_var_key(s, ident);
            auto variable = s.vars.find(typed.empty() ? exb_var_key(s, ident) : typed);
            auto label = s.labels.find(ident);
            if(f != s.funcs.end())
                add(f->second.results.empty() ? VT_WORD : f->second.results[0].type);
            else if(n != s.native_funcs.end())
                add(n->second.result_type);
            else if(variable != s.vars.end())
                add(VarType(variable->second & 0xFF));
            else if(label != s.labels.end() && !label->second.is_code())
                add(label->second.get_array_type());
            else
                return keyword(start);
        }
        if(cur() == '(')
            skip_parens();
    }

    void keyword(size_t start)
    {
        p = start;
        if(take("Not"))
            is_other = true;
        else if(take("Abs"))
            operand();
        else if(take("CLong"))
            function(VT_LONG, true);
        else if(take("CUWord"))
            function(VT_UWORD, true);
        else if(take("CWord"))
            function(VT_WORD, true);
        else if(take("Fre"))
        {
            is_signed = true;
            if(cur() == '(')
                skip_parens();
        }
        else if(take("Err") || take("Key"))
            constant(VT_WORD);
        else if(take("RNd"))
            constant(VT_FLOAT);
        else if(take("Len"))
            length();
        else if(take("Time"))
            is_signed = true;
        else
        {
            static const char *const words[] = {"SGn", "Peek", "PAddle", "PTrig", "Stick",
                                                "STRig", "Rand", "Dpeek", "USR", "ADR",
                                                "Val", "ASc", "INSTR", "Int"};
            static const char *const reals[] = {"ATn", "EXp10", "EXP", "LOg10", "LOG", "SQr", "SIn",
                                                "COs"};
            for(auto word : words)
                if(take(word))
                    return function(VT_WORD);
            for(auto word : reals)
                if(take(word))
                    return function(VT_FLOAT);
            // Not defined, the parser gives the error
            name();
            is_signed = true;
            if(cur() == '(')
                skip_parens();
        }
    }
};

bool expression_is(parse &s, VarType type)
{
    type_scanner scan(s);
    scan.comparison();
    return scan.type() == type;
}

bool operand_is(parse &s, VarType type)
{
    s.skipws();
    if(s.peek('(') || s.peek('-') || s.peek('+'))
        return false;
    type_scanner scan(s);
    scan.operand();
    return scan.type() == type;
}
} // namespace

bool exb_E_IS_LONG(parse &s) { return expression_is(s, VT_LONG); }
bool exb_E_IS_UWORD(parse &s) { return expression_is(s, VT_UWORD); }
bool exb_E_LONG_OPERAND(parse &s) { return operand_is(s, VT_LONG); }
bool exb_E_UWORD_OPERAND(parse &s) { return operand_is(s, VT_UWORD); }

// These always fail, with a message
bool exb_E_NEEDS_WORD(parse &s)
{
    s.skipws();
    type_scanner scan(s);
    scan.sum();
    if(scan.type() == VT_LONG || scan.type() == VT_UWORD)
        s.loop_error(std::string("the value is ") + (scan.type() == VT_LONG ? "LONG" : "UWORD") +
                     ", use CWORD() to convert it to WORD");
    return false;
}

bool exb_E_NEEDS_UWORD(parse &s)
{
    s.skipws();
    type_scanner scan(s);
    scan.sum();
    if(scan.type() == VT_LONG || scan.type() == VT_WORD)
        s.loop_error(std::string("the value is ") + (scan.type() == VT_LONG ? "LONG" : "WORD") +
                     ", use CUWORD() to convert it to UWORD");
    return false;
}

bool exb_E_FOR_LONG(parse &s)
{
    return s.loop_error("the variable of FOR must be WORD or UWORD");
}
