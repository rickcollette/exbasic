;
; exBASIC - BASIC compiler for the Atari 8-bit computers
; Copyright (C) 2017-2025 Daniel Serpell
;
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation, either version 2 of the License, or
; (at your option) any later version.
;
; This program is distributed in the hope that it will be useful,
; but WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
; GNU General Public License for more details.
;
; You should have received a copy of the GNU General Public License along
; with this program.  If not, see <http://www.gnu.org/licenses/>
;
; In addition to the permissions in the GNU General Public License, the
; authors give you unlimited permission to link the compiled version of
; this file into combinations with other programs, and to distribute those
; combinations without any restriction coming from the use of this file.
; (The General Public License restrictions do apply in other respects; for
; example, they cover modification of the file, and distribution when not
; linked into a combine executable.)

; Location of the expression stacks, from $480 to $57D
; ----------------------------------------------------
;
; The OS uses the memory before $480 (cassette buffer) and the floating point
; ROM uses the memory from $57E (LBPR1 and LBUFF).

; Integer stack: low and high bytes.  The entry 0 is never used, see pushAX.
STACK_SIZE      = 64
stack_start     = $480
stack_top       = stack_start + 2 * STACK_SIZE

; Floating point stack: 6 bytes for each entry
FP_STACK_SIZE   = 16
fp_stack_start  = stack_top

; High words of the LONG stack, used with the same index as the integer stack.
; It uses the same memory as the floating point stack in the programs without
; floating point.
long_stack_start = stack_top - 1

        .assert fp_stack_start + 6 * FP_STACK_SIZE <= $57E, error, "FP stack too big"
        .assert long_stack_start + 2 * STACK_SIZE - 1 <= $57E, error, "LONG stack too big"

; vi:syntax=asm_ca65
