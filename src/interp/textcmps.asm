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

; Compares TEXT and STRING
; ------------------------

        .import         stack_l, stack_h, pushXX_set0
        .importzp       tmp1, tmp2, tmp3, sptr

        .segment        "RUNTIME"

; One operand is in the stack and the other in AX.  The result is always the
; one of TEXT compared with STRING, as in TEXT_CMP.
.proc   EXE_STR_CMP_TEXT        ; STRING in the stack, TEXT in AX
        sta     tmp2
        stx     tmp2+1
        lda     stack_l, y
        sta     tmp1
        lda     stack_h, y
        jmp     text_string
.endproc

.proc   EXE_TEXT_CMP_STR        ; TEXT in the stack, STRING in AX
        sta     tmp1
        lda     stack_l, y
        sta     tmp2
        lda     stack_h, y
        sta     tmp2+1
        txa
.endproc        ; Fall through

.proc   text_string
        sta     tmp1+1
        inc     sptr
        ; tmp3 = shorter length, X = result if the characters are equal
        ldy     #0
        lda     (tmp1), y
        sta     tmp3
        tya
        tax
        iny
        lda     (tmp2), y
        bne     longer
        dey
        lda     (tmp2), y
        cmp     tmp3
        beq     equal
        bcs     longer
        sta     tmp3
        dex
        .byte   $24             ; BIT zp, skips the INX
longer: inx
equal:  ; The characters start at +2 in TEXT, and at +1 in STRING
        inc     tmp2
        bne     :+
        inc     tmp2+1
:       ldy     #0
loop:   cpy     tmp3
        beq     done
        iny
        lda     (tmp2), y
        cmp     (tmp1), y
        beq     loop
        ldx     #1
        bcs     done
        ldx     #$FF
done:   jmp     pushXX_set0
.endproc

        .include "deftok.inc"
        deftoken "TEXT_CMP_STR"
        deftoken "STR_CMP_TEXT"

; vi:syntax=asm_ca65
