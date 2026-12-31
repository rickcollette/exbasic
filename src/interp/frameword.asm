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

; Reads a word from the code
; --------------------------

        .export         frame_word
        .importzp       cptr, tmp1

        .segment        "RUNTIME"

.proc   frame_word      ; tmp1 = word operand.  Returns C = 0
        ldy     #0
        lda     (cptr), y
        sta     tmp1
        iny
        lda     (cptr), y
        sta     tmp1+1
        clc
        lda     cptr
        adc     #2
        sta     cptr
        bcc     :+
        inc     cptr+1
        clc
:       rts
.endproc

; vi:syntax=asm_ca65
