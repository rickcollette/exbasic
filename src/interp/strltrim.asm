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


; LTRIM$
; ------

        .import         set_str, ret_str, set_len, move_down
        .importzp       tmp1, tmp2, tmp3

str     = tmp1          ; pointer to the string
src     = tmp2          ; second string, or temporary
len     = tmp3          ; length of the string
cnt     = tmp3+1        ; count

        .segment        "RUNTIME"

; AX = string
.proc   EXE_STR_LTRIM
        jsr     set_str
        beq     done            ; Empty string
        ldy     #0
:       iny
        lda     (str), y
        cmp     #' '
        bne     found
        cpy     len
        bne     :-
        lda     #0              ; All spaces
        jmp     set_len
done:   jmp     ret_str
found:  sty     src             ; Keep len - Y + 1 characters from Y
        lda     len
        sec
        sbc     src
        sta     cnt
        inc     cnt
        jmp     move_down
.endproc

        .include "deftok.inc"
        deftoken "STR_LTRIM"

; vi:syntax=asm_ca65
