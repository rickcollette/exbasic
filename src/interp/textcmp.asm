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


; TEXT comparison
; ---------------

        .import         stack_l, stack_h, pushXX_set0
        .importzp       tmp1, tmp2, tmp3, sptr

        .segment        "RUNTIME"

; Compares the TEXT in the stack with the one in AX: the characters up to the
; shorter length, and then the lengths.  The result is the same as in CMP_STR.
.proc   EXE_TEXT_CMP
        sta     tmp1            ; Right
        stx     tmp1+1
        lda     stack_l, y      ; Left
        sta     tmp2
        lda     stack_h, y
        sta     tmp2+1
        inc     sptr
        ; X = result if the characters are equal, tmp3 = shorter length
        ldx     #0
        ldy     #1
        lda     (tmp2), y
        cmp     (tmp1), y
        bne     :+
        dey
        lda     (tmp2), y
        cmp     (tmp1), y
        beq     right_len
:       inx
        bcs     right_len
        ldx     #$FF
        ldy     #1
        lda     (tmp2), y
        sta     tmp3+1
        dey
        lda     (tmp2), y
        jmp     set_len
right_len:
        ldy     #1
        lda     (tmp1), y
        sta     tmp3+1
        dey
        lda     (tmp1), y
set_len:sta     tmp3
        ; The characters are after the length
        ldy     #2
loop:   lda     tmp3
        bne     :+
        lda     tmp3+1
        beq     done
        dec     tmp3+1
:       dec     tmp3
        lda     (tmp2), y
        cmp     (tmp1), y
        bne     different
        iny
        bne     loop
        inc     tmp1+1
        inc     tmp2+1
        bne     loop
different:
        ldx     #1
        bcs     done
        ldx     #$FF
done:   jmp     pushXX_set0
.endproc

        .include "deftok.inc"
        deftoken "TEXT_CMP"

; vi:syntax=asm_ca65
