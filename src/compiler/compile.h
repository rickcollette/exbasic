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

// compile.h: Main compiler class

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class parse;
struct src_line;

namespace syntax
{
class sm_list;
}

class compiler
{
  public:
    struct debug_variable
    {
        std::string name;
        std::string scope;
        std::string type;
        std::string symbol;
        int size;
    };
    struct debug_source_line
    {
        int generated_line;
        std::string file;
        int source_line;
        int column_start = 1;
        int column_end = 1;
    };
    struct debug_frame
    {
        struct member
        {
            std::string name;
            std::string type;
            std::string storage;
            int offset = 0;
            int size = 0;
            int capacity = -1;
            int source_line = 0;
        };
        std::string routine;
        int size = 0;
        int temporary_pool = 0;
        uint64_t bytecode_bytes = 0;
        uint64_t native_bytes_estimate = 0;
        uint64_t literal_bytes = 0;
        bool reachable = true;
        bool always = false; // Called by the main code in every run
        bool emitted = true;
        std::vector<std::string> callers;
        std::vector<std::string> runtime_helpers;
        std::vector<std::string> exclusive_runtime_helpers;
        std::vector<member> members;
    };
    struct debug_fixed_buffer
    {
        std::string name;
        std::string scope;
        std::string type;
        std::string symbol;
        int capacity = 0;
        int size = 0;
    };
    struct debug_startup_array
    {
        std::string name;
        std::string type;
        unsigned line = 0;
        unsigned elements = 0;
        unsigned bytes = 0;
        bool known = false;
        bool always = false; // The DIM is executed in every run
    };
    struct debug_native_declaration
    {
        std::string name;
        std::string symbol;
        std::string convention;
        std::string result_type;
        std::vector<std::string> parameter_types;
    };
    struct debug_module
    {
        std::string name;
        std::string target;
        std::string object;
        std::vector<std::string> public_members;
    };
    // Requirements of the FUNCs in modules, set by the program at start
    struct startup_needs
    {
        bool fp = false;
        // Memory for the screen and P/M graphics opened with an active FUNC
        // frame: bytes from MEMTOP to RAMTOP, and pages
        unsigned screen_gap = 0;
        unsigned pm_pages = 0;
        void add(const startup_needs &n)
        {
            fp = fp || n.fp;
            screen_gap = std::max(screen_gap, n.screen_gap);
            pm_pages = std::max(pm_pages, n.pm_pages);
        }
    };
    startup_needs module_needs;   // of the module being compiled
    startup_needs imported_needs; // of all the imported modules
    std::string segname;
    bool do_debug;
    bool optimize;
    bool extended;
    bool native;
    // Machine code selection: only the code that runs often, or all the
    // code that has a machine code translation.
    bool native_all;
    // Leaves in bytecode the loops where machine code saves little time
    bool native_lean;
    // Number of variables that can be placed in the free page zero, and the
    // number placed in the last program compiled
    int zero_page_vars = 0, zero_page_used = 0;
    bool show_stats;
    bool show_text;
    unsigned short_text;
    std::string module_target;
    std::vector<std::string> include_dirs;
    std::vector<std::string> module_objects;
    std::vector<std::string> imported_function_signatures;
    std::vector<std::string> imported_global_names;
    std::vector<std::string> imported_function_names;
    bool module_object_mode = false;
    // Lines of the module being compiled, with the imports already expanded
    const std::vector<src_line> *module_source = nullptr;
    std::string module_object_name;
    std::vector<std::string> debug_source_files;
    std::vector<debug_source_line> debug_source_lines;
    std::vector<debug_variable> debug_variables;
    std::vector<debug_frame> debug_frames;
    std::vector<debug_fixed_buffer> debug_fixed_buffers;
    std::vector<debug_startup_array> debug_startup_arrays;
    std::vector<debug_native_declaration> debug_native_declarations;
    std::vector<debug_module> debug_modules;

    compiler();
    bool has_parsed_program(const std::string &input_filename) const;
    int compile_file(std::string input_filename, std::string output_filename,
                     const syntax::sm_list &sl, std::string listing_filename);
    int compile_module(std::string input_filename, std::string object_filename,
                       std::string interface_filename, const syntax::sm_list &sl,
                       bool keep_asm, const std::vector<std::string> &asm_opts,
                       bool asm_listing);

  private:
    std::shared_ptr<parse> parsed_program;
    std::string parsed_program_input;
};
