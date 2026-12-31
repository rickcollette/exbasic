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


; Division of LONG
; ----------------

        .export         nat_long_div, nat_long_mod
        .import         long_operands, long_negate, err_div0
        .importzp       tmp1, tmp2, tmp3, long_hi, long_a, long_b, next_instruction

rest    = tmp1          ; 4 bytes, tmp1 and tmp2
sign_r  = tmp3          ; signs of the rest and of the quotient, in bit 7
sign_q  = tmp3+1
        .assert tmp2 = tmp1 + 2, ldwarning, "tmp1 and tmp2 must be together"

        .segment        "RUNTIME"

.proc   EXE_LONG_DIV
        jsr     nat_long_div
        jmp     next_instruction
.endproc

.proc   EXE_LONG_MOD
        jsr     nat_long_mod
        jmp     next_instruction
.endproc

.proc   nat_long_div
        jsr     divide
        ldx     #long_a
        ldy     sign_q
        bpl     result
negate: jsr     long_negate     ; Keeps X
result: lda     2, x
        sta     long_hi
        lda     3, x
        sta     long_hi+1
        ldy     1, x
        lda     0, x
        sty     long_b
        ldx     long_b
        rts
.endproc

.proc   nat_long_mod
        jsr     divide
        ldx     #rest
        ldy     sign_r
        bpl     nat_long_div::result
        bmi     nat_long_div::negate
.endproc

; long_a = |long_a| / |long_b|, rest = |long_a| MOD |long_b|
.proc   divide
        jsr     long_operands
        lda     long_a+3
        sta     sign_r
        eor     long_b+3
        sta     sign_q
        ldx     #long_a
        lda     long_a+3
        bpl     :+
        jsr     long_negate
:       ldx     #long_b
        lda     long_b+3
        bpl     :+
        jsr     long_negate
:
        ldx     #0
        stx     rest
        stx     rest+1
        stx     rest+2
        stx     rest+3
        ; Skip the high bytes that are 0
        ldy     #4
skip:   lda     long_a+3
        bne     start
        ldx     long_a+2
        stx     long_a+3
        ldx     long_a+1
        stx     long_a+2
        ldx     long_a
        stx     long_a+1
        sta     long_a
        dey
        bne     skip

start:  lda     long_b+1
        ora     long_b+2
        ora     long_b+3
        bne     long_divisor
        cmp     long_b
        bne     :+
        jmp     err_div0
:       tya
        beq     done
        asl
        asl
        asl
        tay
        ; Divisor of one byte
        lda     #0
short:  asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        rol
        bcs     :+
        cmp     long_b
        bcc     no_sub
:       sbc     long_b
        inc     long_a
no_sub: dey
        bne     short
        sta     rest
done:   rts

long_divisor:
        tya
        beq     done
        asl
        asl
        asl
        tay
loop:   asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        rol     rest
        rol     rest+1
        rol     rest+2
        rol     rest+3
        ldx     #3
:       lda     rest, x
        cmp     long_b, x
        bcc     next
        bne     subtract
        dex
        bpl     :-
subtract:
        ; C = 1 here
        lda     rest
        sbc     long_b
        sta     rest
        lda     rest+1
        sbc     long_b+1
        sta     rest+1
        lda     rest+2
        sbc     long_b+2
        sta     rest+2
        lda     rest+3
        sbc     long_b+3
        sta     rest+3
        inc     long_a
next:   dey
        bne     loop
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_DIV"
        deftoken "LONG_MOD"

; vi:syntax=asm_ca65
