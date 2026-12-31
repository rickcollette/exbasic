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


; LONG to Floating Point
; ----------------------

        .import         push_fr0, long_digits
        .importzp       tmp1, next_instruction

        .include "atari.inc"

        .segment        "RUNTIME"

; The 10 digits of a LONG are the 5 bytes of the mantissa, so it is exact
.proc   EXE_FP_FROM_LONG
        pha
        jsr     push_fr0        ; Keeps X
        pla
        jsr     long_digits
        php                     ; C = 1 if negative
        ldx     #0
        ldy     #4
:       lda     tmp1, y
        sta     FR0+1, x
        inx
        dey
        bpl     :-
        ; Removes the zeros at the left
        ldy     #$44            ; Exponent with the 10 digits
normal: lda     FR0+1
        bne     ok
        ldx     #$FC
:       lda     <(FR0+2-$FC), x
        sta     <(FR0+1-$FC), x
        inx
        bne     :-
        stx     FR0+5
        dey
        cpy     #$3F
        bne     normal
        ldy     #0              ; It is 0
ok:     tya
        asl
        plp
        ror
        sta     FR0
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "FP_FROM_LONG"

; vi:syntax=asm_ca65
