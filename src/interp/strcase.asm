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


; UCASE$ and LCASE$
; -----------------

        .import         set_str, ret_str
        .importzp       tmp1, tmp2, tmp3

str     = tmp1          ; pointer to the string
src     = tmp2          ; second string, or temporary
len     = tmp3          ; length of the string

        .segment        "RUNTIME"

; AX = string
.proc   EXE_STR_UCASE
        jsr     set_str
        lda     #'a'
        ldy     #'z'
        bne     change_case
.endproc

.proc   EXE_STR_LCASE
        jsr     set_str
        lda     #'A'
        ldy     #'Z'
.endproc        ; Fall through

        ; Flips bit 5 of the characters from A to Y
.proc   change_case
        sta     src             ; First letter
        sty     src+1           ; Last letter
        ldy     len
        beq     done
loop:   lda     (str), y
        cmp     src
        bcc     next
        cmp     src+1
        beq     :+
        bcs     next
:       eor     #$20
        sta     (str), y
next:   dey
        bne     loop
done:   jmp     ret_str
.endproc

        .include "deftok.inc"
        deftoken "STR_UCASE"
        deftoken "STR_LCASE"

; vi:syntax=asm_ca65
