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

; Modulo of a power of two, called from native code
; -------------------------------------------------

        .export         nat_modpow2
        .importzp       tmp1

        .segment        "RUNTIME"

        ; AX = AX MOD (Y + 1), Y = 2^n - 1.  The result has the sign of AX.
.proc   nat_modpow2
        sty     tmp1
        cpx     #$80
        bcs     negative
        and     tmp1
        ldx     #0
        rts

negative:
        eor     #$FF
        adc     #0              ; C = 1
        and     tmp1
        tax
        beq     zero
        eor     #$FF
        clc
        adc     #1
        ldx     #$FF
zero:   rts
.endproc

; vi:syntax=asm_ca65
