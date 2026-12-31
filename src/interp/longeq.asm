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


; Compares LONG for equality
; --------------------------

        .export         nat_long_eq, nat_long_neq
        .import         stack_l, stack_h, long_stack_2, long_stack_3
        .importzp       sptr, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_EQ
        jsr     nat_long_eq
        jmp     next_instruction
.endproc

.proc   EXE_LONG_NEQ
        jsr     nat_long_neq
        jmp     next_instruction
.endproc

.proc   nat_long_neq
        jsr     nat_long_eq
        eor     #1
        rts
.endproc

.proc   nat_long_eq
        ldy     sptr
        inc     sptr
        cmp     stack_l, y
        bne     no
        txa
        ldx     #0
        cmp     stack_h, y
        bne     no
        lda     long_hi
        cmp     long_stack_2, y
        bne     no
        lda     long_hi+1
        cmp     long_stack_3, y
        bne     no
        lda     #1
        rts
no:     lda     #0
        tax
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_EQ"
        deftoken "LONG_NEQ"

; vi:syntax=asm_ca65
