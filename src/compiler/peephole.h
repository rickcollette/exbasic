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

// peephole.h: Peephole optimizer

#pragma once

#include "codew.h"
#include <functional>
#include <set>
#include <string>
#include <vector>

// Optimizes the code. If "extended" is true, also replaces common sequences
// with the extended (faster, combined) instructions.  "lower_frames" replaces
// the variables in the frames, called after the rules that work on variables.
void do_peephole(std::vector<codew> &code, bool extended,
                 const std::set<std::string> &entry_labels = {},
                 const std::function<void(std::vector<codew> &)> &lower_frames = {});

// Replaces "X$ = X$ + A$" with an append in place, returns true if changed.
bool optimize_appends(std::vector<codew> &code);
