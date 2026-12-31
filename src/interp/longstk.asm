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


; Pushes and pops LONG values
; ---------------------------

        .export         nat_long_push, nat_long_pop
        .import         stack_l, stack_h, long_stack_2, long_stack_3, pushAXsp
        .importzp       sptr, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_PUSH
        jsr     nat_long_push
        jmp     next_instruction
.endproc

.proc   nat_long_push
        jsr     pushAXsp
        lda     long_hi
        sta     long_stack_2-1, y
        lda     long_hi+1
        sta     long_stack_3-1, y
        rts
.endproc

.proc   EXE_LONG_POP
        jsr     nat_long_pop
        jmp     next_instruction
.endproc

.proc   nat_long_pop
        ldy     sptr
        inc     sptr
        lda     long_stack_2, y
        sta     long_hi
        lda     long_stack_3, y
        sta     long_hi+1
        lda     stack_l, y
        ldx     stack_h, y
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_PUSH"
        deftoken "LONG_POP"

; vi:syntax=asm_ca65
