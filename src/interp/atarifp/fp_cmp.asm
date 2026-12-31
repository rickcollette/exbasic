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


; Floating Point comparison
; -------------------------

        .import         pop_fr0, pushXX_set0
        .import         fpstk_0, fpstk_1
        .importzp       fptr, FPSTK_SIZE

        .include "atari.inc"

        .segment        "RUNTIME"

        ; Compare two FP numbers in stack, store 0, a negative or a positive
        ; value in integer stack.
        ; This is equivalent to SGN(A - B) and push a 0, but can't overflow:
        ; the numbers are normalized, so with the same sign the bytes have the
        ; order of the magnitudes.
.proc   EXE_FP_CMP      ; A in the stack, B in FR0
        ldy     fptr
        inc     fptr
        lda     fpstk_0, y
        eor     FR0
        bmi     signs

        ldx     #0
loop:   lda     fpstk_0, y
        cmp     FR0, x
        bne     diff
        tya             ; Next byte, C = 1 here
        adc     #FPSTK_SIZE-1
        tay
        inx
        cpx     #6
        bne     loop
equal:  ldx     #0
        beq     xit

        ; Magnitude of A is greater if C = 1, the reverse if negative
diff:   ror
        eor     FR0
        eor     #$80
        jmp     set

        ; Different signs, the result is the sign of A.  Zero can have any sign
signs:  lda     fpstk_1, y
        ora     FR0+1
        beq     equal
        lda     fpstk_0, y
set:    ora     #1
        tax
xit:    jsr     pop_fr0 ; Keeps X
        jmp     pushXX_set0
.endproc

        .include "deftok.inc"
        deftoken "FP_CMP"

; vi:syntax=asm_ca65
