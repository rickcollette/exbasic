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

; Converts a LONG to a string
; ---------------------------

        .import         long_digits, line_buf
        .importzp       tmp1, next_instruction

        .segment        "RUNTIME"

; The string is in the line buffer, as in INT_STR
.proc   EXE_LONG_STR
        jsr     long_digits
        ldy     #0
        bcc     :+
        lda     #'-'
        sta     line_buf, y
        iny
:       ; From the last byte, without the zeros at the left
        ldx     #4
:       lda     tmp1, x
        bne     first
        dex
        bne     :-
        lda     tmp1
first:  cmp     #$10
        bcs     two
        bcc     one
next:   lda     tmp1, x
two:    pha
        lsr
        lsr
        lsr
        lsr
        jsr     digit
        pla
one:    and     #$0F
        jsr     digit
        dex
        bpl     next
        sty     line_buf - 1
        lda     #<(line_buf - 1)
        ldx     #>(line_buf - 1)
        jmp     next_instruction

digit:  ora     #'0'
        sta     line_buf, y
        iny
        rts
.endproc

        .include "deftok.inc"
        deftoken "LONG_STR"

; vi:syntax=asm_ca65
