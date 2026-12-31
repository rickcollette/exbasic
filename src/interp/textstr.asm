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


; Conversion of TEXT to a string
; ------------------------------

        .import         get_pointers
        .importzp       move_source, move_dest, move_loop, string_capacity
        .importzp       next_instruction

        .segment        "RUNTIME"

; The destination is the string variable selected by SADDR, the value is cut to
; its capacity.
.proc   EXE_TEXT_TO_STRING
        jsr     get_pointers
        ldy     #1
        lda     (move_source), y
        bne     use_capacity           ; source length >= 256
        dey
        lda     (move_source), y
        cmp     string_capacity
        bcc     length_ready
use_capacity:
        lda     string_capacity
length_ready:
        ldy     #0
        sta     (move_dest), y
        tay
        beq     text_to_string_done
        ; move_loop copies offsets Y..1. TEXT data starts at source+2, so
        ; source+1 gives its first byte offset 1 just like a Pascal string.
        inc     move_source
        bne     :+
        inc     move_source+1
:       jsr     move_loop
text_to_string_done:
        lda     move_dest
        ldx     move_dest+1
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "TEXT_TO_STRING"

; vi:syntax=asm_ca65
