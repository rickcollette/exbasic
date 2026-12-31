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


; Converts words to LONG
; ----------------------

        .importzp       long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_ZERO
        lda     #0
        tax
.endproc        ; Fall through

EXE_LONG_TO_WORD:       ; The low word is already in AX
EXE_LONG_FROM_UWORD:
        ldy     #0
        beq     store

EXE_LONG_FROM_WORD:
        ldy     #0
        cpx     #$80
        bcc     store
        dey
store:  sty     long_hi
        sty     long_hi+1
        jmp     next_instruction

        .include "deftok.inc"
        deftoken "LONG_ZERO"
        deftoken "LONG_FROM_WORD"
        deftoken "LONG_FROM_UWORD"
        deftoken "LONG_TO_WORD"

; vi:syntax=asm_ca65
