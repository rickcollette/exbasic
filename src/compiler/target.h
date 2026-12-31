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

// target.h: read target definitions
#pragma once
#include "synt-sm-list.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace syntax
{
class sm_list;
}

// Reads a 16-bit number, returns false if not valid
bool parse_address(const std::string &text, uint32_t &result);

class target
{
  public:
    struct optimization_region
    {
        std::string name;
        std::vector<std::string> segments;
    };

  private:
    syntax::sm_list s;
    std::string name_;
    std::string lib_name;
    std::string cfg_name;
    std::string bin_extension;
    std::vector<std::string> ca65_args_;
    uint32_t memtop_ = 0xBC1F;
    uint32_t reserve_top_ = 0;
    uint32_t run_workspace_ = 0x0600;
    uint32_t run_workspace_size_ = 0x0100;
    std::vector<optimization_region> optimization_regions_;
    uint32_t rom_nonzero_ = 0, rom_start_ = 0;

  public:
    target();
    void load(std::vector<std::string> target_folder,
              std::vector<std::string> syntax_folder, std::string fname);
    const syntax::sm_list &sl() const { return s; }
    std::string name() const { return name_; }
    std::string lib() const { return lib_name; }
    std::string cfg() const { return cfg_name; }
    std::string bin_ext() const { return bin_extension; }
    const std::vector<std::string> &ca65_args() const { return ca65_args_; }
    uint32_t memtop() const { return memtop_; }
    uint32_t reserve_top() const { return reserve_top_; }
    uint32_t run_workspace() const { return run_workspace_; }
    uint32_t run_workspace_size() const { return run_workspace_size_; }
    // Offset in the image of a byte that can't be 0, or 0 if there is none
    uint32_t rom_nonzero() const { return rom_nonzero_ - rom_start_; }
    const std::vector<optimization_region> &optimization_regions() const
    {
        return optimization_regions_;
    }
};
