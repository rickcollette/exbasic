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


; String comparisons
; ------------------

        .import         stack_l, stack_h, pushXX_set0
        .importzp       tmp1, tmp2, tmp3, sptr

        .segment        "RUNTIME"

.proc   EXE_CMP_STR     ; Compare string in (AX) with (SP), store 0, 1 or -1 in stack,
                        ; then load 0 to perform an integer comparison
        sta     tmp1
        stx     tmp1+1

        lda     stack_l, y
        sta     tmp2
        ldx     stack_h, y
        stx     tmp2+1

        ; X is the return value
        ldx     #1

        ; Get smaller lengths
        ldy     #0
        lda     (tmp1), y
        cmp     (tmp2), y
        beq     l1_equal
        bcc     l1_shorter
        dex             ; S1 larger, return 1 if characters equal
        lda     (tmp2), y
l1_equal:
        dex
l1_shorter:
        sta     tmp3

        ; Compare each byte
next_char:
        cpy     tmp3
        beq     xit

        iny
        lda     (tmp1), y
        cmp     (tmp2), y
        beq     next_char

        ldx     #$01
        bcc     xit

        ldx     #$FF    ; Returns < 0

xit:
        inc     sptr
        jmp     pushXX_set0
.endproc

; TEXT comparison. TEXT values have 16-bit lengths, so compare bytes up to
; the shorter length and then compare lengths. As with CMP_STR, the left
; operand is on the expression stack and AX holds the right operand.
.proc   EXE_TEXT_CMP
        sta     tmp1                   ; right pointer
        stx     tmp1+1
        lda     stack_l, y             ; left pointer
        sta     tmp2
        lda     stack_h, y
        sta     tmp2+1
        ldy     #0
        lda     (tmp2), y
        sta     text_left_len
        lda     (tmp1), y
        sta     text_right_len
        iny
        lda     (tmp2), y
        sta     text_left_len+1
        lda     (tmp1), y
        sta     text_right_len+1
        ; count = min(left length, right length)
        lda     text_left_len
        cmp     text_right_len
        lda     text_left_len+1
        sbc     text_right_len+1
        bcc     left_shorter
        lda     text_right_len
        sta     text_compare_count
        lda     text_right_len+1
        bcs     count_ready
left_shorter:
        lda     text_left_len
        sta     text_compare_count
        lda     text_left_len+1
count_ready:
        sta     text_compare_count+1
        clc
        lda     tmp1
        adc     #2
        sta     tmp1
        bcc     :+
        inc     tmp1+1
:       clc
        lda     tmp2
        adc     #2
        sta     tmp2
        bcc     :+
        inc     tmp2+1
:       lda     text_compare_count
        ora     text_compare_count+1
        beq     lengths
bytes:  ldy     #0
        lda     (tmp2), y              ; left byte
        cmp     (tmp1), y              ; right byte
        bne     different
        inc     tmp1
        bne     :+
        inc     tmp1+1
:       inc     tmp2
        bne     :+
        inc     tmp2+1
:       lda     text_compare_count
        bne     :+
        dec     text_compare_count+1
:       dec     text_compare_count
        lda     text_compare_count
        ora     text_compare_count+1
        bne     bytes
lengths:
        lda     text_left_len+1
        cmp     text_right_len+1
        bne     different
        lda     text_left_len
        cmp     text_right_len
        beq     equal
different:
        ldx     #$FF                    ; left < right
        bcc     finish
        ldx     #1                     ; left > right
        bcs     finish
equal:  ldx     #0
finish: inc     sptr                    ; discard left pointer
        jmp     pushXX_set0
.endproc

        .include "deftok.inc"
        deftoken "CMP_STR"
        deftoken "TEXT_CMP"

        .data
text_left_len:       .word 0
text_right_len:      .word 0
text_compare_count:  .word 0

; vi:syntax=asm_ca65
