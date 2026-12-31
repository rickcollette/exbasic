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

; SGN of LONG
; -----------

        .importzp       tmp1, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_SGN    ; AX = -1, 0 or 1
        ldy     long_hi+1
        bmi     negative
        stx     tmp1
        ora     tmp1
        ora     long_hi
        ora     long_hi+1
        beq     :+
        lda     #1
:       ldx     #0
        jmp     next_instruction
negative:
        lda     #$FF
        tax
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "LONG_SGN"

; vi:syntax=asm_ca65
