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


; Multiplication of LONG
; ----------------------

        .export         nat_long_mul
        .import         long_operands, long_negate
        .importzp       tmp1, tmp2, long_hi, long_a, long_b, next_instruction

result  = tmp1          ; 4 bytes, tmp1 and tmp2
        .assert tmp2 = tmp1 + 2, ldwarning, "tmp1 and tmp2 must be together"

        .segment        "RUNTIME"

.proc   EXE_LONG_MUL
        jsr     nat_long_mul
        jmp     next_instruction
.endproc

; The loop ends when the remaining bits of long_b are 0, so make it the
; smaller of the operands, and positive.
.proc   nat_long_mul
        jsr     long_operands
        lda     long_b+3
        bpl     :+
        ldx     #long_a
        jsr     long_negate
        ldx     #long_b
        jsr     long_negate
:       ldx     #3
order:  lda     long_a, x
        cmp     long_b, x
        bcc     swap
        bne     sorted
        dex
        bpl     order
        bmi     sorted
swap:   ldx     #3
:       lda     long_a, x
        ldy     long_b, x
        sta     long_b, x
        sty     long_a, x
        dex
        bpl     :-

sorted: lda     #0
        sta     result
        sta     result+1
        sta     result+2
        sta     result+3
        beq     test

loop:   lsr     long_b+3
        ror     long_b+2
        ror     long_b+1
        ror     long_b
        bcc     no_add
        clc
        lda     result
        adc     long_a
        sta     result
        lda     result+1
        adc     long_a+1
        sta     result+1
        lda     result+2
        adc     long_a+2
        sta     result+2
        lda     result+3
        adc     long_a+3
        sta     result+3
no_add: asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
test:   lda     long_b
        ora     long_b+1
        ora     long_b+2
        ora     long_b+3
        bne     loop

        lda     result+2
        sta     long_hi
        lda     result+3
        sta     long_hi+1
        lda     result
        ldx     result+1
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_MUL"

; vi:syntax=asm_ca65
