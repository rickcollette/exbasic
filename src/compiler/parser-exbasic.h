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

// parser-exbasic.h: exBASIC language features:
//                   FUNC with typed parameters, local variables and multiple
//                   results, COMMON / RUN and STATUS.

#pragma once

#include "codew.h"
#include <map>
#include <string>
#include <vector>

class parse;

// Returns the variable key used for a local variable (parameter, result or
// LOCAL) of a FUNC.  Keys start with a digit, so they can't collide with
// BASIC variable names.
std::string exb_local_key(const std::string &func, const std::string &name);

// Returns the variable key that a name refers to in the current context:
// the local variable if inside a FUNC that declares it, or the global name.
std::string exb_var_key(parse &s, const std::string &name);

// Resolves a declaration made with AS in the current FUNC or at global
// scope. Returns an empty string when the name is not explicitly typed.
std::string exb_typed_var_key(parse &s, const std::string &name);

// Pre-scan: registers a FUNC from its header line.  The parse object must
// be positioned just after the "FUNC" keyword.  "returns_value" tells if
// the body has a RETURN with a value, used for functions without named
// results.  Returns an error message, or an empty string.
std::string exb_register_func(parse &s, int line, bool returns_value);

// Pre-scan and statement parser for DECLARE NATIVE FUNC declarations.
std::string exb_register_native(parse &s, int line);

// Raises "gap" and "pages" to the memory needed by GRAPHICS and PMGRAPHICS
// in FUNCs that can execute them with a frame active.
void exb_screen_memory(parse &s, bool module_mode, unsigned &gap, unsigned &pages);

// Called after parsing: resolves the recursion save/restore markers in the
// code. Returns an error message, or an empty string.
std::string exb_finalize(parse &s, std::vector<codew> &code,
                         bool module_mode, bool optimize);

// Replaces the access to the variables in FUNC frames with offsets in the frame
void exb_lower_frames(parse &s, std::vector<codew> &code);

// Returns the assembly source for the COMMON variables table, or an empty
// string if not needed.
std::string exb_common_table(parse &s);

// Parsing actions
bool exb_E_FUNC_DEF(parse &s);
bool exb_E_FUNC_END(parse &s);
bool exb_E_FUNC_LOCAL(parse &s);
bool exb_E_IN_FUNC(parse &s);
bool exb_E_RET_INT(parse &s);
bool exb_E_RET_UWORD(parse &s);
bool exb_E_RET_LONG(parse &s);
bool exb_E_RET_STR(parse &s);
bool exb_E_RET_FP(parse &s);
bool exb_E_RET_VI(parse &s);
bool exb_E_RET_VU(parse &s);
bool exb_E_RET_VL(parse &s);
bool exb_E_RET_VS(parse &s);
bool exb_E_RET_VF(parse &s);
bool exb_E_FUNC_RETURN(parse &s);
bool exb_E_FCALL_I(parse &s);
bool exb_E_FCALL_U(parse &s);
bool exb_E_FCALL_L(parse &s);
bool exb_E_FCALL_S(parse &s);
bool exb_E_FCALL_F(parse &s);
bool exb_E_FCALL_STMT(parse &s);
bool exb_E_FCALL_MULTI(parse &s);
bool exb_E_ARG_INT(parse &s);
bool exb_E_ARG_UWORD(parse &s);
bool exb_E_ARG_LONG(parse &s);
bool exb_E_ARG_STR(parse &s);
bool exb_E_ARG_STR_REF(parse &s);
bool exb_E_ARG_STR_CONST(parse &s);
bool exb_E_ARG_BLOB_REF(parse &s);
bool exb_E_ARG_BLOB_CONST(parse &s);
bool exb_E_ARG_TEXT_REF(parse &s);
bool exb_E_ARG_TEXT_CONST(parse &s);
bool exb_E_ARG_FP(parse &s);
bool exb_E_ARG_NEXT(parse &s);
bool exb_E_ARG_BAD(parse &s);
bool exb_E_FCALL_END(parse &s);
bool exb_E_FUNC_UNKNOWN(parse &s);
bool exb_E_NATIVE_DECL(parse &s);
bool exb_E_NCALL_I(parse &s);
bool exb_E_NCALL_U(parse &s);
bool exb_E_NCALL_STMT(parse &s);
bool exb_E_NARG_INT(parse &s);
bool exb_E_NARG_UWORD(parse &s);
bool exb_E_NARG_NEXT(parse &s);
bool exb_E_NARG_BAD(parse &s);
bool exb_E_NCALL_END(parse &s);
bool exb_E_MULTI_TARGETS(parse &s);
bool exb_E_LOOP_EXIT(parse &s);
bool exb_E_EMPTY_STRING(parse &s);
bool exb_E_COMMON(parse &s);
bool exb_E_RUN_CALL(parse &s);
bool exb_E_CAT_SET(parse &s);
bool exb_E_CAT_ADD(parse &s);
bool exb_E_TEXT_STRING(parse &s);
bool exb_E_TEXT_TARGET(parse &s);
bool exb_E_TEXT_CHECK(parse &s);
bool exb_E_LONG_DECIMAL(parse &s);
bool exb_E_CAT_END(parse &s);
bool exb_E_TYPED_DIM(parse &s);
bool exb_E_TYPED_STRING_VAR(parse &s);
bool exb_E_TYPED_BLOB_VAR(parse &s);
bool exb_E_TYPED_TEXT_VAR(parse &s);
bool exb_E_TYPED_UWORD_VAR(parse &s);
bool exb_E_TYPED_LONG_VAR(parse &s);
bool exb_E_TYPED_FLOAT_VAR(parse &s);
bool exb_E_IS_LONG(parse &s);
bool exb_E_IS_UWORD(parse &s);
bool exb_E_LONG_OPERAND(parse &s);
bool exb_E_UWORD_OPERAND(parse &s);
bool exb_E_NEEDS_WORD(parse &s);
bool exb_E_NEEDS_UWORD(parse &s);
bool exb_E_FOR_LONG(parse &s);
bool exb_E_UWORD_LITERAL(parse &s);
bool exb_E_LONG_LITERAL(parse &s);
bool exb_E_BLOB_BGET(parse &s);
bool exb_E_BLOB_BPUT(parse &s);
bool exb_E_BOUNDED_ASSIGN_BEGIN(parse &s);
bool exb_E_BOUNDED_ASSIGN_END(parse &s);
bool exb_E_STRING_MUTABLE(parse &s);
bool exb_E_STRING_POINTER(parse &s);
bool exb_E_STRING_REF(parse &s);
