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


; LONG, 32-bit signed integers
; ----------------------------
;
; A LONG has its low word in AX and its high word in long_hi.  The expression
; stack has the low words, and two other arrays the high words at the same
; index.  All the operations wrap modulo 2^32.
;
; The routines nat_long_* are also called from machine code.

        .exportzp       long_hi, long_a, long_b
        .export         long_operands
        .import         stack_l, stack_h, long_stack_2, long_stack_3
        .importzp       sptr

        .zeropage
long_hi:        .res    2
long_a:         .res    4
long_b:         .res    4

        .segment        "RUNTIME"

; Stores the current value to long_b, and pops long_a from the stack
.proc   long_operands
        sta     long_b
        stx     long_b+1
        lda     long_hi
        sta     long_b+2
        lda     long_hi+1
        sta     long_b+3
        ldy     sptr
        inc     sptr
        lda     stack_l, y
        sta     long_a
        lda     stack_h, y
        sta     long_a+1
        lda     long_stack_2, y
        sta     long_a+2
        lda     long_stack_3, y
        sta     long_a+3
        rts
.endproc

; vi:syntax=asm_ca65
