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


; Prints a LONG
; -------------

        .import         putc, long_negate
        .importzp       tmp1, tmp2, tmp3, long_hi, long_a, next_instruction

digits  = tmp1          ; 5 bytes, BCD
        .assert tmp2 = tmp1 + 2 .and tmp3 = tmp1 + 4, ldwarning, "tmp1 to tmp3 must be together"

        .segment        "RUNTIME"

; Converts to BCD, each bit doubles the digits and adds the bit
.proc   EXE_PRINT_LONG
        sta     long_a
        stx     long_a+1
        lda     long_hi
        sta     long_a+2
        lda     long_hi+1
        sta     long_a+3
        bpl     :+
        lda     #'-'
        jsr     putc
        ldx     #long_a
        jsr     long_negate
:
        lda     #0
        ldx     #4
:       sta     digits, x
        dex
        bpl     :-
        ; Skip the high bytes that are 0
        ldy     #32
skip:   lda     long_a+3
        bne     convert
        ldx     long_a+2
        stx     long_a+3
        ldx     long_a+1
        stx     long_a+2
        ldx     long_a
        stx     long_a+1
        sta     long_a
        tya
        sec
        sbc     #8
        tay
        bne     skip
        beq     print

convert:sed
loop:   asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        ldx     #$FB            ; -5, keeps the carry in the loop
:       lda     <(digits-$FB), x
        adc     <(digits-$FB), x
        sta     <(digits-$FB), x
        inx
        bne     :-
        dey
        bne     loop
        cld

        ; Print from the last byte, without the zeros at the left
print:  ldx     #4
:       lda     digits, x
        bne     first
        dex
        bne     :-
        lda     digits
first:  cmp     #$10
        bcs     two
        bcc     one
next:   lda     digits, x
two:    pha
        lsr
        lsr
        lsr
        lsr
        jsr     digit
        pla
one:    and     #$0F
        jsr     digit
        dex
        bpl     next
        jmp     next_instruction

digit:  ora     #'0'
        stx     long_a
        jsr     putc
        ldx     long_a
        rts
.endproc

        .include "deftok.inc"
        deftoken "PRINT_LONG"

; vi:syntax=asm_ca65
