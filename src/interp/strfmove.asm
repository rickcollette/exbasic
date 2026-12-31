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


; Move the end of a string to its start
; -------------------------------------

        .import         set_len
        .importzp       tmp1, tmp2, tmp3
        .export         move_down

str     = tmp1          ; pointer to the string
src     = tmp2          ; second string, or temporary
cnt     = tmp3+1        ; count

        .segment        "RUNTIME"

        ; Moves cnt characters from position Y to position 1, sets the length
        ; to cnt and returns the string
.proc   move_down
        ldx     cnt
        beq     done
        dey                     ; src = str + Y - 1
        tya
        clc
        adc     str
        sta     src
        lda     str+1
        adc     #0
        sta     src+1
        ldy     #1
loop:   lda     (src), y
        sta     (str), y
        iny
        dex
        bne     loop
done:   lda     cnt
        jmp     set_len
.endproc

; vi:syntax=asm_ca65
