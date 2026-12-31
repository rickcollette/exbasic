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

; FOR/NEXT with a UWORD variable
; ------------------------------

        .import         stack_l, stack_h, pushAX
        .importzp       next_instruction, sptr, tmp3

        .segment        "RUNTIME"

        ; In stack, as in FOR:
        ;      sptr     = step
        ;      sptr+1   = limit
        ;      sptr+2   = var_address
        ; Returns 0 to run the body, 1 at the end of the loop.
.proc   EXE_UFOR
        jsr     pushAX
        jsr     get_var
        bne     compare         ; X is not 0
.endproc

.proc   EXE_UFOR_NEXT
        jsr     get_var
        clc
        lda     stack_l, x
        adc     (tmp3), y
        sta     (tmp3), y
        iny
        lda     stack_h, x
        adc     (tmp3), y
        sta     (tmp3), y
        dey
        ; The loop ends if the variable goes over 65535 or below 0
        lda     stack_h, x
        bmi     :+
        bcs     loop_end
        bcc     compare
:       bcc     loop_end
.endproc        ; Fall through

        ; Compares the variable and the limit, Y = 0
.proc   compare
        lda     stack_h, x
        bmi     down
        lda     stack_l+1, x
        cmp     (tmp3), y
        iny
        lda     stack_h+1, x
        sbc     (tmp3), y
        jmp     test
down:   lda     (tmp3), y
        cmp     stack_l+1, x
        iny
        lda     (tmp3), y
        sbc     stack_h+1, x
test:   bcc     loop_end
        lda     #0
        tax
        jmp     next_instruction
.endproc

.proc   loop_end
        lda     #1
        ldx     #0
        jmp     next_instruction
.endproc

        ; Returns X = sptr, Y = 0 and the address in tmp3
.proc   get_var
        ldx     sptr
        lda     stack_l+2, x
        sta     tmp3
        lda     stack_h+2, x
        sta     tmp3+1
        ldy     #0
        txa
        rts
.endproc

        .include "deftok.inc"
        deftoken "UFOR"
        deftoken "UFOR_NEXT"

; vi:syntax=asm_ca65
