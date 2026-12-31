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


; Subtraction and negation of LONG
; --------------------------------

        .export         nat_long_sub, nat_long_neg
        .import         stack_l, stack_h, long_stack_2, long_stack_3
        .importzp       sptr, tmp1, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_SUB
        jsr     nat_long_sub
        jmp     next_instruction
.endproc

.proc   EXE_LONG_NEG
        jsr     nat_long_neg
        jmp     next_instruction
.endproc

.proc   nat_long_sub    ; AX = stack - AX
        ldy     sptr
        inc     sptr
        sta     tmp1
        stx     tmp1+1
        sec
        lda     stack_l, y
        sbc     tmp1
        sta     tmp1
        lda     stack_h, y
        sbc     tmp1+1
        tax
        lda     long_stack_2, y
        sbc     long_hi
        sta     long_hi
        lda     long_stack_3, y
        sbc     long_hi+1
        sta     long_hi+1
        lda     tmp1
        rts
.endproc

.proc   nat_long_neg    ; AX = -AX
        clc
        eor     #$FF
        adc     #1
        sta     tmp1
        txa
        eor     #$FF
        adc     #0
        tax
        lda     long_hi
        eor     #$FF
        adc     #0
        sta     long_hi
        lda     long_hi+1
        eor     #$FF
        adc     #0
        sta     long_hi+1
        lda     tmp1
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_SUB"
        deftoken "LONG_NEG"

; vi:syntax=asm_ca65
