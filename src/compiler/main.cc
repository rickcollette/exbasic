/*
 * exBASIC - BASIC compiler for the Atari 8-bit computers
 * Copyright (C) 2017-2026 Daniel Serpell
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

// main.cc: Main compiler file

#include "compile.h"
#include "os.h"
#include "target.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <vector>

static int show_version()
{
    std::cerr << "exBASIC " VERSION "\n";
    return 0;
}

static int show_help()
{
    show_version();
    std::cerr << "Usage: exbasic [options] <input.bas> [<file.asm>...]\n"
                 "\n"
                 "Options:\n"
                 " -d\t\tenable parser debug options (only useful to debug parser)\n"
                 " -n\t\tdon't run the optimizer\n"
                 " -I:<path>\tadd path to search INCLUDE files\n"
                 " -no-ext\tdon't use the extended (faster) instructions\n"
                 " -no-native\tdon't compile to machine code, gives smaller but slower\n"
                 "\t\tprograms\n"
                 " -native:hot\tcompile to machine code only the code that runs often\n"
                 " -native:all\tcompile all the code possible to machine code, gives the\n"
                 "\t\tfastest programs\n"
                 " -prof\t\tshow token usage statistics\n"
                 " -s:<name>\tplace code into given segment\n"
                 " -t:<target>\tselect compiler target ('atari', 'atari-cart' or 'atari-cart16')\n"
                 " -l\t\twrite a long BASIC listing of the parsed source\n"
                 " -l:<extension>\tspecify the extension of the BASIC listing\n"
                 " -ls:<num>\twrite a shortened/abbreviated BASIC listing with num columns\n"
                 " -c\t\tonly compile to assembler, don't produce binary\n"
                 " -module\tcompile a MODULE to a target object and .exi interface\n"
                 " -module-path:<path>\tadd a module interface search path\n"
                 " -keep\t\tkeep intermediate files on compilation\n"
                 " -g\t\tsave listings, labels and versioned debug JSON\n"
                 " -memory-report[:file]\twrite a linked-memory summary\n"
                 " -optimize:<size|speed|headroom>\tselect optimizer ranking policy\n"
                 " -C:<name>\tselect linker config file name\n"
                 " -S:<addr>\tselect binary starting address\n"
                 " -memtop:<addr>\tset the inclusive target memory ceiling\n"
                 " -reserve-top:<bytes>\treserve bytes below MEMTOP\n"
                 " -run-workspace:<addr>[,<bytes>]\tset RUN loader workspace\n"
                 " -X:<opt>\tpass option to the assembler\n"
                 " -DL:<sym=val>\tdefine linker symbol with given value\n"
                 " -o <name>\tselect output file name\n"
                 " -v\t\tshow version and exit\n"
                 " -h\t\tshow this help\n"
                 "\n"
                 "You can pass one basic file and several assembly and object files to be "
                 "linked together;\nadd other basic files with INCLUDE.\n";
    return 0;
}

static int show_error(std::string msg)
{
    std::cerr << "exbasic: " << msg << "\n";
    return 1;
}

static std::string to_lower(std::string in)
{
    auto ret = in;
    for(auto &c: ret)
        c = std::tolower(c);
    return ret;
}

struct linked_segment
{
    uint32_t start = 0;
    uint32_t size = 0;
};

static std::map<std::string, linked_segment> read_segment_map(const std::string &name)
{
    std::map<std::string, linked_segment> result;
    std::ifstream input(name);
    std::string line;
    bool in_segments = false;
    while(std::getline(input, line))
    {
        if(line == "Segment list:")
        {
            in_segments = true;
            continue;
        }
        if(!in_segments)
            continue;
        if(line.find("Exports list") == 0)
            break;
        std::istringstream fields(line);
        std::string segment, start, end, size, align;
        if(!(fields >> segment >> start >> end >> size >> align))
            continue;
        if(segment == "Name" || segment[0] == '-')
            continue;
        try
        {
            linked_segment value;
            value.start = uint32_t(std::stoul(start, nullptr, 16));
            value.size = uint32_t(std::stoul(size, nullptr, 16));
            result[segment] = value;
        }
        catch(...)
        {
            // The export list follows the segment list.  Ignore its rows.
        }
    }
    return result;
}

static std::map<std::string, uint32_t> read_label_file(const std::string &name)
{
    std::map<std::string, uint32_t> result;
    std::ifstream input(name);
    std::string kind, value, symbol;
    while(input >> kind >> value >> symbol)
    {
        if(kind != "al")
            continue;
        if(!symbol.empty() && symbol[0] == '.')
            symbol.erase(0, 1);
        try
        {
            result[symbol] = uint32_t(std::stoul(value, nullptr, 16));
        }
        catch(...)
        {
        }
    }
    return result;
}

static std::vector<long> linked_region_usage(const target &tgt,
                                             const std::string &map_name,
                                             const std::string &label_name)
{
    auto segments = read_segment_map(map_name);
    auto labels = read_label_file(label_name);
    std::vector<long> result;
    for(const auto &region : tgt.optimization_regions())
    {
        uint32_t first = std::numeric_limits<uint32_t>::max();
        uint32_t last = 0;
        for(auto item : region.segments)
        {
            linked_segment segment;
            auto load = item.size() > 5 && item.substr(item.size() - 5) == "@load";
            if(load)
            {
                item.resize(item.size() - 5);
                auto start = labels.find("__" + item + "_LOAD__");
                auto size = labels.find("__" + item + "_SIZE__");
                if(start == labels.end() || size == labels.end() || !size->second)
                    continue;
                segment = {start->second, size->second};
            }
            else
            {
                auto found = segments.find(item);
                if(found == segments.end() || !found->second.size)
                    continue;
                segment = found->second;
            }
            first = std::min(first, segment.start);
            last = std::max(last, segment.start + segment.size);
        }
        result.push_back(first == std::numeric_limits<uint32_t>::max() ? 0
                                                                       : long(last - first));
    }
    return result;
}

static bool score_less(const std::vector<long> &left, const std::vector<long> &right)
{
    return std::lexicographical_compare(left.begin(), left.end(), right.begin(), right.end());
}

static std::string json_escape(const std::string &value)
{
    std::string result;
    for(unsigned char c : value)
    {
        switch(c)
        {
        case '"': result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\b': result += "\\b"; break;
        case '\f': result += "\\f"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if(c < 0x20)
            {
                const char hex[] = "0123456789abcdef";
                result += "\\u00";
                result += hex[c >> 4];
                result += hex[c & 15];
            }
            else
                result += char(c);
        }
    }
    return result;
}

struct startup_memory_info
{
    uint64_t fixed_buffer_bytes = 0;
    uint64_t known_array_bytes = 0;
    uint64_t largest_reachable_frame = 0;
    // Arrays and FUNC frame used in every run of the program
    uint64_t minimum_startup_heap = 0;
    // All the known arrays and the largest frame, also the ones that depend on
    // the data
    uint64_t possible_heap = 0;
    // Address after the program, its variables and its fixed buffers
    uint64_t program_end = 0;
    int64_t post_startup_free = 0;
    size_t unresolved_arrays = 0;
};

static startup_memory_info estimate_startup_memory(const compiler &comp,
                                                   const std::string &label_name,
                                                   uint32_t memtop,
                                                   uint32_t reserve_top)
{
    startup_memory_info info;
    uint64_t always_arrays = 0, always_frame = 0;
    for(const auto &buffer : comp.debug_fixed_buffers)
        info.fixed_buffer_bytes += buffer.size;
    for(const auto &array : comp.debug_startup_arrays)
    {
        if(!array.known)
            ++info.unresolved_arrays;
        else
        {
            info.known_array_bytes += array.bytes;
            if(array.always)
                always_arrays += array.bytes;
        }
    }
    for(const auto &frame : comp.debug_frames)
        if(frame.reachable)
        {
            info.largest_reachable_frame =
                std::max<uint64_t>(info.largest_reachable_frame, frame.size);
            if(frame.always)
                always_frame = std::max<uint64_t>(always_frame, frame.size);
        }
    info.minimum_startup_heap = std::max(always_arrays, always_frame);
    info.possible_heap = info.known_array_bytes + info.largest_reachable_frame;
    auto labels = read_label_file(label_name);
    auto end = labels.find("EXB_FREE");
    info.program_end = end != labels.end() ? end->second : 0;
    auto effective_top = uint64_t(memtop) + 1 - reserve_top;
    info.post_startup_free = int64_t(effective_top) - int64_t(info.program_end) -
                             int64_t(info.minimum_startup_heap);
    return info;
}

// Estimated maximum number of nested calls to a FUNC with frames of the given
// size: limited by the free memory and by the 6502 stack, where each call uses
// 2 bytes from $FF to CALL_STACK_MIN (jump.asm), less if called from
// expressions, machine code or other FUNCs.
static const uint64_t cpu_stack_calls = 96;
static uint64_t recursion_ram_bound(const startup_memory_info &startup, int frame_size)
{
    return startup.post_startup_free > 0 ? uint64_t(startup.post_startup_free) / frame_size
                                         : 0;
}

static void write_debug_json(const std::string &name, const compiler &comp,
                             const target &tgt, const std::string &target_name,
                             const std::string &map_name, const std::string &label_name,
                             const std::string &optimizer, const std::vector<long> &score,
                             uint32_t memtop, uint32_t reserve_top,
                             uint32_t run_workspace, uint32_t run_workspace_size)
{
    std::ofstream out(name);
    if(!out)
        throw std::runtime_error("can't create debug data file '" + name + "'");
    auto segments = read_segment_map(map_name);
    auto labels = read_label_file(label_name);
    auto startup = estimate_startup_memory(comp, label_name, memtop, reserve_top);
    out << "{\n  \"schema_version\": 1,\n"
        << "  \"compiler_abi\": 1,\n"
        << "  \"native_abi_version\": 1,\n"
        << "  \"target\": \"" << json_escape(target_name) << "\",\n"
        << "  \"optimizer\": {\"candidate\": \"" << json_escape(optimizer)
        << "\", \"regions\": [";
    for(size_t i = 0; i < score.size(); i++)
    {
        if(i)
            out << ", ";
        auto region = i < tgt.optimization_regions().size()
                          ? tgt.optimization_regions()[i].name
                          : std::string("file");
        out << "{\"name\": \"" << json_escape(region) << "\", \"used\": "
            << score[i] << "}";
    }
    out << "]},\n  \"memory\": {\"memtop_inclusive\": " << memtop
        << ", \"reserve_top\": " << reserve_top
        << ", \"effective_exclusive\": " << (memtop + 1 - reserve_top)
        << ", \"fixed_startup_buffer_bytes\": " << startup.fixed_buffer_bytes
        << ", \"known_startup_array_bytes\": " << startup.known_array_bytes
        << ", \"largest_reachable_frame_bytes\": " << startup.largest_reachable_frame
        << ", \"minimum_provable_startup_heap_bytes\": "
        << startup.minimum_startup_heap
        << ", \"possible_heap_bytes\": " << startup.possible_heap
        << ", \"program_end\": " << startup.program_end
        << ", \"post_startup_free_bytes\": " << startup.post_startup_free
        << ", \"unquantified_startup_array_count\": " << startup.unresolved_arrays
        << ", \"run_workspace\": {\"start\": " << run_workspace
        << ", \"size\": " << run_workspace_size << "}},\n";

    out << "  \"source_files\": [";
    for(size_t i = 0; i < comp.debug_source_files.size(); i++)
    {
        if(i)
            out << ", ";
        out << "\"" << json_escape(comp.debug_source_files[i]) << "\"";
    }
    out << "],\n  \"source_lines\": [";
    for(size_t i = 0; i < comp.debug_source_lines.size(); i++)
    {
        if(i)
            out << ", ";
        const auto &line = comp.debug_source_lines[i];
        out << "{\"generated\": " << line.generated_line << ", \"file\": \""
            << json_escape(line.file) << "\", \"line\": " << line.source_line
            << ", \"column_start\": " << line.column_start
            << ", \"column_end\": " << line.column_end << "}";
    }
    out << "],\n  \"linker_segments\": [";
    bool comma = false;
    for(const auto &segment : segments)
    {
        if(comma)
            out << ", ";
        comma = true;
        out << "{\"name\": \"" << json_escape(segment.first) << "\", \"start\": "
            << segment.second.start << ", \"size\": " << segment.second.size << "}";
    }
    out << "],\n  \"symbols\": [";
    comma = false;
    for(const auto &variable : comp.debug_variables)
    {
        if(comma)
            out << ", ";
        comma = true;
        auto address = labels.find(variable.symbol);
        out << "{\"name\": \"" << json_escape(variable.name) << "\", \"scope\": \""
            << json_escape(variable.scope) << "\", \"type\": \""
            << json_escape(variable.type) << "\", \"symbol\": \""
            << json_escape(variable.symbol) << "\", \"size\": " << variable.size;
        if(address != labels.end())
            out << ", \"address\": " << address->second;
        out << "}";
    }
    out << "],\n  \"address_spans\": [";
    std::vector<std::pair<uint32_t, std::string>> line_labels;
    for(const auto &label : labels)
        if(label.first.find("@exBASIC_LINE_") == 0)
            line_labels.emplace_back(label.second, label.first);
    std::sort(line_labels.begin(), line_labels.end());
    for(size_t i = 0; i < line_labels.size(); i++)
    {
        if(i)
            out << ", ";
        auto text = line_labels[i].second.substr(std::string("@exBASIC_LINE_").size());
        auto underscore = text.find('_');
        if(underscore != text.npos)
            text.resize(underscore);
        int line = 0;
        try { line = std::stoi(text); } catch(...) { }
        size_t next = i + 1;
        while(next < line_labels.size() && line_labels[next].first <= line_labels[i].first)
            next++;
        uint32_t end = next < line_labels.size() ? line_labels[next].first
                                                 : line_labels[i].first + 1;
        out << "{\"start\": " << line_labels[i].first << ", \"end_exclusive\": " << end
            << ", \"generated_line\": " << line;
        for(const auto &source : comp.debug_source_lines)
            if(source.generated_line == line)
            {
                out << ", \"file\": \"" << json_escape(source.file)
                    << "\", \"line\": " << source.source_line
                    << ", \"column_start\": " << source.column_start
                    << ", \"column_end\": " << source.column_end;
                break;
            }
        out << "}";
    }
    out << "],\n  \"frames\": [";
    for(size_t i = 0; i < comp.debug_frames.size(); i++)
    {
        if(i) out << ", ";
        const auto &frame = comp.debug_frames[i];
        auto ram_bound = frame.size ? recursion_ram_bound(startup, frame.size) : 0;
        out << "{\"routine\": \"" << json_escape(frame.routine) << "\", \"size\": "
            << frame.size << ", \"recursion_capacity_estimate\": "
            << (frame.size ? std::min(ram_bound, cpu_stack_calls) : cpu_stack_calls);
        if(frame.size)
            out << ", \"recursion_ram_bound\": " << ram_bound;
        out << ", \"recursion_cpu_stack_bound\": " << cpu_stack_calls
            << ", \"bytecode_bytes\": " << frame.bytecode_bytes
            << ", \"native_bytes_estimate\": " << frame.native_bytes_estimate
            << ", \"literal_bytes\": " << frame.literal_bytes
            << ", \"reachable\": " << (frame.reachable ? "true" : "false")
            << ", \"emitted\": " << (frame.emitted ? "true" : "false")
            << ", \"callers\": [";
        for(size_t c = 0; c < frame.callers.size(); c++)
            out << (c ? ", " : "") << "\"" << json_escape(frame.callers[c]) << "\"";
        out << "], \"runtime_helpers\": [";
        for(size_t h = 0; h < frame.runtime_helpers.size(); h++)
            out << (h ? ", " : "") << "\"" << json_escape(frame.runtime_helpers[h]) << "\"";
        out << "], \"exclusive_runtime_helpers\": [";
        for(size_t h = 0; h < frame.exclusive_runtime_helpers.size(); h++)
            out << (h ? ", " : "") << "\""
                << json_escape(frame.exclusive_runtime_helpers[h]) << "\"";
        out << "]"
            << ", \"members\": [";
        for(size_t m = 0; m < frame.members.size(); m++)
        {
            if(m) out << ", ";
            const auto &member = frame.members[m];
            out << "{\"name\": \"" << json_escape(member.name) << "\", \"type\": \""
                << json_escape(member.type) << "\", \"storage\": \""
                << json_escape(member.storage) << "\", \"offset\": " << member.offset
                << ", \"size\": " << member.size;
            if(member.capacity >= 0)
                out << ", \"capacity\": " << member.capacity;
            if(member.source_line > 0)
                out << ", \"source_line\": " << member.source_line;
            out << "}";
        }
        out << "]}";
    }
    out << "],\n  \"temporary_pools\": [";
    bool pool_comma = false;
    for(const auto &frame : comp.debug_frames)
        if(frame.temporary_pool)
        {
            if(pool_comma) out << ", ";
            pool_comma = true;
            out << "{\"routine\": \"" << json_escape(frame.routine)
                << "\", \"size\": " << frame.temporary_pool << "}";
        }
    out << "],\n  \"fixed_buffers\": [";
    for(size_t i = 0; i < comp.debug_fixed_buffers.size(); i++)
    {
        if(i) out << ", ";
        const auto &buffer = comp.debug_fixed_buffers[i];
        out << "{\"name\": \"" << json_escape(buffer.name) << "\", \"scope\": \""
            << json_escape(buffer.scope) << "\", \"type\": \"" << buffer.type
            << "\", \"symbol\": \"" << json_escape(buffer.symbol)
            << "\", \"capacity\": " << buffer.capacity << ", \"size\": "
            << buffer.size << "}";
    }
    out << "],\n  \"native_declarations\": [";
    for(size_t i = 0; i < comp.debug_native_declarations.size(); i++)
    {
        if(i) out << ", ";
        const auto &decl = comp.debug_native_declarations[i];
        out << "{\"name\": \"" << json_escape(decl.name) << "\", \"symbol\": \""
            << json_escape(decl.symbol) << "\", \"convention\": \""
            << decl.convention << "\", \"result\": \""
            << json_escape(decl.result_type) << "\", \"parameters\": [";
        for(size_t p = 0; p < decl.parameter_types.size(); p++)
        {
            if(p) out << ", ";
            out << "\"" << json_escape(decl.parameter_types[p]) << "\"";
        }
        out << "]}";
    }
    out << "],\n  \"modules\": [";
    for(size_t i = 0; i < comp.debug_modules.size(); i++)
    {
        if(i) out << ", ";
        const auto &module = comp.debug_modules[i];
        out << "{\"name\": \"" << json_escape(module.name) << "\", \"target\": \""
            << json_escape(module.target) << "\", \"object\": \""
            << json_escape(module.object) << "\", \"public\": [";
        for(size_t p = 0; p < module.public_members.size(); p++)
            out << (p ? ", " : "") << "\"" << json_escape(module.public_members[p]) << "\"";
        out << "]}";
    }
    out << "],\n  \"known_heap_allocations\": [";
    bool heap_comma = false;
    for(const auto &buffer : comp.debug_fixed_buffers)
    {
        if(heap_comma) out << ", ";
        heap_comma = true;
        out << "{\"kind\": \"fixed_buffer\", \"name\": \""
            << json_escape(buffer.name) << "\", \"scope\": \""
            << json_escape(buffer.scope) << "\", \"capacity\": " << buffer.capacity
            << ", \"bytes\": " << buffer.size << ", \"startup\": true}";
    }
    for(const auto &array : comp.debug_startup_arrays)
        if(array.known)
        {
            if(heap_comma) out << ", ";
            heap_comma = true;
            out << "{\"kind\": \"dynamic_array\", \"name\": \""
                << json_escape(array.name) << "\", \"type\": \""
                << json_escape(array.type) << "\", \"elements\": " << array.elements
                << ", \"bytes\": " << array.bytes << ", \"startup\": true}";
        }
    out << "],\n  \"unquantified_startup_arrays\": [";
    bool unresolved_comma = false;
    for(const auto &array : comp.debug_startup_arrays)
        if(!array.known)
        {
            if(unresolved_comma) out << ", ";
            unresolved_comma = true;
            out << "{\"name\": \"" << json_escape(array.name) << "\", \"type\": \""
                << json_escape(array.type) << "\", \"source_line\": " << array.line << "}";
        }
    out << "]\n}\n";
    out.close();
    if(!out)
        throw std::runtime_error("can't write debug data file '" + name + "'");
}

static void write_memory_report(std::ostream &out, const compiler &comp, const target &tgt,
                                const std::vector<long> &score,
                                const std::string &label_name, uint32_t memtop,
                                uint32_t reserve_top, uint32_t run_workspace,
                                uint32_t run_workspace_size)
{
    auto startup = estimate_startup_memory(comp, label_name, memtop, reserve_top);
    out << "exBASIC memory report\n"
        << "  MEMTOP: $" << std::hex << std::uppercase << memtop << std::dec
        << " (inclusive)\n"
        << "  Reserved below MEMTOP: " << reserve_top << " bytes\n"
        << "  Effective ceiling: $" << std::hex << std::uppercase
        << (memtop + 1 - reserve_top) << std::dec << " (exclusive)\n"
        << "  RUN workspace: $" << std::hex << std::uppercase << run_workspace << "-$"
        << (run_workspace + run_workspace_size - 1) << std::dec << "\n";
    for(size_t i = 0; i < score.size(); i++)
    {
        auto name = i < tgt.optimization_regions().size() ? tgt.optimization_regions()[i].name
                                                          : std::string("output");
        out << "  " << name << " used: " << score[i] << " bytes\n";
    }
    uint32_t global_bytes = 0;
    for(const auto &variable : comp.debug_variables)
        if(variable.scope == "global")
            global_bytes += variable.size;
    out << "  Global descriptors/scalars: " << global_bytes << " bytes\n"
        << "  Fixed buffers: " << startup.fixed_buffer_bytes << " bytes\n";
    for(const auto &buffer : comp.debug_fixed_buffers)
        out << "    " << buffer.scope << "." << buffer.name << " (" << buffer.type
            << ", capacity " << buffer.capacity << "): " << buffer.size << " bytes\n";
    out << "  Known startup arrays: " << startup.known_array_bytes << " bytes\n";
    for(const auto &array : comp.debug_startup_arrays)
        if(array.known)
            out << "    " << array.name << " (" << array.type << ", "
                << array.elements << " elements): " << array.bytes << " bytes\n";
    if(startup.unresolved_arrays)
    {
        out << "  Unquantified startup arrays: " << startup.unresolved_arrays << "\n";
        for(const auto &array : comp.debug_startup_arrays)
            if(!array.known)
                out << "    " << array.name << " (" << array.type << ", line "
                    << array.line << ")\n";
    }
    out << "  Fixed buffers are included in linked storage, not startup heap.\n"
        << "  Minimum provable startup heap: " << startup.minimum_startup_heap
        << " bytes (arrays and frames used in every run)\n"
        << "  Known arrays and largest frame: " << startup.possible_heap
        << " bytes (arrays " << startup.known_array_bytes << " + frame "
        << startup.largest_reachable_frame << ")\n"
        << "  Program end: $" << std::hex << std::uppercase << startup.program_end
        << std::dec << "\n";
    if(startup.post_startup_free >= 0)
        out << (startup.unresolved_arrays ? "  Known post-startup free (excluding "
                                                 "unquantified arrays): "
                                           : "  Post-startup free: ")
            << startup.post_startup_free << " bytes\n";
    else
        out << "  Post-startup free: 0 bytes (startup requirement exceeds ceiling)\n";
    out << "  Per-call frames:\n";
    if(comp.debug_frames.empty())
        out << "    none\n";
    for(const auto &frame : comp.debug_frames)
    {
        out << "    " << frame.routine << ": " << frame.size << " bytes";
        out << " [" << (frame.reachable ? "reachable/emitted" : "discarded") << "]";
        out << ", code " << frame.bytecode_bytes << " bytecode bytes + "
            << frame.native_bytes_estimate << " estimated native bytes, "
            << frame.literal_bytes << " literal bytes";
        if(frame.temporary_pool)
            out << " (temporary pool " << frame.temporary_pool << ")";
        if(frame.size)
            out << ", recursion limit about "
                << std::min(recursion_ram_bound(startup, frame.size), cpu_stack_calls)
                << " calls (free memory " << recursion_ram_bound(startup, frame.size)
                << ", CPU stack " << cpu_stack_calls << ")";
        if(!frame.runtime_helpers.empty())
        {
            out << ", runtime helpers ";
            for(size_t i = 0; i < frame.runtime_helpers.size(); i++)
                out << (i ? ", " : "") << frame.runtime_helpers[i];
        }
        if(!frame.exclusive_runtime_helpers.empty())
        {
            out << ", retained only for this routine ";
            for(size_t i = 0; i < frame.exclusive_runtime_helpers.size(); i++)
                out << (i ? ", " : "") << frame.exclusive_runtime_helpers[i];
        }
        out << "\n";
        for(const auto &member : frame.members)
        {
            out << "      +" << member.offset << " " << member.name << " (" << member.type
                << ", " << member.storage << "): " << member.size << " bytes";
            if(member.source_line > 0)
                out << " (string expression at source line " << member.source_line << ")";
            out << "\n";
        }
    }
}

// Parse path list into a vector of strings
#ifdef _WIN32
static const bool has_drives = true;
#else
static const bool has_drives = false;
#endif

// Splits a list of folders separated with ":" or ";"
static std::vector<std::string> parse_path_list(const std::string &str)
{
    std::vector<std::string> ret(1);
    for(size_t i = 0; i < str.size(); i++)
    {
        // The ":" after the letter of a Windows drive is part of the path
        bool drive = has_drives && str[i] == ':' && ret.back().size() == 1 &&
                     i + 1 < str.size() && (str[i + 1] == '/' || str[i + 1] == '\\');
        if((str[i] == ':' && !drive) || str[i] == ';')
            ret.emplace_back();
        else
            ret.back() += str[i];
    }
    return ret;
}

// True if the byte at "offset" of the file is 0.  Always false for offset 0.
static bool zero_in_image(const std::string &file, uint32_t offset)
{
    if(!offset)
        return false;
    std::ifstream f(file, std::ios::binary);
    f.seekg(offset);
    return f.get() == 0;
}

int main(int argc, char **argv)
{
    // OS specific initializations
    os::init(argv[0]);

    // Default folders for target and syntax files
    auto syntax_folder = os::get_search_path("syntax");
    auto target_folder = os::get_search_path("");
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string out_name;
    std::string exe_name;
    bool got_outname = false, one_step = false, next_is_output = false;
    int native_mode = 0; // 0 = best target score of hot, lean and all, 1 = hot, 2 = all
    bool keep_temps = false, do_listing = false, emit_debug = false, module_mode = false;
    bool memory_report = false;
    std::string memory_report_file;
    std::string optimize_policy; // empty: size, only of the builds with machine code
    std::string target_name = "default";
    std::string cfg_file_def;
    std::string listing_ext = ".list";
    bool memtop_set = false, reserve_top_set = false, run_workspace_set = false;
    uint32_t start_address = 0x2000; // Default of the linker configurations
    bool start_address_set = false;
    uint32_t memtop_override = 0, reserve_top_override = 0;
    uint32_t run_workspace_override = 0, run_workspace_size_override = 0;
    compiler comp;
    std::vector<std::string> link_opts;
    std::vector<std::string> asm_opts = {"-g"};
    // BAS files, compile INPUT(BAS) to OUTPUT(ASM)
    std::vector<std::tuple<std::string, std::string>> bas_files;
    // ASM files, assemble INPUT(ASM) to OUTPUT(OBJ) producing a listing
    std::vector<std::tuple<std::string, std::string>> asm_files;
    // OBJ files, link INPUT(OBJ) to output executable
    std::vector<std::string> link_files;
    // Temporary files to remove
    std::vector<std::string> temp_files;

    // Process command line options
    for(auto &arg : args)
    {
        // Process delayed options
        if(next_is_output)
        {
            out_name = arg;
            if(exe_name.empty())
                exe_name = out_name;
            next_is_output = false;
            continue;
        }
        // Get possible file extension:
        auto lext = os::get_extension_lower(arg);
        // Process options
        if(arg == "-d")
            comp.do_debug = true;
        else if(arg == "-n")
            comp.optimize = false;
        else if(arg == "-no-ext")
            comp.extended = false;
        else if(arg == "-no-native")
            comp.native = false;
        else if(arg == "-native:hot")
            native_mode = 1;
        else if(arg == "-native:all")
            native_mode = 2;
        else if(arg.rfind("-I:", 0) == 0 || arg.rfind("-I=", 0) == 0)
            comp.include_dirs.push_back(arg.substr(3));
        else if(arg == "-prof")
            comp.show_stats = true;
        else if(arg == "-v")
            return show_version();
        else if(arg == "-c")
        {
            one_step = true;
        }
        else if(arg == "-module")
            module_mode = true;
        else if(arg.rfind("-module-path:", 0) == 0 || arg.rfind("-module-path=", 0) == 0)
            comp.include_dirs.push_back(arg.substr(13));
        else if(arg == "-l")
            comp.show_text = true;
        else if(arg.rfind("-l:", 0) == 0 || arg.rfind("-l=", 0) == 0)
        {
            std::string ext = arg.substr(3);
            if(!ext.size() || to_lower(ext) == "bas")
                return show_error("invalid BASIC listing extension");
            comp.show_text = true;
            listing_ext = "." + arg.substr(3);
        }
        else if(arg == "-ls")
        {
            comp.show_text = true;
            comp.short_text = 120;
        }
        else if(arg.rfind("-ls:", 0) == 0 || arg.rfind("-ls=", 0) == 0)
        {
            size_t pos = 0;
            int len = -1;
            try {
                len = std::stoi(arg.substr(4), &pos, 0);
            }
            catch(...) { }
            if(pos != arg.size() - 4 || len < 1 || len > 256)
                return show_error("'-ls' option needs line length from 1 to 256");
            comp.show_text = true;
            comp.short_text = len;
        }
        else if(arg == "-h")
            return show_help();
        else if(arg == "-keep")
        {
            keep_temps = true;
            do_listing = true;
        }
        else if(arg == "-g")
        {
            do_listing = true;
            emit_debug = true;
        }
        else if(arg == "-memory-report")
            memory_report = true;
        else if(arg.rfind("-optimize:", 0) == 0 || arg.rfind("-optimize=", 0) == 0)
        {
            optimize_policy = arg.substr(10);
            if(optimize_policy != "size" && optimize_policy != "speed" &&
               optimize_policy != "headroom")
                return show_error("invalid optimize policy '" + optimize_policy +
                                  "' (use size, speed, or headroom)");
        }
        else if(arg.rfind("-memory-report:", 0) == 0 ||
                arg.rfind("-memory-report=", 0) == 0)
        {
            memory_report = true;
            memory_report_file = arg.substr(15);
            if(memory_report_file.empty())
                return show_error("-memory-report needs a file name after ':'");
        }
        else if(arg.empty())
            return show_error("invalid argument, try -h for help");
        else if(arg.rfind("-o", 0) == 0)
        {
            if(got_outname)
                return show_error("multiple '-o' option for the same file");
            got_outname = true;
            if(arg.size() > 2)
            {
                // Not a file name, but other option not known
                auto colon = arg.find(':');
                if(arg.rfind("-opt", 0) == 0 || arg.rfind("-out", 0) == 0 ||
                   arg.find('=') != arg.npos || (colon != arg.npos && colon != 3))
                    return show_error("invalid option '" + arg + "', try -h for help");
                out_name = arg.substr(2);
                if(exe_name.empty())
                    exe_name = out_name;
            }
            else
                next_is_output = true;
        }
        else if(arg.rfind("-s:", 0) == 0 || arg.rfind("-s=", 0) == 0)
        {
            auto seg = arg.substr(3);
            if(!seg.size() || (seg.find('"') != std::string::npos))
                return show_error("invalid segment name");
            comp.segname = seg;
        }
        else if(arg.rfind("-t:", 0) == 0 || arg.rfind("-t=", 0) == 0)
        {
            auto tgt = arg.substr(3);
            if(!tgt.size() || (tgt.find('"') != std::string::npos))
                return show_error("invalid compiler target name");
            target_name = tgt;
        }
        else if(arg.rfind("-C:", 0) == 0 || arg.rfind("-C=", 0) == 0)
        {
            cfg_file_def = arg.substr(3);
        }
        else if(arg.rfind("-X:", 0) == 0 || arg.rfind("-X=", 0) == 0)
        {
            asm_opts.push_back(arg.substr(3));
        }
        else if(arg.rfind("-S:", 0) == 0 || arg.rfind("-S=", 0) == 0)
        {
            link_opts.push_back("--start-addr");
            if(!parse_address(arg.substr(3), start_address))
                return show_error("invalid start address '" + arg.substr(3) + "'");
            link_opts.push_back(std::to_string(start_address));
            start_address_set = true;
        }
        else if(arg.rfind("-memtop:", 0) == 0 || arg.rfind("-memtop=", 0) == 0)
        {
            if(!parse_address(arg.substr(8), memtop_override))
                return show_error("invalid MEMTOP address '" + arg.substr(8) + "'");
            memtop_set = true;
        }
        else if(arg.rfind("-reserve-top:", 0) == 0 ||
                arg.rfind("-reserve-top=", 0) == 0)
        {
            if(!parse_address(arg.substr(13), reserve_top_override))
                return show_error("invalid reserve-top byte count '" + arg.substr(13) + "'");
            reserve_top_set = true;
        }
        else if(arg.rfind("-run-workspace:", 0) == 0 ||
                arg.rfind("-run-workspace=", 0) == 0)
        {
            auto value = arg.substr(15);
            auto comma = value.find(',');
            auto address = value.substr(0, comma);
            if(!parse_address(address, run_workspace_override))
                return show_error("invalid RUN workspace address '" + address + "'");
            if(comma != value.npos)
            {
                auto size = value.substr(comma + 1);
                if(!parse_address(size, run_workspace_size_override) || !run_workspace_size_override)
                    return show_error("invalid RUN workspace size '" + size + "'");
            }
            run_workspace_set = true;
        }
        else if(arg.rfind("-DL:", 0) == 0 || arg.rfind("-DL=", 0) == 0)
        {
            link_opts.push_back("--define");
            link_opts.push_back(arg.substr(4));
        }
        else if(arg.rfind("-syntax-path:", 0) == 0 || arg.rfind("-syntax-path=", 0) == 0)
        {
            syntax_folder = parse_path_list(arg.substr(13));
        }
        else if(arg.rfind("-target-path:", 0) == 0 || arg.rfind("-target-path=", 0) == 0)
        {
            target_folder = parse_path_list(arg.substr(13));
        }
        else if(arg[0] == '-')
            return show_error("invalid option '" + arg + "', try -h for help");
        else if(lext == "o" || lext == "obj")
        {
            // An object file, pass to the linker
            link_files.push_back(arg);
        }
        else if(lext == "s" || lext == "asm")
        {
            // An assembly file, pass to the assembler and linker
            std::string obj_name = os::add_extension(arg, ".o");
            if(got_outname)
            {
                obj_name = os::add_extension(out_name, ".o");
                got_outname = false;
            }

            asm_files.emplace_back(arg, obj_name);
            if(!one_step)
                link_files.push_back(obj_name);
        }
        else
        {
            // Other files are assumed to be BASIC sources
            std::string asm_name = os::add_extension(arg, ".asm");
            std::string obj_name = os::add_extension(arg, ".o");
            if(got_outname)
            {
                asm_name = os::add_extension(out_name, ".asm");
                obj_name = os::add_extension(out_name, ".o");
                got_outname = false;
            }

            bas_files.emplace_back(arg, asm_name);
            if(!one_step)
            {
                asm_files.emplace_back(asm_name, obj_name);
                link_files.push_back(obj_name);
            }
        }
    }
    if(!bas_files.size() && !asm_files.size() && !link_files.size())
        return show_error("missing input file name");
    if(next_is_output)
        return show_error("option '-o' must supply a file name");
    // A program is compiled as a whole, so FUNC calls and variables can be
    // checked: other BASIC files are added with INCLUDE.
    if(bas_files.size() > 1 && !one_step)
        return show_error("only one BASIC file can be linked into a program, '" +
                          std::get<0>(bas_files[1]) + "' is the second one; add it with "
                          "INCLUDE \"" + std::get<0>(bas_files[1]) + "\" instead");

    // Read target definition
    target tgt;

    try
    {
        tgt.load(target_folder, syntax_folder, target_name);
    }
    catch(std::exception &e)
    {
        std::cerr << e.what() << "\n";
        return 1;
    }
    std::string lib_name = os::compiler_path(tgt.lib());
    std::string cfg_file =
        cfg_file_def.size() ? cfg_file_def : os::compiler_path(tgt.cfg());
    asm_opts.insert(asm_opts.end(), tgt.ca65_args().begin(), tgt.ca65_args().end());
    comp.module_target = tgt.name();

    if(module_mode)
    {
        if(bas_files.size() != 1 || link_files.size() > 1)
            return show_error("-module needs exactly one BASIC module source");
        auto input = std::get<0>(bas_files[0]);
        auto base = out_name.empty() ? input : out_name;
        auto object = os::add_extension(base, ".o");
        auto interface_name = os::add_extension(base, ".exi");
        std::cerr << "MODULE compile '" << input << "' to '" << object << "' and '"
                  << interface_name << "'\n";
        if(memory_report)
            return show_error("-memory-report needs a linked program, it can't be used with "
                              "-module");
        return comp.compile_module(input, object, interface_name, tgt.sl(), keep_temps,
                                   asm_opts, do_listing);
    }

    const uint32_t resolved_memtop = memtop_set ? memtop_override : tgt.memtop();
    const uint32_t resolved_reserve_top =
        reserve_top_set ? reserve_top_override : tgt.reserve_top();
    const uint32_t resolved_run_workspace =
        run_workspace_set ? run_workspace_override : tgt.run_workspace();
    const uint32_t resolved_run_workspace_size =
        run_workspace_set && run_workspace_size_override ? run_workspace_size_override
                                                         : tgt.run_workspace_size();
    if(resolved_reserve_top > resolved_memtop + 1)
        return show_error("reserve-top extends below address zero");
    if(!resolved_run_workspace_size ||
       resolved_run_workspace + resolved_run_workspace_size > 0x10000u)
        return show_error("RUN workspace extends past the address space");
    if((resolved_run_workspace & 0xFF) != 0)
        return show_error("RUN workspace must be page aligned");
    if(resolved_run_workspace_size < 0x100)
        return show_error("RUN workspace must be at least 256 bytes");
    const uint32_t effective_top = resolved_memtop + 1 - resolved_reserve_top;
    // With other linker configuration, the program can be at other address
    const bool known_layout = cfg_file_def.empty() || start_address_set;
    if(known_layout && effective_top <= start_address)
        return show_error("the memory ceiling (MEMTOP less reserve-top) is below the start "
                          "address of the program");
    // $0500 to $05FF is only used while a program runs
    if(resolved_run_workspace < 0x0500)
        return show_error("RUN workspace overlaps the memory of the OS or the stacks");
    const uint32_t workspace_end = resolved_run_workspace + resolved_run_workspace_size;
    if(known_layout && resolved_run_workspace < effective_top && workspace_end > start_address)
        return show_error("RUN workspace overlaps the program memory region");
    if(workspace_end > tgt.memtop() + 1)
        return show_error("RUN workspace is above the free memory of the target");
    auto linker_define = [&](const std::string &name, uint32_t value) {
        link_opts.push_back("--define");
        link_opts.push_back(name + "=" + std::to_string(value));
    };
    linker_define("__EXB_MEMTOP__", resolved_memtop);
    linker_define("__EXB_RESERVE_TOP__", resolved_reserve_top);
    linker_define("__EXB_RUN_WORKSPACE__", resolved_run_workspace);
    linker_define("__EXB_RUN_WORKSPACE_SIZE__", resolved_run_workspace_size);

    // Guess final exe file name
    if(link_files.size() && exe_name.empty())
        exe_name = os::add_extension(link_files[0], tgt.bin_ext());
    const auto metrics_map_name = exe_name + ".exbmap";
    const auto metrics_label_name = do_listing ? os::add_extension(exe_name, ".lbl")
                                                : exe_name + ".exblbl";
    const auto metrics_debug_name = exe_name + ".cc65.dbg";
    if(link_files.size())
    {
        temp_files.push_back(metrics_map_name);
        if(!do_listing)
            temp_files.push_back(metrics_label_name);
        if(emit_debug)
            temp_files.push_back(metrics_debug_name);
    }

    // The files written must not replace a file given in the command line, nor
    // each other.
    {
        auto normal = [](const std::string &name) {
            auto path = os::absolute_path(name);
#ifdef _WIN32
            for(auto &c : path)
                c = c == '/' ? '\\' : char(std::tolower((unsigned char)c));
#endif
            return path;
        };
        std::map<std::string, std::string> outputs;
        std::map<std::string, std::string> inputs;
        std::set<std::string> generated;
        std::string clash;
        auto add_output = [&](const std::string &name, const std::string &from) {
            auto path = normal(name);
            if(clash.empty() && inputs.count(path))
                clash = "'" + name + "' is an input file, but compiling '" + from +
                        "' writes a file with the same name";
            else if(clash.empty() && outputs.count(path))
                clash = "'" + outputs[path] + "' and '" + from + "' both write '" + name + "'";
            outputs[path] = from;
        };
        for(auto &f : bas_files)
        {
            inputs[normal(std::get<0>(f))] = std::get<0>(f);
            if(!one_step)
                generated.insert(std::get<1>(f));
        }
        // Each BASIC file adds its assembly to the list, find the others
        for(auto &f : asm_files)
        {
            auto g = generated.find(std::get<0>(f));
            if(g != generated.end())
                generated.erase(g);
            else
                inputs[normal(std::get<0>(f))] = std::get<0>(f);
        }
        std::multiset<std::string> objects;
        for(auto &f : asm_files)
            objects.insert(std::get<1>(f));
        for(auto &f : link_files)
        {
            auto o = objects.find(f);
            if(o != objects.end())
                objects.erase(o);
            else
                inputs[normal(f)] = f;
        }
        for(auto &f : bas_files)
            add_output(std::get<1>(f), std::get<0>(f));
        for(auto &f : asm_files)
            add_output(std::get<1>(f), std::get<0>(f));
        if(link_files.size())
            add_output(exe_name, link_files[0]);
        if(!clash.empty())
            return show_error(clash + "; rename one or use -o");
    }

    struct build_artifacts
    {
        int status = 0;
        std::string exe;
        std::string map;
        std::string label;
        std::string debug;
        std::string diagnostic;
        std::vector<std::pair<std::string, std::string>> selected_files;
        // Assembly and object files, only wanted with "-keep"
        std::vector<std::pair<std::string, std::string>> intermediate_files;
    };
    auto tagged_name = [](const std::string &name, const std::string &tag) {
        return tag.empty() ? name : name + "." + tag;
    };
    auto copy_artifact = [](const std::string &source, const std::string &destination) {
        if(source == destination)
            return true;
        std::ifstream in(source, std::ios::binary);
        std::ofstream out(destination, std::ios::binary | std::ios::trunc);
        out << in.rdbuf();
        return bool(in) && bool(out);
    };

    // Compile, assemble and link into candidate-specific artifacts. Generated
    // BASIC assembly, objects, listings, maps, labels, debug data and binaries
    // never overwrite another candidate's files.
    auto build_once = [&](const std::string &tag) -> build_artifacts {
        build_artifacts result;
        result.exe = tagged_name(exe_name, tag);
        result.map = tagged_name(metrics_map_name, tag);
        result.label = tagged_name(metrics_label_name, tag);
        result.debug = tagged_name(metrics_debug_name, tag);
        std::map<std::string, std::string> generated_assembly;
        std::map<std::string, std::string> generated_objects;
        for(auto &f : bas_files)
        {
            auto bas_name = std::get<0>(f), final_asm_name = std::get<1>(f);
            auto asm_name = tagged_name(final_asm_name, tag);
            generated_assembly[final_asm_name] = asm_name;
            result.intermediate_files.emplace_back(asm_name, final_asm_name);
            auto listing_name = os::add_extension(bas_name, listing_ext);
            std::cerr << (comp.has_parsed_program(bas_name) ? "BAS generate '" : "BAS compile '")
                      << bas_name << "' to '" << asm_name << "'\n";
            if(comp.show_text)
                std::cerr << "    with " << (comp.short_text ? "minimized" : "expanded")
                          << " listing to '" << listing_name << "'\n";
            auto e = comp.compile_file(bas_name, asm_name, tgt.sl(), listing_name);
            if(e)
            {
                result.status = 1;
                return result;
            }
            if(!one_step && !tag.empty())
                temp_files.push_back(asm_name);
        }
        for(auto &f : asm_files)
        {
            auto final_asm_name = std::get<0>(f), final_obj_name = std::get<1>(f);
            auto generated = generated_assembly.find(final_asm_name);
            auto asm_name = generated == generated_assembly.end() ? final_asm_name
                                                                   : generated->second;
            auto obj_name = tagged_name(final_obj_name, tag);
            auto final_lst_name = os::add_extension(final_obj_name, ".lst");
            auto lst_name = tagged_name(final_lst_name, tag);
            generated_objects[final_obj_name] = obj_name;
            result.intermediate_files.emplace_back(obj_name, final_obj_name);
            if(do_listing)
                result.selected_files.emplace_back(lst_name, final_lst_name);

            std::cerr << "ASM assemble '" << asm_name << "' to '" << obj_name << "'\n";
            std::vector<std::string> args{
                "ca65", "-I", os::compiler_path("asminc"), "-o", obj_name};
            if(do_listing)
                args.insert(args.end(), {"-l", lst_name});
            for(auto &o : asm_opts)
                args.push_back(o);
            args.push_back(asm_name);
            auto e = os::prog_exec("ca65", args);
            if(e)
            {
                show_error("can't assemble file\n");
                result.status = 1;
                return result;
            }
            if(!one_step && !tag.empty())
            {
                temp_files.push_back(obj_name);
                if(do_listing)
                    temp_files.push_back(lst_name);
            }
        }
        if(link_files.size())
        {
            std::cerr << "LINK " << result.exe << "\n";
            std::vector<std::string> args{"ld65", "-C", cfg_file, "-o", result.exe,
                                          "--mapfile", result.map, "-Ln", result.label};
            if(emit_debug)
                args.insert(args.end(), {"--dbgfile", result.debug});
            for(auto &l : link_opts)
                args.push_back(l);
            for(auto &f : link_files)
            {
                auto generated = generated_objects.find(f);
                args.push_back(generated == generated_objects.end() ? f : generated->second);
            }
            // The modules are libraries that can use each other
            if(!comp.module_objects.empty())
            {
                args.push_back("--start-group");
                args.insert(args.end(), comp.module_objects.begin(), comp.module_objects.end());
                args.push_back("--end-group");
            }
            args.push_back(lib_name);
            auto diagnostic_name = tag.empty() ? std::string() : result.exe + ".link.log";
            auto e = os::prog_exec("ld65", args, diagnostic_name);
            // Moves the code by one page while a byte that can't be 0 is 0
            if(!e && zero_in_image(result.exe, tgt.rom_nonzero()))
            {
                bool moved = false;
                for(int pad = 1; !moved && pad < 16; pad++)
                {
                    auto pad_args = args;
                    pad_args.insert(pad_args.begin() + 1,
                                    {"--define", "__EXB_ROM_PAD__=" + std::to_string(pad)});
                    if(os::prog_exec("ld65", pad_args, result.exe + ".link.log"))
                        break; // Does not fit
                    moved = !zero_in_image(result.exe, tgt.rom_nonzero());
                }
                os::remove_file(result.exe + ".link.log");
                if(!moved)
                    e = os::prog_exec("ld65", args, diagnostic_name);
            }
            if(!diagnostic_name.empty())
            {
                std::ifstream diagnostic(diagnostic_name, std::ios::binary);
                result.diagnostic.assign(std::istreambuf_iterator<char>(diagnostic),
                                         std::istreambuf_iterator<char>());
                diagnostic.close();
                os::remove_file(diagnostic_name);
            }
            if(e)
            {
                result.status = 2;
                return result;
            }
            result.selected_files.emplace_back(result.exe, exe_name);
            result.selected_files.emplace_back(result.map, metrics_map_name);
            result.selected_files.emplace_back(result.label, metrics_label_name);
            if(emit_debug)
                result.selected_files.emplace_back(result.debug, metrics_debug_name);
            if(!tag.empty())
            {
                temp_files.push_back(result.exe);
                temp_files.push_back(result.map);
                temp_files.push_back(result.label);
                if(emit_debug)
                    temp_files.push_back(result.debug);
            }
        }
        return result;
    };
    // The most used variables go to the free page zero.  The space depends on the
    // runtime linked, so it is known after linking: starts with the value of the
    // last candidate and builds again if it was not right.
    int zero_page_vars = 0;
    const bool use_zero_page = !one_step && link_files.size() == 1 && bas_files.size() == 1;
    auto build = [&](const std::string &tag = std::string()) -> build_artifacts {
        comp.zero_page_vars = use_zero_page ? zero_page_vars : 0;
        for(int tries = 0;; tries++)
        {
            auto result = build_once(tag);
            const int used = comp.zero_page_used;
            if(!use_zero_page || !comp.native || !comp.optimize || result.status == 1)
                return result;
            if(result.status)
            {
                if(!used || (!tag.empty() && result.diagnostic.find("'ZP'") == std::string::npos))
                    return result;
                comp.zero_page_vars = 0;
                continue;
            }
            auto labels = read_label_file(result.label);
            auto last = labels.find("__ZP_LAST__");
            if(last == labels.end())
                return result;
            // $CB and up are for the machine code of the user
            const int bytes = 2 * used + 0xCB - int(last->second);
            const int room = std::max(0, bytes / 2);
            const bool more = room > used && used == comp.zero_page_vars;
            if(room >= used && (!more || tries > 2))
                return result;
            zero_page_vars = comp.zero_page_vars = tries > 2 ? 0 : room;
        }
    };
    auto select_artifacts = [&](const build_artifacts &artifacts) {
        for(const auto &file : artifacts.selected_files)
            if(!copy_artifact(file.first, file.second))
                return false;
        if(keep_temps)
            for(const auto &file : artifacts.intermediate_files)
                if(!copy_artifact(file.first, file.second))
                    return false;
        return true;
    };
    auto cleanup_temporary_artifacts = [&]() {
        if(!keep_temps)
            for(const auto &name : temp_files)
                os::remove_file(name);
    };
    // By default, build the program with several selections of machine
    // code (all the code possible, the code that runs often, and the code
    // that runs often less the loops where it saves little time), each with
    // and without the extended instructions, and keep the best target-region score.
    // On a tie, the first one in this order (the faster one) is kept.
    auto file_size = [](const std::string &name) -> long {
        std::ifstream f(name, std::ios::binary | std::ios::ate);
        return f ? long(f.tellg()) : -1;
    };
    auto candidate_score = [&](const build_artifacts &artifacts) -> std::vector<long> {
        if(tgt.optimization_regions().empty())
            return {file_size(artifacts.exe)};
        return linked_region_usage(tgt, artifacts.map, artifacts.label);
    };
    int e;
    std::string optimizer_choice;
    std::vector<build_artifacts> link_failures;
    if(native_mode == 0 && comp.native && comp.optimize && bas_files.size() && link_files.size())
    {
        struct cand
        {
            bool all, lean, ext, native;
        };
        std::vector<cand> cands;
        for(bool ext : {true, false})
        {
            if(ext && !comp.extended)
                continue;
            cands.push_back({true, false, ext, true});
            cands.push_back({false, false, ext, true});
            cands.push_back({false, true, ext, true});
            // Slower, so only if the program must be as small as possible
            if(optimize_policy == "size" || optimize_policy == "headroom")
                cands.push_back({false, false, ext, false});
        }
        auto set = [&](const cand &c) {
            comp.native_all = c.all;
            comp.native_lean = c.lean;
            comp.native = c.native;
            comp.extended = c.ext;
        };
        std::vector<std::vector<long>> score(cands.size());
        std::vector<bool> linked(cands.size(), false);
        std::vector<bool> startup_fits(cands.size(), false);
        std::vector<long> candidate_headroom(cands.size(), 0);
        std::vector<build_artifacts> artifacts(cands.size());
        // The reports use the data of the selected candidate
        compiler best_comp = comp;
        int best = -1;
        auto speed_rank = [](const cand &c) {
            return (c.all ? 300 : c.lean ? 100 : 200) + (c.ext ? 10 : 0);
        };
        e = 0;
        for(size_t i = 0; i < cands.size(); i++)
        {
            set(cands[i]);
            artifacts[i] = build("candidate-" + std::to_string(i));
            int r = artifacts[i].status;
            // A compile or assembly error is the same in all builds: report
            // it only once.
            if(r == 1)
            {
                e = 1;
                break;
            }
            linked[i] = !r;
            if(r == 2)
                link_failures.push_back(artifacts[i]);
            if(linked[i])
                score[i] = candidate_score(artifacts[i]);
            if(linked[i])
            {
                auto startup = estimate_startup_memory(comp, artifacts[i].label,
                                                       resolved_memtop,
                                                       resolved_reserve_top);
                candidate_headroom[i] = startup.post_startup_free;
                startup_fits[i] = startup.post_startup_free >= 0;
            }
            if(linked[i] && startup_fits[i])
            {
                bool better = best < 0;
                if(!better && optimize_policy == "speed")
                    better = speed_rank(cands[i]) > speed_rank(cands[best]);
                else if(!better && optimize_policy == "headroom")
                {
                    better = candidate_headroom[i] > candidate_headroom[best];
                }
                else if(!better)
                    better = score_less(score[i], score[best]);
                if(better)
                {
                    best = i;
                    best_comp = comp;
                }
            }
        }
        if(e != 1 && best < 0)
        {
            bool linked_candidate = std::find(linked.begin(), linked.end(), true) != linked.end();
            bool fitting_startup = std::find(startup_fits.begin(), startup_fits.end(), true) !=
                                   startup_fits.end();
            if(linked_candidate && !fitting_startup)
            {
                std::cerr << "Every linked optimizer candidate exceeds the provable startup "
                             "memory requirement.\n";
                for(size_t i = 0; i < cands.size(); i++)
                    if(linked[i])
                        std::cerr << "  candidate " << i << ": " << candidate_headroom[i]
                                  << " bytes post-startup headroom\n";
                cleanup_temporary_artifacts();
                return show_error("provable startup memory exceeds the selected target");
            }
            // Each candidate has already emitted its linker diagnostic.  Do
            // not rerun one merely to reproduce the same failure.
            e = 2;
        }
        else if(e != 1)
        {
            std::cerr << "Optimizer candidates:\n";
            for(size_t i = 0; i < cands.size(); i++)
            {
                if(!linked[i])
                    continue;
                const char *mode = !cands[i].native ? "bytecode"
                                   : cands[i].all ? "native-all"
                                   : cands[i].lean ? "native-lean"
                                                   : "native-hot";
                std::cerr << "  " << i << ": " << mode
                          << (cands[i].ext ? "+ext" : "-no-ext");
                if(!score[i].empty())
                {
                    std::cerr << " size";
                    for(long used : score[i])
                        std::cerr << " " << used;
                    std::cerr << " headroom "
                              << (candidate_headroom[i] > 0 ? candidate_headroom[i] : 0)
                              << " bytes"
                              << (startup_fits[i] ? "" : " (startup requirements exceed target)");
                }
                std::cerr << (int(i) == best ? " (selected)\n" : "\n");
            }
            if(best > 0)
            {
                auto &c = cands[best];
                auto baseline = std::find(linked.begin(), linked.end(), true) - linked.begin();
                std::cerr << (c.native ? "Using machine code " : "Using only bytecode")
                          << (!c.native ? "" : c.all ? "for all the code" : c.lean ? "only where it saves time"
                                                                  : "only for the code that runs often")
                          << (c.ext || !cands[0].ext ? "" : ", without extended instructions");
                if(!tgt.optimization_regions().empty() && !score[best].empty() &&
                   baseline < long(score.size()) &&
                   !score[baseline].empty())
                    std::cerr << " (" << tgt.optimization_regions()[0].name << " uses "
                              << score[best][0] << " bytes instead of " << score[baseline][0]
                              << ")";
                std::cerr << ".\n";
            }
            comp = best_comp;
            optimizer_choice = !cands[best].native ? "bytecode"
                               : cands[best].all ? "native-all"
                               : cands[best].lean ? "native-lean"
                                                  : "native-hot";
            if(!cands[best].ext)
                optimizer_choice += "-no-ext";
            if(!select_artifacts(artifacts[best]))
            {
                show_error("can't select optimizer candidate artifacts\n");
                e = 1;
            }
            else
                e = 0;
        }
        comp.native_all = comp.native_lean = false;
    }
    else
    {
        comp.native_all = native_mode == 2;
        optimizer_choice = !comp.native ? "bytecode"
                           : native_mode == 2 ? "native-all"
                                              : "native-hot";
        // The final names can belong to other files of the user, so they are
        // only written when the intermediate files are the result.
        auto single = build(one_step || keep_temps ? "" : "build");
        e = single.status;
        if(e == 2)
            link_failures.push_back(single);
        else if(!e && !select_artifacts(single))
            e = 1;
    }
    // The extended instructions add to the number of instructions in the
    // program, so a very big program could go over the limit of 127.  Retry
    // without them before reporting the link error.
    if(e == 2 && comp.extended && comp.optimize && bas_files.size())
    {
        std::cerr << "LINK failed, retrying without extended instructions.\n";
        comp.extended = false;
        auto fallback = build("fallback-no-ext");
        e = fallback.status;
        if(e == 2)
            link_failures.push_back(fallback);
        else if(!e && !select_artifacts(fallback))
            e = 1;
    }
    if(e == 2 && comp.native && comp.optimize && bas_files.size())
    {
        std::cerr << "LINK failed, retrying without machine code.\n";
        comp.native = false;
        auto fallback = build("fallback-bytecode");
        e = fallback.status;
        if(e == 2)
            link_failures.push_back(fallback);
        else if(!e && !select_artifacts(fallback))
            e = 1;
    }
    if(e == 2)
    {
        auto overflow = [](const std::string &diagnostic) {
            uint64_t best = std::numeric_limits<uint64_t>::max();
            size_t at = 0;
            while((at = diagnostic.find(" bytes", at)) != diagnostic.npos)
            {
                size_t begin = at;
                while(begin && std::isdigit((unsigned char)diagnostic[begin - 1]))
                    begin--;
                if(begin < at)
                {
                    auto context = diagnostic.substr(begin > 64 ? begin - 64 : 0,
                                                     at - (begin > 64 ? begin - 64 : 0));
                    if(context.find("overflow") != context.npos ||
                       context.find("Overflow") != context.npos)
                    {
                        try
                        {
                            best = std::min<uint64_t>(
                                best,
                                std::stoull(diagnostic.substr(begin, at - begin)));
                        }
                        catch(...) { }
                    }
                }
                at += 6;
            }
            return best;
        };
        const build_artifacts *best_failure = nullptr;
        uint64_t best_overflow = std::numeric_limits<uint64_t>::max();
        for(const auto &failure : link_failures)
        {
            if(failure.diagnostic.empty())
                continue;
            auto amount = overflow(failure.diagnostic);
            if(!best_failure || amount < best_overflow ||
               (amount == best_overflow &&
                failure.diagnostic.size() < best_failure->diagnostic.size()))
            {
                best_failure = &failure;
                best_overflow = amount;
            }
        }
        const bool too_big = best_overflow != std::numeric_limits<uint64_t>::max();
        if(too_big)
            std::cerr << "All optimizer candidates failed to fit the selected target.\n";
        if(best_failure)
            std::cerr << best_failure->diagnostic;
        if(too_big)
            std::cerr << "Remedies: reduce code or fixed buffers, choose a higher MEMTOP where the "
                     "machine permits it, reduce reserve-top, or select a target with more "
                     "available memory. Use -memory-report on a fitting build for region totals.\n";
        cleanup_temporary_artifacts();
        return show_error("can't link file\n");
    }
    if(e)
    {
        cleanup_temporary_artifacts();
        return e;
    }

    std::vector<long> final_score;
    if(link_files.size())
    {
        build_artifacts selected;
        selected.exe = exe_name;
        selected.map = metrics_map_name;
        selected.label = metrics_label_name;
        final_score = candidate_score(selected);
        auto startup = estimate_startup_memory(comp, metrics_label_name, resolved_memtop,
                                               resolved_reserve_top);
        if(startup.post_startup_free < 0)
        {
            auto effective = uint64_t(resolved_memtop) + 1 - resolved_reserve_top;
            std::cerr << "Provable startup memory requirement exceeds the target by "
                      << -startup.post_startup_free << " bytes (program end "
                      << startup.program_end << " + startup heap "
                      << startup.minimum_startup_heap << " > effective ceiling "
                      << effective << ").\n";
            std::remove(exe_name.c_str());
            cleanup_temporary_artifacts();
            return show_error("provable startup memory exceeds the selected target");
        }
        auto room = startup.post_startup_free + int64_t(startup.minimum_startup_heap);
        if(int64_t(startup.possible_heap) > room)
            std::cerr << "warning: the arrays and the largest frame use "
                      << startup.possible_heap << " bytes if all are needed at the same "
                      << "time, only " << room << " are free.\n";
        if(zero_in_image(exe_name, tgt.rom_nonzero()))
            std::cerr << "warning: the byte that tells the OS of the 400 and 800 if there is "
                      << "a second cartridge is 0, this image can't start on them.\n";
    }
    try
    {
        if(emit_debug && link_files.size())
            write_debug_json(os::add_extension(exe_name, ".exdbg.json"), comp, tgt,
                             target_name, metrics_map_name, metrics_label_name,
                             optimizer_choice, final_score, resolved_memtop,
                             resolved_reserve_top, resolved_run_workspace,
                             resolved_run_workspace_size);
        if(memory_report)
        {
            if(memory_report_file.empty())
                write_memory_report(std::cerr, comp, tgt, final_score,
                                    metrics_label_name, resolved_memtop,
                                    resolved_reserve_top, resolved_run_workspace,
                                    resolved_run_workspace_size);
            else
            {
                std::ofstream report(memory_report_file);
                if(!report)
                    return show_error("can't create memory report '" + memory_report_file + "'");
                write_memory_report(report, comp, tgt, final_score,
                                    metrics_label_name, resolved_memtop,
                                    resolved_reserve_top, resolved_run_workspace,
                                    resolved_run_workspace_size);
                report.close();
                if(!report)
                    return show_error("can't write memory report '" + memory_report_file + "'");
            }
        }
    }
    catch(const std::exception &error)
    {
        return show_error(error.what());
    }

    // Remove all intermediate files
    cleanup_temporary_artifacts();

    return 0;
}
