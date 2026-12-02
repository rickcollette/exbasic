;
; exBASIC - BASIC compiler for the Atari 8-bit computers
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
;

; VAR_ADD_VAR: AX = VAR1 + VAR2, same as "VAR_LOAD v1" + "ADD_VAR v2"
; --------------------------------------------------------------------

        .import         get_op_var
        .importzp       next_instruction
        .importzp       cptr, tmp1, tmp2, tmp3

        .segment        "RUNTIME"

.proc   EXE_VAR_ADD_VAR
        ; Get both relocatable variable addresses.
        jsr     get_op_var
        sta     tmp1
        stx     tmp1+1
        jsr     get_op_var
        sta     tmp2
        stx     tmp2+1

        ; AX = VAR1 + VAR2
        ldy     #0
        clc
        lda     (tmp1), y
        adc     (tmp2), y
        sta     tmp3
        iny
        lda     (tmp1), y
        adc     (tmp2), y
        tax
        lda     tmp3
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "VAR_ADD_VAR"

; vi:syntax=asm_ca65
