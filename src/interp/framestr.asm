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

; Prepares a string of the frame of the FUNC
; ------------------------------------------

        .import         frame_word, inc_cptr_1
        .importzp       cptr, frame_ptr, tmp1

        .segment        "RUNTIME"

        ; Operands: offset (word) and capacity (byte).  The string is the
        ; address of the length, that follows the capacity.
.proc   EXE_FRAME_STRING
        jsr     frame_word
        ; C = 0
        lda     tmp1
        adc     frame_ptr
        sta     tmp1
        lda     tmp1+1
        adc     frame_ptr+1
        sta     tmp1+1
        ldy     #0
        lda     (cptr), y
        ldy     #2
        sta     (tmp1), y       ; Capacity
        iny
        lda     #0
        sta     (tmp1), y       ; Length
        tay
        clc
        lda     tmp1
        adc     #3
        sta     (tmp1), y
        iny
        lda     tmp1+1
        adc     #0
        sta     (tmp1), y
        jmp     inc_cptr_1
.endproc

        .include "deftok.inc"
        deftoken "FRAME_STRING"

; vi:syntax=asm_ca65
