/*
 * exBASIC - BASIC compiler for the Atari 8-bit computers
 * Copyright (C) 2017-2025 Daniel Serpell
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

// compile.cc: Main compiler

#include <cctype>
#include "compile.h"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

#include "codestat.h"
#include "os.h"
#include "parser-exbasic.h"
#include "parser.h"
#include "native.h"
#include "parser-actions.h"
#include "peephole.h"
#include "vartype.h"

// Reads a complete source line, respecting ATASCII and ASCII EOL inly
// outside strings.
static int readLine(std::string &r, std::istream &is)
{
    // Special handling of EOL: We allow Unix / DOS line endings - except inside
    // strings, where those bytes are part of the string.
    // To properly split lines then, we must pre-parse the content, skipping
    // comments and keeping track of the strings.
    bool in_string = false;
    bool in_comment = false;
    bool in_start = true;
    int num_lines = 0;
    while(-1 != is.peek())
    {
        char c = is.get();
        r += c;
        if(in_string)
        {
            // Inside strings, consume any char except for the '"'
            // but increase line-number for easier debugging.
            if(c == '\x0A')
                num_lines++;
            else if(c == '\"')
                in_string = false;
            continue;
        }
        // Check for DOS end of line
        if(c == '\x0D' && '\x0A' == is.peek())
        {
            // Check if next char is 0x0A and replace
            c = is.get();
            r[r.size() - 1] = c;
        }
        // Check for any end of line
        if(c == '\x0A' || c == '\x9B')
            return num_lines + 1;
        // Check we are not entering a string or a comment
        if(in_start)
        {
            if(c == '.' || c == '\'')
                in_comment = true;
            if(c != ' ')
                in_start = false;
        }
        if(!in_comment)
        {
            if(c == '\'')
                in_comment = true;
            else if(c == ':')
                in_start = true;
            else if(c == '\"')
                in_string = true;
        }
    }
    return 0;
}

static unsigned estimate_native_instruction_size(std::string text)
{
    auto comment = text.find(';');
    if(comment != std::string::npos)
        text.resize(comment);
    auto first = text.find_first_not_of(" \t");
    if(first == std::string::npos)
        return 0;
    text.erase(0, first);
    if(text.back() == ':')
        return 0;
    std::istringstream input(text);
    std::string opcode, operand;
    input >> opcode;
    std::getline(input, operand);
    auto begin = operand.find_first_not_of(" \t");
    if(begin == std::string::npos)
        operand.clear();
    else
        operand.erase(0, begin);
    if(opcode == ".byte" || opcode == ".word" || opcode == ".dword")
    {
        unsigned width = opcode == ".byte" ? 1 : opcode == ".word" ? 2 : 4;
        unsigned count = 1;
        bool quoted = false;
        for(char c : operand)
        {
            if(c == '"')
                quoted = !quoted;
            else if(c == ',' && !quoted)
                count++;
        }
        return width * count;
    }

    static const std::set<std::string> implied = {
        "brk", "clc", "cld", "cli", "clv", "dex", "dey", "inx", "iny",
        "nop", "pha", "php", "pla", "plp", "rti", "rts", "sec", "sed",
        "sei", "tax", "tay", "tsx", "txa", "txs", "tya"
    };
    static const std::set<std::string> branches = {
        "bcc", "bcs", "beq", "bmi", "bne", "bpl", "bvc", "bvs"
    };
    if(implied.count(opcode))
        return 1;
    if(branches.count(opcode))
        return 2;
    if(opcode == "jsr" || opcode == "jmp")
        return 3;
    if(operand.empty())
        return 1;
    if(operand[0] == '#')
        return 2;
    if(operand[0] == '(')
        return 2;

    static const std::set<std::string> zero_page = {
        "sptr", "saddr", "cptr", "next_instruction", "tmp1", "tmp2", "tmp3",
        "nat_stk"
    };
    auto suffix = operand.find_first_of(", \t");
    auto address = operand.substr(0, suffix);
    if(zero_page.count(address))
        return 2;
    unsigned long value = 0;
    unsigned base = 10;
    size_t first_digit = 0;
    if(!address.empty() && address[0] == '$')
    {
        base = 16;
        first_digit = 1;
    }
    if(first_digit == address.size())
        return 3;
    for(size_t i = first_digit; i < address.size(); i++)
    {
        unsigned digit;
        char c = address[i];
        if(c >= '0' && c <= '9')
            digit = unsigned(c - '0');
        else if(base == 16 && c >= 'a' && c <= 'f')
            digit = unsigned(c - 'a') + 10;
        else if(base == 16 && c >= 'A' && c <= 'F')
            digit = unsigned(c - 'A') + 10;
        else
            return 3;
        if(digit >= base || value > (65535 - digit) / base)
            return 3;
        value = value * base + digit;
    }
    return value <= 255 ? 2 : 3;
}

static std::string runtime_helper_for_token(const std::string &token)
{
    // The routines that use many bytes for strings
    static const std::set<std::string> tokens = {
        "TOK_COPY_STR",  "TOK_CAT_STR",   "TOK_TSTR_SET",   "TOK_TSTR_ADD",
        "TOK_CMP_STR",   "TOK_PRINT_STR", "TOK_STR_IDX",    "TOK_TEXT_COPY",
        "TOK_TEXT_COPY_STR", "TOK_TEXT_CAT", "TOK_TEXT_CAT_STR", "TOK_TEXT_SLICE",
        "TOK_TEXT_TO_STRING", "TOK_TEXT_CMP", "TOK_PRINT_TEXT", "TOK_STR_LEFT",
        "TOK_STR_RIGHT", "TOK_STR_MID",   "TOK_STR_UCASE",  "TOK_STR_LCASE",
        "TOK_STR_LTRIM", "TOK_STR_RTRIM", "TOK_STR_INSTR",  "TOK_STR_MIDSET"};
    return tokens.count(token) ? "EXE_" + token.substr(4) : std::string();
}

// Parses one source line

// Looks for common mistakes in a statement that can't be parsed, to give a
// clear message: unbalanced parentheses and integers that are too big.
static void diagnose_line(const std::string &line, size_t start)
{
    int depth = 0;
    size_t open_pos = 0;
    auto upper = [&](size_t i) { return std::toupper((unsigned char)line[i]); };
    auto name_char = [&](size_t i) {
        return i < line.size() && (std::isalnum((unsigned char)line[i]) || line[i] == '_');
    };
    for(size_t i = start; i < line.size(); i++)
    {
        char c = line[i];
        if(c == '"')
        {
            // Skip the string; doubled quotes are part of it
            for(i++; i < line.size(); i++)
                if(line[i] == '"' && !(i + 1 < line.size() && line[i + 1] == '"'))
                    break;
                else if(line[i] == '"')
                    i++;
            continue;
        }
        // A comment ends the scan
        if(c == '\'')
            break;
        if(upper(i) == 'R' && i + 2 < line.size() && upper(i + 1) == 'E' && upper(i + 2) == 'M' &&
           (i == 0 || !name_char(i - 1)) && !name_char(i + 3))
            break;
        if(c == ':' && depth == 0)
            break;
        if(c == '(')
        {
            if(!depth)
                open_pos = i;
            depth++;
        }
        else if(c == ')')
        {
            if(!depth)
                throw parse_error("')' without '('", i);
            depth--;
        }
        else if(std::isdigit((unsigned char)c) && (i == 0 || !name_char(i - 1)) &&
                (i == 0 || line[i - 1] != '.' ) && (i == 0 || line[i - 1] != '$'))
        {
            // An integer constant, not part of a name or a decimal number
            size_t j = i;
            unsigned long long n = 0;
            while(j < line.size() && std::isdigit((unsigned char)line[j]))
            {
                if(n <= 1000000000)
                    n = n * 10 + (line[j] - '0');
                j++;
            }
            bool fp = j < line.size() && (line[j] == '.' || upper(j) == 'E');
            if(!fp && n > 65535 && !(j < line.size() && upper(j) == 'L'))
            {
                auto text = line.substr(i, j - i);
                throw parse_error("integer constant out of range (max 65535), write " +
                                      (n <= 2147483647 ? text + "L for a LONG value or " : "") +
                                      text + ".0 for a floating point number",
                                  i);
            }
            i = j - 1;
        }
    }
    if(depth > 0)
        throw parse_error("missing ')' for this '('", open_pos);
}

// Writes the listing of a program. The statements after "IF ... THEN" must stay
// in the same line.
class listing_writer
{
    std::ostream &file;
    unsigned columns; // 0 for the long listing
    std::string line; // short listing: line being filled
    std::string unit; // statements that can't be separated
    bool empty = true;

    static bool is_else(const std::string &t)
    {
        return t.compare(0, 3, "EL.") == 0 ||
               (t.compare(0, 4, "ELSE") == 0 && (t.size() == 4 || !parse::is_word_char(t[4])));
    }

    void write_unit()
    {
        if(!columns)
        {
            if(!empty)
                file << unit << "\n";
        }
        else if(unit.size())
        {
            // These are searched at the start of the lines
            bool first = unit.compare(0, 5, "FUNC ") == 0 || unit.compare(0, 2, "D.") == 0 ||
                         unit.compare(0, 8, "DECLARE ") == 0;
            if(line.size() && (first || line.size() + 1 + unit.size() > columns))
                end_line();
            line += (line.empty() ? "" : ":") + unit;
        }
        unit.clear();
        empty = true;
    }

    void end_line()
    {
        if(line.size() > columns)
            std::cerr << "warning: line longer than " << columns
                      << " characters in the listing, an IF ... THEN can't be divided\n";
        if(line.size())
            file << line << '\x9B';
        line.clear();
    }

  public:
    listing_writer(std::ostream &file, unsigned columns): file(file), columns(columns) {}

    // Adds one statement, "joined" if it is after THEN in the same line
    void add(std::string txt, bool joined)
    {
        if(!joined)
        {
            write_unit();
            unit = txt;
            empty = false;
            return;
        }
        txt.erase(0, txt.find_first_not_of(' '));
        if(txt.empty())
            return;
        unit += (is_else(txt) ? " " : columns ? ":" : " : ") + txt;
    }

    // Ends a source line, "after_if" if it has an "IF ... THEN"
    void end_source_line(bool after_if)
    {
        write_unit();
        if(after_if && columns)
            end_line();
    }

    void finish()
    {
        write_unit();
        end_line();
    }
};

static bool parse_line(std::string line, int ln, parse &s, bool show_text,
                       bool short_text, const syntax::sm_list &sl, listing_writer &list)
{
    s.new_line(line, ln);
    s.line_ifs = 0;
    while(s.pos != line.length())
    {
        // Temporary strings of "+" are reused in each statement
        s.cat_chains.clear();
        s.cat_open.clear();
        s.statement_code = s.code->size();
        s.message.clear();
        s.block_error.clear();
        auto stmt_start = s.pos;
        bool after_then = s.line_ifs > 0;
        if(!syntax::parse_start(s, sl) ||
           (s.pos != line.length() && !s.peek(':') && !line_if_else_next(s)))
        {
            if(!s.block_error.empty())
            {
                // Name the statement: "ELIF without IF"
                auto msg = s.block_error;
                size_t b = stmt_start, e;
                while(b < line.size() && line[b] == ' ')
                    b++;
                for(e = b; e < line.size() && std::isalpha((unsigned char)line[e]); e++)
                    ;
                if(e - b >= 2 && (e >= line.size() || line[e] != '.') &&
                   msg.compare(0, 8, "missing ") == 0)
                {
                    std::string kw = line.substr(b, e - b);
                    for(auto &c : kw)
                        c = std::toupper((unsigned char)c);
                    msg = kw + " without " + msg.substr(8);
                }
                throw parse_error(msg, s.block_error_pos);
            }
            diagnose_line(line, stmt_start);
            // Errors found after a complete message are of other readings
            if(!s.message.empty() && s.message_pos >= s.max_pos)
                throw parse_error(s.message, s.message_pos);
            std::string msg = "parse error";
            if(!s.saved_errors.empty())
            {
                // Get min level
                auto ml =
                    std::min_element(s.saved_errors.begin(), s.saved_errors.end(),
                                     [](auto &a, auto &b) { return a.lvl < b.lvl; });
                msg += ", expected: ";
                bool first = true;
                for(const auto &i : s.saved_errors)
                {
                    if(i.lvl == ml->lvl)
                    {
                        if(!first)
                            msg += ", ";
                        msg += i.msg;
                        first = false;
                    }
                }
            }
            throw parse_error(msg, s.max_pos);
        }
        else
        {
            if(short_text)
                list.add(s.expand.get_short(), after_then);
            else if(show_text)
                list.add(s.expand.get(), after_then);
        }

        s.expect(':');
    }
    list.end_source_line(s.line_ifs > 0);
    // Close the "IF ... THEN" of this line
    for(; s.line_ifs > 0; s.line_ifs--)
        if(!close_line_if(s))
            throw parse_error("parse error, missing IF", s.pos);
    return true;
}

static int show_error(std::string msg)
{
    std::cerr << "exbasic: " << msg << "\n";
    return 1;
}

static char printable(char c)
{
    if(c < 32)
        return '.';
    else if(c < 127)
        return c;
    else
        return '.';
}

compiler::compiler()
{
    optimize = true;
    native = true;
    native_all = false;
    native_lean = false;
    extended = true;
    segname = "BYTECODE";
    show_stats = false;
    show_text = false;
    short_text = 0;
    do_debug = false;
}

// One line of source, after expanding INCLUDE
struct src_line
{
    std::string text;
    std::string file;
    int line;   // line number in the file
    int nlines; // number of physical lines
};

static std::string to_upper(std::string s)
{
    for(auto &c : s)
        if(c >= 'a' && c <= 'z')
            c = c - 'a' + 'A';
    return s;
}

// Checks if the line is an INCLUDE "file" directive, returns the file name
static bool is_include(const std::string &line, std::string &fname, bool &bad)
{
    size_t p = 0;
    bad = false;
    while(p < line.size() && (line[p] == ' ' || line[p] == '\t'))
        p++;
    if(to_upper(line.substr(p, 7)) != "INCLUDE")
        return false;
    p += 7;
    // Must be followed by a space or a quote, so "INCLUDEX=1" is a variable
    if(p < line.size() && line[p] != ' ' && line[p] != '\t' && line[p] != '"')
        return false;
    while(p < line.size() && (line[p] == ' ' || line[p] == '\t'))
        p++;
    bad = true;
    if(p >= line.size() || line[p] != '"')
        return true;
    auto e = line.find('"', p + 1);
    if(e == std::string::npos || e == p + 1)
        return true;
    fname = line.substr(p + 1, e - p - 1);
    p = e + 1;
    while(p < line.size() && (line[p] == ' ' || line[p] == '\t'))
        p++;
    if(p < line.size() && line[p] != '\'' && line[p] != '\n' && line[p] != '\r' &&
       line[p] != '\x9B')
        return true;
    bad = false;
    return true;
}

// Reads a source file expanding INCLUDE directives
static std::string read_source(const std::string &fname, std::vector<src_line> &out,
                               std::vector<std::string> &stack,
                               const std::vector<std::string> &include_dirs)
{
    if(stack.size() > 16)
        return "too many nested INCLUDE files";
    for(auto &f : stack)
        if(f == fname)
            return "recursive INCLUDE of '" + fname + "'";
    std::ifstream ifile(fname, std::ios::binary);
    if(!ifile.is_open())
        return "can't open input file '" + fname + "'";
    stack.push_back(fname);
    int ln = 1;
    while(1)
    {
        std::string line;
        int lines = readLine(line, ifile);
        if(!lines && line.empty())
            break;
        std::string inc;
        bool bad;
        if(is_include(line, inc, bad))
        {
            auto where = fname + ":" + std::to_string(ln) + ": ";
            if(bad)
                return where + "invalid INCLUDE, use: INCLUDE \"file\"";
            // Search relative to the current file, then in the include paths
            std::vector<std::string> paths;
            if(!os::path_absolute(inc))
            {
                paths.push_back(os::dir_name(fname));
                paths.insert(paths.end(), include_dirs.begin(), include_dirs.end());
                paths.push_back(os::compiler_path("include"));
            }
            else
                paths.push_back(std::string());
            std::string found;
            for(auto &d : paths)
            {
                auto full = d.empty() ? inc : os::full_path(d, inc);
                std::ifstream t(full, std::ios::binary);
                if(t.is_open())
                {
                    found = full;
                    break;
                }
            }
            if(found.empty())
                return where + "INCLUDE file '" + inc + "' not found";
            auto e = read_source(found, out, stack, include_dirs);
            if(e.size())
                return e;
            // Keep the line count of the INCLUDE line
            out.push_back({"\n", fname, ln, lines ? lines : 1});
        }
        else
            out.push_back({line, fname, ln, lines ? lines : 1});
        ln += lines;
    }
    stack.pop_back();
    return std::string();
}

// Calls the function with each symbol in a line of assembly: not in the strings
// and comments, and not the local labels ("@name") and commands (".name").
static void each_symbol(const std::string &line,
                        const std::function<void(size_t, size_t)> &found)
{
    bool in_string = false;
    for(size_t p = 0; p < line.size();)
    {
        char c = line[p];
        if(c == '"')
            in_string = !in_string;
        else if(c == ';' && !in_string)
            return;
        else if(!in_string && (std::isalnum((unsigned char)c) || c == '_' || c == '@' || c == '.'))
        {
            size_t start = p;
            while(p < line.size() && (std::isalnum((unsigned char)line[p]) ||
                                      line[p] == '_' || line[p] == '@' || line[p] == '.'))
                p++;
            if(std::isalpha((unsigned char)c) || c == '_')
                found(start, p - start);
            continue;
        }
        p++;
    }
}

// Returns true if the USR at that position calls a routine of the runtime that
// keeps the variables (like SOUND without parameters)
static bool calls_runtime(const std::vector<codew> &code, size_t i)
{
    if(i < 3 || !code[i - 1].is_tok("TOK_USR_ADDR") || !code[i - 3].is_tok("TOK_NUM") ||
       !code[i - 2].is_sword())
        return false;
    auto name = code[i - 2].get_str();
    return name.compare(0, 3, "eb_") && name.compare(0, 6, "CLEAR_");
}

// Selects the variables that the machine code uses the most, to place them in
// page zero: each use is one byte and one cycle less.
static std::set<std::string> select_zero_page(std::vector<codew> &code,
                                              const std::set<std::string> &variables, int count)
{
    std::map<std::string, int> uses;
    for(auto &c : code)
    {
        if(!c.is_asm())
            continue;
        auto line = c.to_asm();
        each_symbol(line, [&](size_t start, size_t length) {
            auto symbol = line.substr(start, length);
            if(start && line[start - 1] != '<' && line[start - 1] != '>' && variables.count(symbol))
                uses[symbol]--;
        });
    }
    std::vector<std::pair<int, std::string>> order;
    for(const auto &use : uses)
        order.emplace_back(use.second, use.first);
    std::sort(order.begin(), order.end());
    std::set<std::string> result;
    for(int i = 0; i < count && i < int(order.size()); i++)
        result.insert(order[i].second);
    return result;
}

// BASIC module interfaces are deliberately small, versioned JSON files.  The
// compiler still parses the original source when importing a module so all
// optimizers see one typed program, while the sibling object is hash-checked
// and linked as the separately produced module artifact.
struct module_info
{
    std::string name, target, source, object_hash, source_hash;
    std::set<std::string> public_names;
    std::vector<std::string> signatures, dependencies, include_files, include_hashes;
    compiler::startup_needs needs;
};

static std::string trim_copy(const std::string &s)
{
    auto a = s.find_first_not_of(" \t\r\n\x9b");
    if(a == std::string::npos)
        return std::string();
    auto b = s.find_last_not_of(" \t\r\n\x9b");
    return s.substr(a, b - a + 1);
}

static bool keyword_line(const std::string &line, const std::string &keyword,
                         std::string *rest = nullptr)
{
    auto text = trim_copy(line);
    auto upper = to_upper(text);
    if(upper.compare(0, keyword.size(), keyword) ||
       (text.size() > keyword.size() && text[keyword.size()] != ' ' &&
        text[keyword.size()] != '\t'))
        return false;
    if(rest)
        *rest = trim_copy(text.substr(keyword.size()));
    return true;
}

static std::string first_ident(const std::string &text)
{
    size_t p = 0;
    while(p < text.size() && (text[p] == ' ' || text[p] == '\t'))
        p++;
    size_t b = p;
    while(p < text.size() &&
          (std::isalnum((unsigned char)text[p]) || text[p] == '_' || text[p] == '$' ||
           text[p] == '%' || text[p] == '&' || text[p] == '^' || text[p] == '#' ||
           text[p] == '!'))
        p++;
    return text.substr(b, p - b);
}

static uint64_t fnv1a_bytes(std::istream &in)
{
    uint64_t hash = UINT64_C(1469598103934665603);
    char data[4096];
    while(in)
    {
        in.read(data, sizeof(data));
        auto count = in.gcount();
        for(std::streamsize i = 0; i < count; i++)
        {
            hash ^= (unsigned char)data[i];
            hash *= UINT64_C(1099511628211);
        }
    }
    return hash;
}

static std::string file_hash(const std::string &name)
{
    std::ifstream in(name, std::ios::binary);
    if(!in)
        return std::string();
    auto value = fnv1a_bytes(in);
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(16) << value;
    return out.str();
}

static std::string json_quote(const std::string &s)
{
    std::string out = "\"";
    for(unsigned char c : s)
    {
        if(c == '\\' || c == '"')
            out += '\\', out += char(c);
        else if(c == '\n')
            out += "\\n";
        else if(c >= 32)
            out += char(c);
    }
    return out + "\"";
}

static std::string json_string_field(const std::string &json, const std::string &field)
{
    auto p = json.find("\"" + field + "\"");
    if(p == std::string::npos || (p = json.find(':', p)) == std::string::npos ||
       (p = json.find('"', p)) == std::string::npos)
        return std::string();
    std::string out;
    for(++p; p < json.size(); p++)
    {
        if(json[p] == '"')
            break;
        if(json[p] == '\\' && p + 1 < json.size())
            p++;
        out += json[p];
    }
    return out;
}

static std::vector<std::string> json_string_array(const std::string &json,
                                                   const std::string &field)
{
    std::vector<std::string> out;
    auto p = json.find("\"" + field + "\"");
    if(p == std::string::npos || (p = json.find('[', p)) == std::string::npos)
        return out;
    auto end = json.find(']', ++p);
    while(p < end)
    {
        p = json.find('"', p);
        if(p == std::string::npos || p >= end)
            break;
        std::string value;
        for(++p; p < end && json[p] != '"'; p++)
        {
            if(json[p] == '\\' && p + 1 < end)
                p++;
            value += json[p];
        }
        out.push_back(value);
        if(p < end)
            p++;
    }
    return out;
}

// Returns 0 if the field is missing, as in the interfaces of old versions
static unsigned json_number_field(const std::string &json, const std::string &field)
{
    auto p = json.find("\"" + field + "\": ");
    return p == json.npos ? 0 : unsigned(std::strtoul(json.c_str() + p + field.size() + 4,
                                                      nullptr, 10));
}

static std::string read_interface(const std::string &name, module_info &info)
{
    std::ifstream in(name, std::ios::binary);
    if(!in)
        return "can't open module interface '" + name + "'";
    std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if(json.find("\"schema_version\": 1") == std::string::npos ||
       json.find("\"compiler_abi\": 2") == std::string::npos)
        return "module interface '" + name + "' is from another version of the compiler, compile "
               "the module again";
    info.name = json_string_field(json, "module");
    info.target = json_string_field(json, "target");
    info.source = json_string_field(json, "source");
    info.object_hash = json_string_field(json, "object_hash");
    info.source_hash = json_string_field(json, "source_hash");
    info.signatures = json_string_array(json, "signatures");
    info.dependencies = json_string_array(json, "dependencies");
    info.include_files = json_string_array(json, "include_files");
    info.include_hashes = json_string_array(json, "include_hashes");
    info.needs.fp = json_number_field(json, "uses_fp") != 0;
    info.needs.screen_gap = json_number_field(json, "screen_gap");
    info.needs.pm_pages = json_number_field(json, "pm_pages");
    for(auto &member : json_string_array(json, "public"))
        info.public_names.insert(to_upper(member));
    if(info.name.empty() || info.source.empty() || info.object_hash.empty())
        return "module interface '" + name + "' is incomplete";
    return std::string();
}

static bool parse_import(const std::string &line, std::string &name, std::string &alias)
{
    std::string rest;
    if(!keyword_line(line, "IMPORT", &rest))
        return false;
    name = first_ident(rest);
    alias = name;
    auto p = rest.find_first_of(" \t");
    if(p != std::string::npos)
    {
        auto tail = trim_copy(rest.substr(p));
        std::string as_rest;
        if(keyword_line(tail, "AS", &as_rest))
            alias = first_ident(as_rest);
    }
    return !name.empty() && !alias.empty();
}

static std::string rewrite_qualified(const std::string &line,
    const std::map<std::string, module_info> &aliases, std::string &error)
{
    std::string out;
    bool in_string = false;
    for(size_t p = 0; p < line.size();)
    {
        char c = line[p];
        if(c == '"')
        {
            in_string = !in_string;
            out += c;
            p++;
            continue;
        }
        if(!in_string && c == '\'')
        {
            out += line.substr(p);
            break;
        }
        if(!in_string && (std::isalpha((unsigned char)c) || c == '_'))
        {
            size_t b = p++;
            while(p < line.size() &&
                  (std::isalnum((unsigned char)line[p]) || line[p] == '_'))
                p++;
            auto qualifier = line.substr(b, p - b);
            if(p < line.size() && line[p] == '.' && p + 1 < line.size())
            {
                size_t mb = ++p;
                while(p < line.size() &&
                      (std::isalnum((unsigned char)line[p]) || line[p] == '_' ||
                       line[p] == '$' || line[p] == '%' || line[p] == '&' ||
                       line[p] == '^' || line[p] == '#' || line[p] == '!'))
                    p++;
                auto member = line.substr(mb, p - mb);
                auto found = aliases.find(to_upper(qualifier));
                if(found != aliases.end())
                {
                    if(!found->second.public_names.count(to_upper(member)))
                    {
                        error = "module '" + found->second.name + "' has no public member '" +
                                member + "'";
                        return std::string();
                    }
                    out += found->second.name + "0" + member;
                    continue;
                }
                out += qualifier + "." + member;
                continue;
            }
            out += qualifier;
            continue;
        }
        out += c;
        p++;
    }
    return out;
}

static std::string prefix_members(const std::string &line, const std::string &module,
                                  const std::set<std::string> &members)
{
    std::string out;
    bool in_string = false;
    for(size_t p = 0; p < line.size();)
    {
        char c = line[p];
        if(c == '"')
            in_string = !in_string;
        if(!in_string && c == '\'')
        {
            out += line.substr(p);
            break;
        }
        if(!in_string && (std::isalpha((unsigned char)c) || c == '_'))
        {
            size_t b = p++;
            while(p < line.size() &&
                  (std::isalnum((unsigned char)line[p]) || line[p] == '_' ||
                   line[p] == '$' || line[p] == '%' || line[p] == '&' || line[p] == '^' ||
                   line[p] == '#' || line[p] == '!'))
                p++;
            auto ident = line.substr(b, p - b);
            if((b == 0 || line[b - 1] != '@') && members.count(to_upper(ident)))
                out += module + "0" + ident;
            else
                out += ident;
            continue;
        }
        out += c;
        p++;
    }
    return out;
}

// Splits a list at the commas that are not inside parentheses
static std::vector<std::string> split_items(const std::string &list)
{
    std::vector<std::string> ret(1);
    int depth = 0;
    for(char c : list)
    {
        depth += c == '(' ? 1 : c == ')' ? -1 : 0;
        if(c == ',' && !depth)
            ret.emplace_back();
        else
            ret.back() += c;
    }
    for(auto &item : ret)
        item = trim_copy(item);
    return ret;
}

static std::vector<std::string> split_statements(const std::string &line);
static bool return_with_value(const std::string &st);
static bool interface_func_returns_value(const std::string &signature);

static std::string analyze_module(std::vector<src_line> &src, module_info &info,
                                  bool transform,
                                  const std::map<std::string, module_info> &aliases)
{
    bool header = false, ended = false;
    int function_depth = 0;
    std::set<std::string> members;
    bool public_func = false, returns_value = false;
    for(size_t i = 0; i < src.size(); i++)
    {
        auto text = trim_copy(src[i].text);
        if(text.empty() || text[0] == '\'')
            continue;
        std::string rest;
        if(!header)
        {
            if(!keyword_line(text, "MODULE", &rest) || first_ident(rest).empty())
                return src[i].file + ":" + std::to_string(src[i].line) +
                       ": module source must begin with MODULE name";
            info.name = first_ident(rest);
            header = true;
            continue;
        }
        if(keyword_line(text, "ENDMODULE"))
        {
            if(function_depth)
                return src[i].file + ":" + std::to_string(src[i].line) +
                       ": ENDMODULE inside FUNC";
            ended = true;
            continue;
        }
        if(ended)
            return src[i].file + ":" + std::to_string(src[i].line) +
                   ": statements after ENDMODULE are not allowed";
        auto error = [&](const std::string &msg) {
            return src[i].file + ":" + std::to_string(src[i].line) + ": " + msg;
        };
        auto add_member = [&](const std::string &name, const std::string &signature,
                              bool is_public) {
            members.insert(to_upper(name));
            if(is_public)
            {
                info.public_names.insert(to_upper(name));
                info.signatures.push_back(signature);
            }
        };
        bool first = true;
        for(const auto &statement : split_statements(text))
        {
            auto decl = trim_copy(statement);
            bool is_public = keyword_line(decl, "PUBLIC", &rest);
            if(is_public && !first)
                return error("PUBLIC must be at the start of the line");
            first = false;
            if(is_public)
                decl = rest;
            std::string after;
            if(keyword_line(decl, "ENDFUNC"))
            {
                // The result type is not declared: it is WORD, as the ones with
                // other types need a suffix in the name
                if(function_depth == 1 && public_func && returns_value &&
                   !interface_func_returns_value(info.signatures.back()))
                    info.signatures.back() += " AS WORD";
                if(function_depth)
                    function_depth--;
            }
            else if(keyword_line(decl, "FUNC", &after))
            {
                auto name = first_ident(after);
                if(name.empty())
                    return "invalid FUNC declaration in module '" + info.name + "'";
                add_member(name, decl, is_public);
                public_func = is_public;
                returns_value = false;
                function_depth++;
            }
            else if(function_depth)
                returns_value = returns_value || return_with_value(decl);
            else if(keyword_line(decl, "DIM", &after))
            {
                for(const auto &item : split_items(after))
                {
                    auto name = first_ident(item);
                    if(name.empty())
                        return "invalid DIM declaration in module '" + info.name + "'";
                    add_member(name, "DIM " + item, is_public);
                }
            }
            else if(keyword_line(decl, "DECLARE NATIVE FUNC", &after))
                add_member(first_ident(after), decl, is_public);
            else
            {
                std::string import_name, import_alias;
                if(parse_import(decl, import_name, import_alias))
                    info.dependencies.push_back(import_name);
                else if(!decl.empty())
                    return error("modules cannot contain top-level executable statements");
            }
        }
    }
    if(!header || !ended)
        return "module source is missing ENDMODULE";
    if(!transform)
        return std::string();
    for(size_t i = 0; i < src.size(); i++)
    {
        auto text = trim_copy(src[i].text);
        if(keyword_line(text, "MODULE") || keyword_line(text, "ENDMODULE"))
        {
            src[i].text = "\n";
            continue;
        }
        std::string import_name, import_alias;
        if(parse_import(text, import_name, import_alias))
        {
            src[i].text = "\n";
            continue;
        }
        std::string rest;
        if(keyword_line(text, "PUBLIC", &rest))
            src[i].text = rest + "\n";
        std::string error;
        src[i].text = rewrite_qualified(src[i].text, aliases, error);
        if(!error.empty())
            return src[i].file + ":" + std::to_string(src[i].line) + ": " + error;
        src[i].text = prefix_members(src[i].text, info.name, members);
    }
    return std::string();
}

// Splits a line in statements, skipping strings and comments
static std::vector<std::string> split_statements(const std::string &line)
{
    std::vector<std::string> ret(1);
    bool in_str = false;
    for(size_t i = 0; i < line.size(); i++)
    {
        char c = line[i];
        if(in_str)
        {
            if(c == '"')
                in_str = false;
            ret.back() += c;
            continue;
        }
        if(c == '\'' || c == '\n' || c == '\r' || c == '\x9B')
            break;
        if(c == '"')
            in_str = true;
        if(c == ':')
            ret.emplace_back();
        else
            ret.back() += c;
    }
    for(auto &r : ret)
    {
        size_t a = r.find_first_not_of(" \t");
        r = (a == std::string::npos) ? std::string() : r.substr(a);
    }
    return ret;
}

// Returns true if the statement is a RETURN with a value, also after
// "IF ... THEN"
static bool return_with_value(const std::string &st)
{
    auto u = to_upper(st);
    // The word at position p is the keyword, or an abbreviation with at least
    // "min" letters
    auto keyword = [&](size_t p, const std::string &w, size_t min) -> size_t {
        size_t n = 0;
        while(n < w.size() && p + n < u.size() && u[p + n] == w[n])
            n++;
        if(n >= min && p + n < u.size() && u[p + n] == '.')
            return n + 1;
        return n == w.size() && (p + n == u.size() || !parse::is_word_char(u[p + n])) ? n : 0;
    };
    // Check the statements after THEN and ELSE, outside strings
    bool in_str = false;
    for(size_t i = 0; i < u.size(); i++)
    {
        if(u[i] == '"')
            in_str = !in_str;
        else if(!in_str && u[i] == '\'')
            break;
        else if(!in_str && i && !parse::is_word_char(u[i - 1]))
        {
            size_t n = keyword(i, "THEN", 1);
            if(!n)
                n = keyword(i, "ELSE", 2);
            auto a = n ? u.find_first_not_of(" \t", i + n) : u.npos;
            if(a != u.npos && return_with_value(u.substr(a)))
                return true;
        }
    }
    auto len = keyword(0, "RETURN", 3);
    if(!len)
        return false;
    auto rest = u.find_first_not_of(" \t", len);
    return rest != u.npos && u[rest] != '\'' && !keyword(rest, "ELSE", 2);
}

// Returns the position after the FUNC keyword, or 0 if not a FUNC line
static size_t func_header(const std::string &line)
{
    size_t p = line.find_first_not_of(" \t");
    if(p == std::string::npos || to_upper(line.substr(p, 4)) != "FUNC")
        return 0;
    if(p + 4 >= line.size() || (line[p + 4] != ' ' && line[p + 4] != '\t'))
        return 0;
    return p + 4;
}

// Returns the position after DECLARE for a native declaration line.
static size_t native_decl_header(const std::string &line)
{
    static const std::string word = "DECLARE";
    size_t p = line.find_first_not_of(" \t"), n = 0;
    if(p == std::string::npos)
        return 0;
    auto u = to_upper(line.substr(p));
    while(n < word.size() && n < u.size() && u[n] == word[n])
        n++;
    if(!n || n >= u.size())
        return 0;
    if(u[n] == '.')
    {
        // Also the abbreviation of other statements
        auto a = u.find_first_not_of(" \t", ++n);
        return a != u.npos && u.compare(a, 6, "NATIVE") == 0 ? p + n : 0;
    }
    return n == word.size() && (u[n] == ' ' || u[n] == '\t') ? p + n : 0;
}

// Pre-scan: registers all FUNC signatures, so calls can appear before the
// definition.
static std::string prescan_funcs(parse &s, const std::vector<src_line> &src)
{
    for(size_t i = 0; i < src.size(); i++)
    {
        auto native_pos = native_decl_header(src[i].text);
        if(native_pos)
        {
            s.new_line(src[i].text, i + 1);
            s.pos = native_pos;
            auto err = exb_register_native(s, src[i].line);
            if(err.size())
                return src[i].file + ":" + std::to_string(src[i].line) + ": " + err;
            continue;
        }
        auto pos = func_header(src[i].text);
        if(!pos)
            continue;
        // Search RETURN with value up to ENDFUNC
        bool value = false;
        bool end = false;
        for(size_t j = i; j < src.size() && !end; j++)
            for(auto &x : split_statements(src[j].text))
            {
                end = end || to_upper(x).compare(0, 7, "ENDFUNC") == 0;
                value = value || (!end && return_with_value(x));
            }
        s.new_line(src[i].text, i + 1);
        s.pos = pos;
        auto err = exb_register_func(s, src[i].line, value);
        if(err.size())
            return src[i].file + ":" + std::to_string(src[i].line) + ": " + err;
    }
    return std::string();
}

static bool interface_func_returns_value(const std::string &signature)
{
    auto open = signature.find('(');
    auto close = signature.rfind(')');
    auto name = open == std::string::npos ? signature : signature.substr(0, open);
    if(name.find_first_of("$%&^") != std::string::npos)
        return true;
    if(close != std::string::npos &&
       signature.find_first_not_of(" \t\r\n", close + 1) != std::string::npos)
        return true;
    return false;
}

static std::string prescan_imported_funcs(parse &s,
                                          const std::vector<std::string> &signatures)
{
    for(const auto &signature : signatures)
    {
        auto pos = func_header(signature);
        if(!pos)
            return "invalid FUNC signature in module interface: " + signature;
        s.new_line(signature + "\n", 0);
        s.pos = pos;
        auto error = exb_register_func(s, 0, interface_func_returns_value(signature));
        if(!error.empty())
            return error;
    }
    return std::string();
}

// Calls a runtime routine before the first statement
static void insert_startup_call(std::vector<codew> &code, const std::string &routine)
{
    const std::vector<codew> call = {codew::ctok("TOK_NUM", 0), codew::cword(routine, 0),
                                     codew::ctok("TOK_USR_ADDR", 0),
                                     codew::ctok("TOK_USR_CALL", 0)};
    code.insert(code.begin(), call.begin(), call.end());
}

bool compiler::has_parsed_program(const std::string &input_filename) const
{
    return parsed_program && parsed_program_input == input_filename;
}

static std::string find_module_interface(const std::string &name, const std::string &from,
                                         const std::vector<std::string> &paths)
{
    std::vector<std::string> search{from};
    search.insert(search.end(), paths.begin(), paths.end());
    return os::search_path(search, name + ".exi");
}

static std::string detect_module_source_cycle(const module_info &root,
                                              const std::string &root_file,
                                              const std::vector<std::string> &include_dirs)
{
    std::set<std::string> visiting, visited;
    std::function<std::string(const module_info &, const std::string &)> walk;
    walk = [&](const module_info &info, const std::string &file) -> std::string {
        auto key = to_upper(info.name);
        if(visiting.count(key))
            return "circular module import involving '" + info.name + "'";
        if(visited.count(key))
            return std::string();
        visiting.insert(key);
        for(const auto &dependency_name : info.dependencies)
        {
            std::vector<std::string> search{os::dir_name(file)};
            search.insert(search.end(), include_dirs.begin(), include_dirs.end());
            auto dependency_file = os::search_path(search, dependency_name + ".bas");
            if(dependency_file.empty())
                continue;
            std::vector<src_line> dependency_source;
            std::vector<std::string> stack;
            auto error = read_source(dependency_file, dependency_source, stack, include_dirs);
            if(!error.empty())
                return error;
            module_info dependency;
            error = analyze_module(dependency_source, dependency, false, {});
            if(!error.empty())
                return error;
            if(to_upper(dependency.name) != to_upper(dependency_name))
                return "module source '" + dependency_file + "' declares module '" +
                       dependency.name + "', not '" + dependency_name + "'";
            error = walk(dependency, dependency_file);
            if(!error.empty())
                return error;
        }
        visiting.erase(key);
        visited.insert(key);
        return std::string();
    };
    return walk(root, root_file);
}

static std::string mangle_module_signature(const module_info &info,
                                           const std::string &signature)
{
    auto upper = to_upper(signature);
    size_t p = std::string::npos;
    if(upper.compare(0, 4, "FUNC") == 0)
        p = 4;
    else if(upper.compare(0, 3, "DIM") == 0)
        p = 3;
    else if(upper.compare(0, 19, "DECLARE NATIVE FUNC") == 0)
        p = 19;
    if(p == std::string::npos)
        return signature;
    while(p < signature.size() && (signature[p] == ' ' || signature[p] == '\t'))
        p++;
    auto name = first_ident(signature.substr(p));
    return signature.substr(0, p) + info.name + "0" + name +
           signature.substr(p + name.size());
}

static std::string expand_modules(std::vector<src_line> &main_source,
                                  const std::string &main_file,
                                  const std::vector<std::string> &include_dirs,
                                  const std::string &target,
                                  std::vector<std::string> &module_objects,
                                  std::vector<compiler::debug_module> &debug_modules,
                                  std::vector<std::string> &function_signatures,
                                  std::vector<std::string> &function_names,
                                  std::vector<std::string> &global_names,
                                  compiler::startup_needs &needs,
                                  std::vector<src_line> &declarations)
{
    needs = compiler::startup_needs();
    std::set<std::string> loaded, visiting;
    std::map<std::string, module_info> main_aliases;

    std::function<std::string(const std::string &, const std::string &, module_info &)> load;
    load = [&](const std::string &requested, const std::string &from, module_info &result) {
        auto interface_name = find_module_interface(requested, from, include_dirs);
        if(interface_name.empty())
            return "module interface '" + requested + ".exi' not found";
        module_info info;
        auto error = read_interface(interface_name, info);
        if(!error.empty())
            return error;
        if(to_upper(info.name) != to_upper(requested))
            return "module interface '" + interface_name + "' declares module '" + info.name +
                   "', not '" + requested + "'";
        if(!target.empty() && info.target != target)
            return "module '" + info.name + "' targets '" + info.target +
                   "', but this compilation targets '" + target + "'";
        auto key = to_upper(info.name);
        if(visiting.count(key))
            return "circular module import involving '" + info.name + "'";
        if(loaded.count(key))
        {
            result = info;
            return std::string();
        }
        auto object_name = os::add_extension(interface_name, ".o");
        if(file_hash(object_name) != info.object_hash)
            return "module object '" + object_name + "' does not match its interface";
        if(std::find(module_objects.begin(), module_objects.end(), object_name) ==
           module_objects.end())
            module_objects.push_back(object_name);
        needs.add(info.needs);
        visiting.insert(key);
        for(const auto &dependency_name : info.dependencies)
        {
            module_info dependency;
            error = load(dependency_name, os::dir_name(interface_name), dependency);
            if(!error.empty())
                return error;
        }
        auto source_name = info.source;
        if(!os::path_absolute(source_name))
            source_name = os::full_path(os::dir_name(interface_name), source_name);
        auto current_source_hash = file_hash(source_name);
        if(!current_source_hash.empty() && current_source_hash != info.source_hash)
            return "module source '" + source_name + "' changed after its interface was built";
        for(size_t i = 0; i < info.include_files.size() && i < info.include_hashes.size(); i++)
        {
            auto hash = file_hash(info.include_files[i]);
            if(!hash.empty() && hash != info.include_hashes[i])
                return "file '" + info.include_files[i] + "' of module '" + info.name +
                       "' changed after its interface was built";
        }

        for(const auto &signature : info.signatures)
        {
            auto mangled = mangle_module_signature(info, signature);
            std::string rest;
            if(keyword_line(mangled, "FUNC", &rest))
            {
                function_signatures.push_back(mangled);
                // The labels don't have the type suffix
                auto name = to_upper(first_ident(rest));
                function_names.push_back(name.substr(0, name.find_first_of("$%&^#!")));
            }
            else if(keyword_line(mangled, "DIM", &rest))
            {
                global_names.push_back(to_upper(first_ident(rest)));
                declarations.push_back({mangled + "\n", interface_name, 0, 1});
            }
            else if(keyword_line(mangled, "DECLARE NATIVE FUNC"))
                declarations.push_back({mangled + "\n", interface_name, 0, 1});
        }
        visiting.erase(key);
        loaded.insert(key);
        compiler::debug_module debug{info.name, info.target, object_name, {}};
        for(const auto &member : info.public_names)
            debug.public_members.push_back(member);
        debug_modules.push_back(debug);
        result = info;
        return std::string();
    };

    for(auto &line : main_source)
    {
        std::string name, alias;
        if(!parse_import(line.text, name, alias))
            continue;
        module_info info;
        auto error = load(name, os::dir_name(main_file), info);
        if(!error.empty())
            return line.file + ":" + std::to_string(line.line) + ": " + error;
        auto key = to_upper(alias);
        if(main_aliases.count(key))
            return line.file + ":" + std::to_string(line.line) +
                   ": duplicate module alias '" + alias + "'";
        main_aliases[key] = info;
        line.text = "\n";
    }
    for(auto &line : main_source)
    {
        std::string error;
        line.text = rewrite_qualified(line.text, main_aliases, error);
        if(!error.empty())
            return line.file + ":" + std::to_string(line.line) + ": " + error;
    }
    return std::string();
}

// Divides the assembly of a module in parts, selected with the symbol EXB_PART:
// one with the variables and one for each function (or more than one, if they
// share code).  The linker adds to the program only the parts used.  Returns
// the number of parts.
static int divide_module(std::string &assembly, const std::string &name)
{
    std::vector<std::string> lines;
    std::istringstream in(assembly);
    for(std::string line; std::getline(in, line);)
        lines.push_back(line);

    // Names of the module that the program can't see: the variables that are not
    // declared and the DATA.  Adds the module to the name, the program can have
    // another one with the same name.
    const std::string prefix = to_upper(name) + "0", exported = "\t.export\t";
    std::map<std::string, std::string> renamed;
    std::set<std::string> symbols;
    for(auto &line : lines)
    {
        if(line.compare(0, 9, "\t.export ") == 0)
            line[8] = '\t';
        if(line.compare(0, exported.size(), exported) != 0)
            continue;
        auto symbol = line.substr(exported.size());
        auto start = symbol.compare(0, 3, "eb_") ? 0 : symbol.find('_', 3) + 1;
        if(start && symbol.compare(start, prefix.size(), prefix))
        {
            auto changed = symbol;
            changed.insert(start, prefix);
            renamed[symbol] = changed;
            symbols.insert(changed);
        }
        else
            symbols.insert(symbol);
    }
    for(auto &line : lines)
    {
        std::string changed;
        size_t last = 0;
        each_symbol(line, [&](size_t start, size_t length) {
            auto it = renamed.find(line.substr(start, length));
            if(it == renamed.end())
                return;
            changed += line.substr(last, start - last) + it->second;
            last = start + length;
        });
        line = changed + line.substr(last);
    }

    // The header is common to all, also the names of other modules.  Next are the
    // variables and then the code.
    auto header_end = std::find(lines.begin(), lines.end(), "; Variables");
    auto code_start = std::find(header_end, lines.end(), "; Bytecode");
    std::vector<std::vector<std::string>> blocks(1);
    header_end = std::stable_partition(header_end, code_start, [](const std::string &line) {
        return line.compare(0, 9, "\t.import\t") == 0;
    });
    blocks[0].assign(header_end, code_start);
    std::map<std::string, size_t> owner;
    for(auto it = code_start; it != lines.end(); ++it)
    {
        auto next = it + 1;
        if(next != lines.end() && it->compare(0, 10, "\t.segment ") == 0 &&
           next->compare(0, exported.size() + 7, exported + "eb_lbl_") == 0 &&
           it->find("\"DATA\"") == std::string::npos)
            blocks.emplace_back();
        blocks.back().push_back(*it);
        auto label = it->find(':');
        if(label && label != std::string::npos &&
           (std::isalpha((unsigned char)(*it)[0]) || (*it)[0] == '_'))
            owner[it->substr(0, label)] = blocks.size() - 1;
    }
    // Join the blocks that use the internal labels of other ones
    std::vector<size_t> part(blocks.size());
    for(size_t i = 0; i < part.size(); i++)
        part[i] = i;
    for(size_t i = 0; i < blocks.size(); i++)
        for(const auto &line : blocks[i])
            each_symbol(line, [&](size_t start, size_t length) {
                auto symbol = line.substr(start, length);
                auto it = owner.find(symbol);
                if(it == owner.end() || symbols.count(symbol) || part[it->second] == part[i])
                    return;
                auto from = std::max(part[i], part[it->second]),
                     to = std::min(part[i], part[it->second]);
                std::replace(part.begin(), part.end(), from, to);
            });

    std::ostringstream out;
    for(auto it = lines.begin(); it != header_end; ++it)
        out << *it << "\n";
    for(const auto &symbol : symbols)
        out << "\t.global\t" << symbol << "\n";
    out << "; Each part is one object of the module, without EXB_PART writes all\n"
           ".ifndef EXB_PART\n"
           "EXB_PART = 0\n"
           ".endif\n";
    int parts = 0;
    for(size_t i = 0; i < blocks.size(); i++)
    {
        if(part[i] != i)
            continue;
        parts++;
        out << ".if EXB_PART = 0 .or EXB_PART = " << parts << "\n";
        for(size_t j = i; j < blocks.size(); j++)
            if(part[j] == i)
                for(const auto &line : blocks[j])
                    if(line.compare(0, exported.size(), exported) != 0)
                        out << line << "\n";
        out << ".endif\n";
    }
    assembly = out.str();
    return parts;
}

int compiler::compile_module(std::string input_filename, std::string object_filename,
                             std::string interface_filename, const syntax::sm_list &sl,
                             bool keep_asm, const std::vector<std::string> &asm_opts,
                             bool asm_listing)
{
    std::vector<src_line> source;
    std::vector<std::string> stack;
    auto error = read_source(input_filename, source, stack, include_dirs);
    if(!error.empty())
        return show_error(error);
    module_info info;
    error = analyze_module(source, info, false, {});
    if(!error.empty())
        return show_error(error);
    error = detect_module_source_cycle(info, input_filename, include_dirs);
    if(!error.empty())
        return show_error(error);

    auto asm_name = keep_asm ? os::add_extension(object_filename, ".asm")
                             : object_filename + ".module.asm";
    module_objects.clear();
    debug_modules.clear();
    imported_function_signatures.clear();
    imported_function_names.clear();
    imported_global_names.clear();
    std::vector<src_line> declarations;
    error = expand_modules(source, input_filename, include_dirs, module_target, module_objects,
                           debug_modules, imported_function_signatures,
                           imported_function_names, imported_global_names,
                           imported_needs, declarations);
    if(!error.empty())
        return show_error(error);
    module_info transformed;
    error = analyze_module(source, transformed, true, {});
    if(!error.empty())
        return show_error(error);
    // The files included, to detect changes
    std::vector<std::string> included;
    for(const auto &line : source)
        if(line.file != input_filename &&
           std::find(included.begin(), included.end(), line.file) == included.end())
            included.push_back(line.file);
    source.insert(source.begin(), declarations.begin(), declarations.end());

    auto old_module_mode = module_object_mode;
    auto old_name = module_object_name;
    auto old_show_text = show_text;
    module_object_mode = true;
    module_source = &source;
    module_object_name = info.name;
    show_text = false;
    parsed_program.reset();
    parsed_program_input.clear();
    auto compile_status = compile_file(input_filename, asm_name, sl, std::string());
    module_object_mode = old_module_mode;
    module_source = nullptr;
    module_object_name = old_name;
    show_text = old_show_text;
    parsed_program.reset();
    parsed_program_input.clear();
    if(compile_status)
    {
        if(!keep_asm)
            os::remove_file(asm_name);
        return compile_status;
    }

    std::ifstream asm_file(asm_name, std::ios::binary);
    std::string assembly((std::istreambuf_iterator<char>(asm_file)),
                         std::istreambuf_iterator<char>());
    asm_file.close();
    assembly.erase(std::remove(assembly.begin(), assembly.end(), '\r'), assembly.end());
    int parts = divide_module(assembly, info.name);
    std::ofstream divided(asm_name);
    divided << assembly;
    divided.close();
    if(!divided)
        return show_error("can't write module assembly '" + asm_name + "'");

    // The object is a library with the parts of the module
    std::vector<std::string> archive{"ar65", "a", object_filename}, part_names;
    int asm_status = 0;
    for(int part = asm_listing ? 0 : 1; !asm_status && part <= parts; part++)
    {
        auto part_name = object_filename + ".part" + std::to_string(part);
        std::vector<std::string> args{"ca65", "-I", os::compiler_path("asminc"),
                                      "-D", "EXB_PART=" + std::to_string(part), "-o", part_name};
        if(!part)
            args.insert(args.end(), {"-l", os::add_extension(object_filename, ".lst")});
        else
            archive.push_back(part_name);
        args.insert(args.end(), asm_opts.begin(), asm_opts.end());
        args.push_back(asm_name);
        part_names.push_back(part_name);
        asm_status = os::prog_exec("ca65", args);
    }
    if(!asm_status)
    {
        // The library manager adds to the library that exists
        os::remove_file(object_filename);
        asm_status = os::prog_exec("ar65", archive);
    }
    if(!keep_asm)
        os::remove_file(asm_name);
    for(const auto &part_name : part_names)
        os::remove_file(part_name);
    if(asm_status)
        return show_error("unable to assemble module object '" + object_filename + "'");
    auto object_hash = file_hash(object_filename);
    auto source_hash = file_hash(input_filename);
    auto source_path = os::absolute_path(input_filename);
    std::ofstream out(interface_filename);
    if(!out)
        return show_error("can't open module interface '" + interface_filename + "'");
    out << "{\n  \"schema_version\": 1,\n  \"compiler_abi\": 2,\n"
           "  \"native_abi_version\": 1,\n"
           "  \"module\": " << json_quote(info.name) << ",\n"
           "  \"target\": " << json_quote(module_target) << ",\n"
           "  \"source\": " << json_quote(source_path) << ",\n"
           "  \"source_hash\": " << json_quote(source_hash) << ",\n"
           "  \"object_hash\": " << json_quote(object_hash) << ",\n"
           "  \"uses_fp\": " << (module_needs.fp ? 1 : 0) << ",\n"
           "  \"screen_gap\": " << module_needs.screen_gap << ",\n"
           "  \"pm_pages\": " << module_needs.pm_pages << ",\n  \"public\": [";
    size_t n = 0;
    for(auto &member : info.public_names)
        out << (n++ ? ", " : "") << json_quote(member);
    out << "],\n  \"signatures\": [";
    for(size_t i = 0; i < info.signatures.size(); i++)
        out << (i ? ", " : "") << json_quote(info.signatures[i]);
    out << "],\n  \"include_files\": [";
    for(size_t i = 0; i < included.size(); i++)
        out << (i ? ", " : "") << json_quote(os::absolute_path(included[i]));
    out << "],\n  \"include_hashes\": [";
    for(size_t i = 0; i < included.size(); i++)
        out << (i ? ", " : "") << json_quote(file_hash(included[i]));
    out << "],\n  \"dependencies\": [";
    for(size_t i = 0; i < info.dependencies.size(); i++)
        out << (i ? ", " : "") << json_quote(info.dependencies[i]);
    out << "]\n}\n";
    out.close();
    if(!out)
        return show_error("can't write module interface '" + interface_filename + "'");
    return 0;
}

int compiler::compile_file(std::string iname, std::string output_filename,
                           const syntax::sm_list &sl, std::string listing_filename)
{
    std::ofstream ofile, lstfile;
    const bool reuse_parse = has_parsed_program(iname);

    // Read the full source, expanding INCLUDE files
    std::vector<src_line> src;
    if(module_source)
        src = *module_source;
    else
    {
        std::vector<std::string> stack;
        auto err = read_source(iname, src, stack, include_dirs);
        if(err.size())
            return show_error(err);
        module_objects.clear();
        debug_modules.clear();
        imported_function_signatures.clear();
        imported_function_names.clear();
        imported_global_names.clear();
        std::vector<src_line> declarations;
        err = expand_modules(src, iname, include_dirs, module_target, module_objects,
                             debug_modules, imported_function_signatures,
                             imported_function_names, imported_global_names,
                             imported_needs, declarations);
        if(err.size())
            return show_error(err);
        src.insert(src.begin(), declarations.begin(), declarations.end());
    }

    ofile.open(output_filename);
    if(!ofile.is_open())
        return show_error("can't open output file '" + output_filename + "'");

    if(show_text && !reuse_parse)
    {
        lstfile.open(listing_filename);
        if(!lstfile.is_open())
            return show_error("can't open listing file '" + listing_filename + "'");
    }

    parse s(do_debug);
    if(reuse_parse)
    {
        s = *parsed_program;
        s.code = &s.blocks[std::string()];
    }
    debug_variables.clear();
    debug_frames.clear();
    debug_fixed_buffers.clear();
    debug_startup_arrays.clear();
    debug_native_declarations.clear();
    int ln = 1;
    if(!reuse_parse)
    {
        s.set_input_file(iname);
        debug_source_files.clear();
        debug_source_lines.clear();
        std::set<std::string> debug_files_seen;
        int generated_line = 1;
        for(const auto &line : src)
        {
            if(debug_files_seen.insert(line.file).second)
                debug_source_files.push_back(line.file);
            debug_source_lines.push_back(
                {generated_line, line.file, line.line, 1, int(line.text.size()) + 1});
            generated_line += line.nlines;
        }

        {
            auto err = prescan_imported_funcs(s, imported_function_signatures);
            if(err.size())
            {
                std::cerr << err << "\n";
                return 1;
            }
        }

        {
            auto err = prescan_funcs(s, src);
            if(err.size())
            {
                std::cerr << err << "\n";
                return 1;
            }
        }

        listing_writer list(lstfile, short_text);
        for(auto &sl_line : src)
        {
            try
            {
                if(do_debug)
                    std::cout << sl_line.file << ": parsing line " << sl_line.line << "\n";
                parse_line(sl_line.text, ln, s, show_text, short_text > 0, sl, list);
                ln += sl_line.nlines;
            }
            catch(parse_error &e)
            {
            // Get start/end of current line, removing last EOL
            size_t min = 0, max = s.str.length();
            if(max && s.str[max - 1] == '\n')
                max--;
            // Adjust error position to be inside the line
            if(e.pos > max)
                e.pos = max;
            // Only show up to 76 characters total
            if(max > 76)
            {
                if(e.pos > 50)
                    min = e.pos - 50;
                if(max - min > 76)
                    max = min + 76;
            }
            // Show error position, line and marker
            std::cerr << sl_line.file << ":" << sl_line.line << ":" << e.pos << ": "
                      << e.what() << "\n  ";
            for(auto i = min; i < e.pos; i++)
                std::cerr << printable(s.str[i]);
            std::cerr << " ";
            for(auto i = e.pos; i < max; i++)
                std::cerr << printable(s.str[i]);
            std::cerr << "\n  ";
            for(auto i = min; i < e.pos; i++)
                std::cerr << "-";
            std::cerr << "^\n";

                return 1;
            }
        }
        if(do_debug)
        {
            std::cout << "parse end:\n";
            std::cout << "MAX LEVEL: " << s.maxlvl << "\n";
        }

        list.finish();

        // Check unclosed loops, reporting the file and line where they start
        if(s.jumps.size())
        {
            auto j = s.jumps.back();
            for(auto i = s.jumps.rbegin(); i != s.jumps.rend(); ++i)
                if(i->type != LT_EXIT)
                {
                    j = *i;
                    break;
                }
            std::string where = iname + ":" + std::to_string(ln);
            int start = 1;
            for(auto &sl_line : src)
            {
                if(j.linenum >= start && j.linenum < start + sl_line.nlines)
                {
                    where = sl_line.file + ":" +
                            std::to_string(sl_line.line + j.linenum - start);
                    break;
                }
                start += sl_line.nlines;
            }
            if(j.type == LT_EXIT)
                std::cerr << where << ": EXIT without loop\n";
            else
                std::cerr << where << ": unclosed " << get_loop_name(j.type) << "\n";
            return 1;
        }

        if(module_object_mode)
            s.blocks[std::string()].clear();
        s.emit_tok("TOK_END");
        // Resolve FUNC frame markers.
        {
            auto err = exb_finalize(s, s.blocks[std::string()], module_object_mode, optimize);
            if(err.size())
            {
                std::cerr << iname << ": " << err << "\n";
                return 1;
            }
        }
        // Programs that use floating point must initialize it first
        {
            auto &code = s.full_code();
            bool fp = false;
            for(auto &c : code)
                if(c.is_tok())
                {
                    auto t = c.get_tok();
                    if(t.compare(0, 7, "TOK_FP_") == 0 || t == "TOK_FLOAT" ||
                       t == "TOK_INT_FP" || t == "TOK_MUL6")
                        fp = true;
                }
            module_needs.fp = fp || imported_needs.fp;
            if(module_needs.fp && !module_object_mode)
                code.insert(code.begin(), codew::ctok("TOK_FP_INIT", 0));
            if(fp)
            {
            // The integer to string conversion (INT_STR, UINT_STR) uses the
            // same OS routines as the floating point one: with floating
            // point, convert to floating point and use FP_STR, instead of
            // linking a second copy of them.
                for(size_t i = 0; i < code.size(); i++)
                    if(code[i].is_tok() &&
                       (code[i].get_tok() == "TOK_INT_STR" ||
                        code[i].get_tok() == "TOK_UINT_STR"))
                    {
                        int line = code[i].linenum();
                        code[i] = codew::ctok(code[i].get_tok() == "TOK_INT_STR"
                                                  ? "TOK_INT_FP"
                                                  : "TOK_UINT_FP",
                                              line);
                        code.insert(code.begin() + i + 1, codew::ctok("TOK_FP_STR", line));
                        i++;
                    }
            }
        }
        // The buffers of declared strings are initialized at the start and
        // by CLR.  A module can't know if other modules have them.
        {
            auto &code = s.full_code();
            bool buffers = !module_objects.empty();
            for(const auto &buffer : s.bounded_buffers)
            {
                bool local = false;
                for(const auto &function : s.funcs)
                    local = local || function.second.frame_offsets.count(buffer.first);
                buffers = buffers || !local;
            }
            if(buffers || module_object_mode)
                for(auto &c : code)
                    if(c.is_sword("CLEAR_DATA"))
                        c = codew::cword("CLEAR_BUFFERS", c.linenum());
            if(buffers && !module_object_mode)
                insert_startup_call(code, "INIT_BUFFERS");
        }
        parsed_program = std::make_shared<parse>(s);
        parsed_program->code = &parsed_program->blocks[std::string()];
        parsed_program_input = iname;
    }
    // Optimize
    if(optimize)
    {
        std::set<std::string> entry_labels;
        if(module_object_mode)
            for(const auto &function : s.funcs)
                if(function.second.defined)
                    entry_labels.insert(s.label_prefix + function.first);
        do_peephole(s.full_code(), extended, entry_labels,
                    [&](std::vector<codew> &code) { exb_lower_frames(s, code); });
    }
    else
        exb_lower_frames(s, s.full_code());
    // Memory for the graphics modes opened with a FUNC frame active
    startup_needs needs = imported_needs;
    exb_screen_memory(s, module_object_mode, needs.screen_gap, needs.pm_pages);
    const bool frame_gap = !module_object_mode && (needs.screen_gap || needs.pm_pages);
    module_needs.screen_gap = needs.screen_gap;
    module_needs.pm_pages = needs.pm_pages;
    if(frame_gap)
        insert_startup_call(s.full_code(), "update_frames");
    // Without frames, the memory limit is simpler
    bool no_frames = !module_object_mode && module_objects.empty();
    for(const auto &f : s.funcs)
        no_frames = no_frames && !f.second.frame_size;
    bool moves_limit = false;
    for(const auto &c : s.full_code())
        moves_limit = moves_limit || c.is_tok("TOK_GRAPHICS") ||
                      c.is_tok("TOK_PMGRAPHICS") || c.is_sword("DO_COMMON_LOAD");
    no_frames = no_frames && moves_limit;
    // Statistics
    if(show_stats)
        do_opstat(s.full_code());

    // Get global symbols
    std::set<std::string> globals, globals_zp;
    for(auto &c : s.full_code())
    {
        if(c.is_symbol())
        {
            // Lower-case symbols are internal
            auto s = c.get_str();
            if(!s.empty() && s[0] >= 'A' && s[0] <= '_')
            {
                if(c.is_sword())
                    globals.insert(c.get_str());
                else if(c.is_sbyte())
                    globals_zp.insert(c.get_str());
            }
        }
    }
    // Machine code for loops, after getting the symbols used by the code
    std::set<std::string> native_helpers;
    bool native_code = native && optimize && do_native(s.full_code(), native_helpers, native_all, native_lean);

    // The programs with their own machine code can use the free page zero, and
    // CLR does not clear it (both use USR).  COMMON variables stay in their place.
    zero_page_used = 0;
    std::set<std::string> zero_page;
    bool can_use_zero_page = native_code && zero_page_vars > 0 && !module_object_mode &&
                             module_objects.empty() && !s.has_common;
    const auto &full_code = s.full_code();
    for(size_t i = 0; i < full_code.size(); i++)
        if(full_code[i].is_tok("TOK_USR_CALL") && !calls_runtime(full_code, i))
            can_use_zero_page = false;
    if(can_use_zero_page)
    {
        std::set<std::string> variables;
        for(const auto &v : s.vars)
            if(!s.bounded_buffers.count(v.first) && get_vt_size(VarType(v.second & 0xFF)) == 2)
                variables.insert(var_symbol(v.first));
        zero_page = select_zero_page(s.full_code(), variables, zero_page_vars);
        zero_page_used = zero_page.size();
    }

    // Output all global symbols
    ofile << "; Imported symbols\n";
    for(auto &c : globals)
        ofile << "\t.global " << c << "\n";
    for(auto &c : globals_zp)
        ofile << "\t.globalzp " << c << "\n";

    // Export common symbols and include atari defs
    ofile << "\n"
             "; Exported symbols\n";
    if(!module_object_mode)
        ofile << "\t.export bytecode_start\n";
    if(frame_gap)
        ofile << "; Memory below the screen for the FUNC frames, see framegap.asm\n"
                 "\t.export update_frames, eb_screen_gap: absolute = "
              << needs.screen_gap << "\n\t.exportzp eb_pm_pages = " << needs.pm_pages
              << "\n\t.import update_frames_gap\nupdate_frames = update_frames_gap\n";
    else if(no_frames)
        ofile << "\t.import update_frames_none, protect_frames_none\n"
                 "\t.export update_frames, protect_frames\n"
                 "update_frames = update_frames_none\nprotect_frames = protect_frames_none\n";
    ofile << "\n\t.include \"target.inc\"\n\n";

    // Write tokens
    ofile << "; TOKENS:\n";
    for(auto &i : s.used_tokens())
    {
        ofile << "\t.importzp\t" << i << "\n";
    }
    // The stack for the high words of LONG uses the memory of the floating point
    // stack if possible
    if(!module_object_mode && !module_needs.fp)
        ofile << "\t.import long_low_2, long_low_3\n"
                 "\t.export long_stack_2, long_stack_3\n"
                 "long_stack_2 = long_low_2\nlong_stack_3 = long_low_3\n";
    if(native_code)
        ofile << "; Native code\n"
                 "\t.importzp\tsptr, saddr, cptr, next_instruction, tmp1, tmp2, tmp3, nat_stk, frame_ptr\n"
                 "\t.import\tstack_l, stack_h\n";
    for(auto &h : native_helpers)
        ofile << (h == "long_hi" ? "\t.importzp\t" : "\t.import\t") << h << "\n";
    for(const auto &name : imported_function_names)
        ofile << "\t.import\t" << s.label_prefix << name << "\n";
    ofile << ";-----------------------------\n"
             "; Macro to emit a relocatable variable address\n"
             ".macro makevar sym\n"
             "\t.word sym\n"
             ".endmacro\n"
             "; Variables\n";
    // Create a map to reorder variables by number:
    auto vlist = std::map<int, std::string>();
    std::set<std::string> frame_locals;
    for(const auto &function : s.funcs)
        frame_locals.insert(function.second.locals.begin(), function.second.locals.end());
    std::set<std::string> external_keys;
    for(const auto &name : imported_global_names)
    {
        auto typed = s.typed_vars.find(name);
        if(typed != s.typed_vars.end())
            external_keys.insert(typed->second);
        else if(s.vars.count(name))
            external_keys.insert(name);
    }
    for(const auto &key : external_keys)
    {
        ofile << "\t.import\t" << var_symbol(key) << "\n";
        if(s.bounded_buffers.count(key))
            ofile << "\t.import\t" << var_symbol(key) << "_buffer\n";
    }
    int vars_size = 0;
    for(auto &v : s.vars)
        if(!v.first.empty() && v.first[0] != '-' && !frame_locals.count(v.first) &&
           !external_keys.count(v.first))
        {
            vlist.emplace(v.second, v.first);
            vars_size += get_vt_size(VarType(v.second & 0xFF));
            std::string scope = "global";
            std::string name = v.first;
            if(name[0] == '0')
            {
                auto split = name.find('_');
                auto length = std::stoul(name.substr(1, split - 1));
                scope = name.substr(split + 1, length);
                name = name.substr(split + 1 + length + 1);
            }
            auto type = VarType(v.second & 0xFF);
            if(name != "0F")
                debug_variables.push_back(
                    {name, scope, get_vt_name(type), var_symbol(v.first), get_vt_size(type)});
        }
    struct routine_code_metrics
    {
        uint64_t bytecode = 0;
        uint64_t native = 0;
        uint64_t literals = 0;
        std::set<std::string> helpers;
    };
    std::map<std::string, routine_code_metrics> routine_metrics;
    std::set<std::string> root_helpers;
    auto attributed_code = s.full_code();
    for(auto item : attributed_code)
    {
        std::string owner;
        bool in_unemitted_routine = false;
        for(const auto &function : s.funcs)
            if(function.second.end_line >= function.second.line &&
               item.linenum() >= function.second.line &&
               item.linenum() <= function.second.end_line)
            {
                if(function.second.emitted)
                    owner = function.first;
                else
                    in_unemitted_routine = true;
                break;
            }
        if(in_unemitted_routine)
            continue;
        routine_code_metrics *metrics =
            owner.empty() ? nullptr : &routine_metrics[owner];
        if(item.is_asm())
        {
            auto text = item.get_asm();
            if(metrics)
                metrics->native += estimate_native_instruction_size(text);
            for(const auto &helper : native_helpers)
                if(text.find(helper) != std::string::npos)
                {
                    if(owner.empty())
                        root_helpers.insert(helper);
                    else
                        metrics->helpers.insert(helper);
                }
        }
        else
        {
            if(metrics)
                metrics->bytecode += item.encoded_size();
            if(item.is_string() && metrics)
            {
                auto value = item;
                metrics->literals += value.get_str().size() + 1;
            }
            if(item.is_tok())
            {
                auto helper = runtime_helper_for_token(item.get_tok());
                if(!helper.empty())
                {
                    if(owner.empty())
                        root_helpers.insert(helper);
                    else
                        metrics->helpers.insert(helper);
                }
            }
        }
    }
    std::map<std::string, std::set<std::string>> helper_users;
    for(const auto &helper : root_helpers)
        helper_users[helper].insert("<root>");
    for(const auto &routine : routine_metrics)
        for(const auto &helper : routine.second.helpers)
            helper_users[helper].insert(routine.first);
    for(const auto &function : s.funcs)
    {
        if(!function.second.defined)
            continue;
        debug_frame frame;
        frame.routine = function.first;
        frame.size = function.second.frame_size;
        frame.reachable = function.second.reachable;
        frame.always = function.second.always_called;
        frame.emitted = function.second.emitted;
        auto metrics = routine_metrics.find(function.first);
        if(metrics != routine_metrics.end())
        {
            frame.bytecode_bytes = metrics->second.bytecode;
            frame.native_bytes_estimate = metrics->second.native;
            frame.literal_bytes = metrics->second.literals;
            frame.runtime_helpers.assign(metrics->second.helpers.begin(),
                                         metrics->second.helpers.end());
            for(const auto &helper : metrics->second.helpers)
                if(helper_users[helper].size() == 1 && !root_helpers.count(helper))
                    frame.exclusive_runtime_helpers.push_back(helper);
        }
        for(const auto &edge : s.call_graph)
            if(edge.second.count(function.first))
                frame.callers.push_back(edge.first.empty() ? "<root>" : edge.first);
        for(const auto &key : function.second.locals)
        {
            auto found = s.vars.find(key);
            if(found == s.vars.end())
                continue;
            auto type = VarType(found->second & 0xFF);
            auto bounded = s.bounded_buffers.find(key);
            int size = bounded != s.bounded_buffers.end()
                           ? int(bounded->second.capacity) +
                                 (bounded->second.type == VT_STRING ? 4 : 6)
                           : type == VT_STRING && !function.second.reference_locals.count(key)
                                 ? 259
                                 : get_vt_size(type);
            auto split = key.find('_');
            auto length = split == key.npos ? 0 : std::stoul(key.substr(1, split - 1));
            auto name = split == key.npos ? key : key.substr(split + 1 + length + 1);
            auto declared_name = name;
            if(!declared_name.empty() &&
               (declared_name.back() == '$' || declared_name.back() == '%' ||
                declared_name.back() == '^' || declared_name.back() == '&' ||
                declared_name.back() == '#' || declared_name.back() == '!'))
                declared_name.pop_back();
            // Names of the internal slots start with a number
            const bool internal = std::isdigit((unsigned char)name[0]);
            bool hidden_temp = internal && name.back() == 'T';
            for(size_t i = 0; hidden_temp && i + 1 < name.size(); i++)
                hidden_temp = std::isdigit((unsigned char)name[i]);
            if(hidden_temp)
                frame.temporary_pool += size;
            std::string storage = hidden_temp ? "temporary" : "local";
            bool return_destination = internal && name.back() == 'R' &&
                                      name.find('C') == name.npos;
            bool return_temporary = internal && name.find('C') != name.npos &&
                                    name.find('R', name.find('C')) != name.npos;
            if(return_destination)
                storage = "return-destination";
            else if(return_temporary)
            {
                storage = "return-temporary";
                frame.temporary_pool += size;
            }
            for(const auto &param : function.second.params)
                if(param.name == declared_name)
                    storage = param.mode == parse::PM_BYREF ? "byref-parameter"
                              : param.mode == parse::PM_CONST ? "const-parameter"
                                                              : "parameter";
            for(const auto &result : function.second.results)
                if(result.name == declared_name)
                    storage = "result";
            if(name == "0F")
                storage = "frame-marker";
            if(bounded != s.bounded_buffers.end())
                storage = "fixed-buffer";
            auto source = s.string_temp_lines.find(key);
            int source_line = hidden_temp && source != s.string_temp_lines.end()
                                  ? source->second
                                  : 0;
            auto offset = function.second.frame_offsets.find(key);
            compiler::debug_frame::member member{
                name, get_vt_name(type), storage,
                offset == function.second.frame_offsets.end() ? 0 : int(offset->second),
                size, bounded == s.bounded_buffers.end()
                          ? -1
                          : int(bounded->second.capacity)};
            member.source_line = source_line;
            frame.members.push_back(member);
        }
        debug_frames.push_back(frame);
    }
    for(const auto &native : s.native_funcs)
    {
        debug_native_declaration decl;
        decl.name = native.second.name;
        decl.symbol = native.second.symbol;
        decl.convention = native.second.abi == parse::NA_LEGACY ? "LEGACY" : "FASTCALL";
        decl.result_type = native.second.returns_value ? get_vt_name(native.second.result_type)
                                                        : "void";
        for(const auto &param : native.second.params)
            decl.parameter_types.push_back(get_vt_name(param.type));
        debug_native_declarations.push_back(decl);
    }
    for(const auto &array : s.startup_arrays)
        debug_startup_arrays.push_back({array.name, array.type, array.line,
                                        array.elements, array.bytes, array.known,
                                        array.always});
    for(const auto &buffer : s.bounded_buffers)
    {
        if(frame_locals.count(buffer.first) || external_keys.count(buffer.first))
            continue;
        std::string scope = "global";
        std::string name = buffer.first.substr(0, buffer.first.size() - 1);
        if(!buffer.first.empty() && buffer.first[0] == '0')
        {
            auto split = buffer.first.find('_');
            auto length = std::stoul(buffer.first.substr(1, split - 1));
            scope = buffer.first.substr(split + 1, length);
            name = buffer.first.substr(split + 1 + length + 1);
            if(!name.empty() && name.back() == '$')
                name.pop_back();
        }
        auto type = buffer.second.type == VT_STRING ? "string"
                    : buffer.second.type == VT_TEXT ? "text"
                                                    : "blob";
        auto overhead = buffer.second.type == VT_STRING ? 2 : 4;
        debug_fixed_buffers.push_back({name, scope, type, var_symbol(buffer.first) + "_buffer",
                                       int(buffer.second.capacity),
                                       int(buffer.second.capacity) + overhead});
    }
    // Variable operands contain relocatable 16-bit addresses.  This keeps
    // the documented eb_var_*, eb_str_* and eb_flt_* symbols while removing
    // the old one-page/255-slot variable table limit.  Actual exhaustion is
    // diagnosed by the linker against the selected target's memory regions.
    std::string module_symbol;
    for(char c : module_object_name)
        module_symbol += std::isalnum((unsigned char)c) ? std::toupper((unsigned char)c) : '_';
    auto vars_start = module_object_mode ? "eb_module_" + module_symbol + "_vars" : "EXB_VARS";
    auto vars_end = module_object_mode ? "eb_module_" + module_symbol + "_vars_end" : "EXB_VARS_END";
    auto free_symbol = module_object_mode ? "eb_module_" + module_symbol + "_end" : "EXB_FREE";
    if(!module_object_mode)
        ofile << "\t.export EXB_VARS, EXB_VARS_END, EXB_FREE\n";
    ofile << "\t.segment \"HEAPA\"\n"
          << vars_start << ":\n";
    bool has_buffers = !s.bounded_buffers.empty();
    // The DIMs of a module are not executed: its arrays have a fixed address.
    // The elements are cleared with the variables, the addresses are not.
    std::map<std::string, unsigned> fixed_arrays;
    if(module_object_mode)
        for(const auto &array : s.startup_arrays)
        {
            if(!array.known)
                return show_error("the array '" + array.name + "' of the module needs a "
                                  "constant size");
            fixed_arrays[array.name] = array.bytes;
        }
    // And now, output all variables:
    for(auto &v : vlist)
    {
        auto vtype = VarType(v.first & 0xFF);
        if(s.bounded_buffers.count(v.second))
            continue;
        auto fixed = fixed_arrays.find(v.second);
        if(fixed != fixed_arrays.end())
        {
            auto variable = var_symbol(v.second);
            ofile << variable << "_array:\t.res " << fixed->second << "\n"
                  << "\t.segment \"DATA\"\n\t.export " << variable << "\n"
                  << variable << ":\t.word " << variable << "_array\t; "
                  << get_vt_name(vtype) << " variable\n\t.segment \"HEAPA\"\n";
            continue;
        }
        if(zero_page.count(var_symbol(v.second)))
        {
            ofile << "\t.segment \"ZEROPAGE\": zeropage\n\t.exportzp " << var_symbol(v.second)
                  << "\n" << var_symbol(v.second) << ":\t.res 2\t; " << get_vt_name(vtype)
                  << " variable\n\t.segment \"HEAPA\"\n";
            continue;
        }
        ofile << "\t.export " << var_symbol(v.second) << "\n"
              << var_symbol(v.second) << ":\t.res " << get_vt_size(vtype) << "\t; "
              << get_vt_name(vtype) << " variable\n";
    }
    if(has_buffers)
    {
        // The buffers are cleared with the variables, but the variables with
        // their addresses are not, and the capacities are set again.
        ofile << "; Declared STRING, TEXT and BLOB variables: capacity, length, data\n";
        for(const auto &buffer : s.bounded_buffers)
        {
            if(frame_locals.count(buffer.first) || external_keys.count(buffer.first))
                continue;
            auto variable = var_symbol(buffer.first), symbol = variable + "_buffer";
            int prefix = buffer.second.type == VT_STRING ? 1 : 2;
            ofile << "\t.export " << symbol << "\n"
                  << symbol << ":\t.res " << buffer.second.capacity + 2 * prefix << "\n"
                  << "\t.segment \"BUFINIT\"\n\t.word " << symbol << ", "
                  << buffer.second.capacity << "\n"
                  << "\t.segment \"DATA\"\n\t.export " << variable << "\n"
                  << variable << ":\t.word " << symbol << "+" << prefix << "\n"
                  << "\t.segment \"HEAPA\"\n";
        }
    }
    ofile << vars_end << ":\n";
    ofile << "; Start of the free memory, for arrays and strings\n"
             "\t.segment \"ENDMARK\"\n"
          << free_symbol << ":\n"
             ";-----------------------------\n"
             "; Bytecode\n"
             "\t.segment \""
          << segname
          << "\"\n"
          << (module_object_mode ? "eb_module_" + module_symbol + "_bytecode"
                                 : "bytecode_start") << ":\n";
    ln = -1;
    ;
    // Map with all line labels already emitted, this is needed
    // to avoid duplicate labels on reordered lines.
    std::map<int, int> line_labels;
    for(auto c : s.full_code())
    {
        if(c.linenum() != ln)
        {
            ln = c.linenum();
            std::string lbl = "@exBASIC_LINE_" + std::to_string(ln);
            // If we already emitted this label, adds a numbered sufix
            if(line_labels.find(ln) != line_labels.end())
            {
                line_labels[ln]++;
                lbl = lbl + "_" + std::to_string(line_labels[ln]);
            }
            else
                line_labels[ln] = 0;
            // Adds a label to facilitate debugging of resulting program
            ofile << lbl << ":\t; LINE " << ln << "\n";
        }
        // Handle labels
        if(c.is_label())
        {
            // Check if the name starts with the label prefix
            auto full_name = c.get_str();
            auto ln = std::string(s.label_prefix).length();
            if(full_name.substr(0, ln) == s.label_prefix)
            {
                // Yes, this is a valid label
                auto name = full_name.substr(ln);
                auto it = s.labels.find(name);
                if(it == s.labels.end())
                    std::cerr << "internal error: unknown label type '" << name << "'\n";
                else
                {
                    auto lbl = it->second;
                    auto seg = lbl.get_segment();
                    if(seg.size())
                        ofile << "\t.segment \"" << seg << "\"\n";
                    else if(lbl.is_code())
                        ofile << "\t.segment \"" << segname << "\"\n";
                    else
                        ofile << "\t.segment \"DATA\"\n";
                }
                ofile << "\t.export\t" << full_name << "\n";
            }
        }
        ofile << c.to_asm() << "\n";
    }
    // COMMON variables table, used by COMMON and RUN
    auto common = exb_common_table(s);
    if(common.size())
        ofile << "\t.segment \"" << segname << "\"\n" << common;

    ofile.close();
    if(!ofile)
        return show_error("can't write output file '" + output_filename + "'");
    if(lstfile.is_open())
    {
        lstfile.close();
        if(!lstfile)
            return show_error("can't write listing file '" + listing_filename + "'");
    }
    return 0;
}
