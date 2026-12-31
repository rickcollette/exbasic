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


; Loads LONG values
; -----------------

        .import         get_op_var
        .importzp       cptr, tmp1, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_NUM    ; Value from the program
        ldy     #3
        lda     (cptr), y
        sta     long_hi+1
        dey
        lda     (cptr), y
        sta     long_hi
        dey
        lda     (cptr), y
        tax
        dey
        lda     (cptr), y
        tay
        clc
        lda     cptr
        adc     #4
        sta     cptr
        bcc     :+
        inc     cptr+1
:       tya
        jmp     next_instruction
.endproc

.proc   EXE_LONG_LOAD   ; Value of a variable
        jsr     get_op_var
.endproc        ; Fall through

.proc   EXE_LONG_DPEEK  ; Value from the address in AX
        sta     tmp1
        stx     tmp1+1
        ldy     #3
        lda     (tmp1), y
        sta     long_hi+1
        dey
        lda     (tmp1), y
        sta     long_hi
        dey
        lda     (tmp1), y
        tax
        dey
        lda     (tmp1), y
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "LONG_NUM"
        deftoken "LONG_LOAD"
        deftoken "LONG_DPEEK"

; vi:syntax=asm_ca65
