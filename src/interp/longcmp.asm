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


; Compares LONG
; -------------

        .export         nat_long_lt, nat_long_gt
        .import         stack_l, stack_h, long_stack_2, long_stack_3
        .importzp       sptr, tmp1, long_hi, next_instruction

        .segment        "RUNTIME"

.proc   EXE_LONG_LT
        jsr     nat_long_lt
        jmp     next_instruction
.endproc

.proc   EXE_LONG_GT
        jsr     nat_long_gt
        jmp     next_instruction
.endproc

.proc   nat_long_lt     ; stack < AX
        ldy     sptr
        inc     sptr
        sta     tmp1
        stx     tmp1+1
        lda     stack_l, y
        cmp     tmp1
        lda     stack_h, y
        sbc     tmp1+1
        lda     long_stack_2, y
        sbc     long_hi
        lda     long_stack_3, y
        sbc     long_hi+1
.endproc        ; Fall through

        ; Returns the sign of the subtraction
.proc   signed_less
        bvc     :+
        eor     #$80
:       asl
        lda     #0
        tax
        rol
        rts
.endproc

.proc   nat_long_gt     ; AX < stack
        ldy     sptr
        inc     sptr
        cmp     stack_l, y
        txa
        sbc     stack_h, y
        lda     long_hi
        sbc     long_stack_2, y
        lda     long_hi+1
        sbc     long_stack_3, y
        jmp     signed_less
.endproc

        .include "deftok.inc"
        deftoken "LONG_LT"
        deftoken "LONG_GT"

; vi:syntax=asm_ca65
