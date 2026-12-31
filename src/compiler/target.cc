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

// target.cc: read target definitions
#include "target.h"
#include "os.h"
#include "synt-optimize.h"
#include "synt-parser.h"
#include "synt-preproc.h"
#include "synt-pstate.h"
#include "synt-sm-list.h"
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

class target_file
{
  public:
    std::vector<std::string> target_path;
    std::vector<std::string> slist;
    std::vector<std::string> ca65_args;
    std::string lib_name;
    std::string cfg_name;
    std::string bin_ext;
    uint32_t memtop = 0xBC1F;
    uint32_t reserve_top = 0;
    uint32_t run_workspace = 0x0600;
    uint32_t run_workspace_size = 0x0100;
    uint32_t rom_nonzero = 0, rom_start = 0;
    std::vector<target::optimization_region> optimization_regions;
    target_file(std::vector<std::string> target_path) : target_path(target_path) {}
    // Returns the name of the target: the file name, or the name of the included
    // target if the file has nothing else
    std::string read_file(std::string fname);
};

bool parse_address(const std::string &text, uint32_t &result)
{
    // Hexadecimal with "$" or "0x", or decimal, also with leading zeros
    int base = 10;
    size_t start = 0;
    if(text[0] == '$')
        base = 16, start = 1;
    else if(text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        base = 16, start = 2;
    if(text.size() == start || !std::isxdigit((unsigned char)text[start]))
        return false;
    char *end = nullptr;
    errno = 0;
    auto value = std::strtoul(text.c_str() + start, &end, base);
    if(*end || errno || value > 0xFFFF)
        return false;
    result = uint32_t(value);
    return true;
}

static uint32_t parse_number(const std::string &text, const std::string &key,
                             const std::string &fname)
{
    uint32_t result = 0;
    if(!parse_address(text, result))
        throw std::runtime_error("Bad numeric value '" + text + "' for " + key +
                                 " in target file '" + fname + "'");
    return result;
}

static std::vector<std::string> split_args(const std::string &args)
{
    std::vector<std::string> result;
    std::istringstream input(args);
    std::string item;
    while(input >> item)
        result.push_back(item);
    return result;
}

static std::string sub(std::string inp, size_t s, size_t e)
{
    if(s >= inp.size() || s >= e)
        return std::string();
    else if(e >= inp.size())
        return inp.substr(s);
    else
        return inp.substr(s, e - s);
}

std::string target_file::read_file(std::string fname)
{
    if(!fname.size())
        fname = "default";

    // Add extension if missing
    if(fname.find('.') == fname.npos)
        fname = os::add_extension(fname, ".tgt");

    if(!os::path_absolute(fname))
        fname = os::search_path(target_path, fname);

    std::ifstream f;
    f.open(fname);
    if(!f.is_open())
        throw std::runtime_error("Can't open target definition file '" + fname + "'");

    // Read:
    std::string line, included;
    size_t keys = 0;
    while(std::getline(f, line))
    {
        // Parse line:
        auto s = line.find_first_not_of(" \t\r\n");
        // Skip blank lines and comments
        if(s != line.npos && line[s] != '#')
        {
            // split line into "key" and "args":
            auto e = line.find_first_of(" \t\r\n", s);
            auto a = line.find_first_not_of(" \t\r\n", e);
            auto key = sub(line, s, e);
            auto args = sub(line, a, line.npos);
            keys++;
            if(key == "include")
            {
                included = read_file(args);
            }
            else if(key == "library")
            {
                lib_name = args;
            }
            else if(key == "config")
            {
                cfg_name = args;
            }
            else if(key == "extension")
            {
                bin_ext = args;
            }
            else if(key == "ca65")
            {
                size_t i = 0;
                while(i < args.size())
                {
                    auto e = args.find_first_of(" \t\r\n", i);
                    ca65_args.push_back(sub(args, i, e));
                    i = args.find_first_not_of(" \t\r\n", e);
                }
            }
            else if(key == "memtop")
            {
                memtop = parse_number(args, key, fname);
            }
            else if(key == "reserve-top")
            {
                reserve_top = parse_number(args, key, fname);
            }
            else if(key == "run-workspace")
            {
                auto values = split_args(args);
                if(values.empty() || values.size() > 2)
                    throw std::runtime_error("run-workspace needs an address and optional size "
                                             "in target file '" + fname + "'");
                run_workspace = parse_number(values[0], key, fname);
                if(values.size() == 2)
                    run_workspace_size = parse_number(values[1], key, fname);
                if(!run_workspace_size || run_workspace + run_workspace_size > 0x10000u)
                    throw std::runtime_error("run-workspace extends past address space in target "
                                             "file '" + fname + "'");
            }
            else if(key == "rom-nonzero")
            {
                auto values = split_args(args);
                if(values.size() != 2)
                    throw std::runtime_error("rom-nonzero needs the address of the byte and of the "
                                             "start of the image in target file '" + fname + "'");
                rom_nonzero = parse_number(values[0], key, fname);
                rom_start = parse_number(values[1], key, fname);
                if(rom_nonzero < rom_start)
                    throw std::runtime_error("rom-nonzero is outside of the image in target file '" +
                                             fname + "'");
            }
            else if(key == "optimization-region")
            {
                auto values = split_args(args);
                if(values.size() < 2)
                    throw std::runtime_error("optimization-region needs a name and at least one "
                                             "segment in target file '" + fname + "'");
                target::optimization_region region;
                region.name = values.front();
                region.segments.assign(values.begin() + 1, values.end());
                optimization_regions.push_back(region);
            }
            else if(key == "clear-optimization-regions")
            {
                if(!args.empty())
                    throw std::runtime_error("clear-optimization-regions takes no arguments in "
                                             "target file '" + fname + "'");
                optimization_regions.clear();
            }
            else if(key == "syntax")
            {
                size_t i = 0;
                while(i < args.size())
                {
                    auto e = args.find_first_of(" \t\r\n", i);
                    slist.push_back(sub(args, i, e));
                    i = args.find_first_not_of(" \t\r\n", e);
                }
            }
            else
                throw std::runtime_error("Bad key '" + key + "' in target file '" +
                                         fname + "'");
        }
    }
    if(keys == 1 && !included.empty())
        return included;
    auto name = fname.substr(fname.find_last_of("/\\") + 1);
    return name.substr(0, name.rfind('.'));
}

target::target() {}

void target::load(std::vector<std::string> target_path,
                  std::vector<std::string> syntax_path, std::string fname)
{
    // Read target file
    target_file f(target_path);
    name_ = f.read_file(fname);
    lib_name = f.lib_name;
    cfg_name = f.cfg_name;
    bin_extension = f.bin_ext;
    ca65_args_ = f.ca65_args;
    memtop_ = f.memtop;
    reserve_top_ = f.reserve_top;
    run_workspace_ = f.run_workspace;
    run_workspace_size_ = f.run_workspace_size;
    optimization_regions_ = f.optimization_regions;
    rom_nonzero_ = f.rom_nonzero;
    rom_start_ = f.rom_start;
    if(reserve_top_ > memtop_ + 1)
        throw std::runtime_error("reserve-top is larger than the memory ending at MEMTOP");
    // Process all syntax files:
    syntax::preproc pre;
    syntax::parse_state p;
    syntax::syntax_parser pf(p, s);
    for(auto &name : f.slist)
    {
        std::ifstream ifile;
        ifile.open(os::search_path(syntax_path, name));
        if(!ifile.is_open())
            throw std::runtime_error("can't open syntax file: '" + name + "'");
        auto data = pre.read_input(ifile);
        p.reset(data.c_str(), name);
        if(!pf.parse_file())
            throw std::runtime_error("error parsing syntax file: '" + name + "'");
    }
    // Optimize
    syntax_optimize(s, false, false);
}
