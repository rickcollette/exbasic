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


; Declared STRING(n), TEXT(n) and BLOB(n) variables
; -------------------------------------------------
;
; The buffers are part of the variables, so they are not stored in the
; program file and are cleared at start and by CLR.  The BUFINIT segment has
; the address and the capacity of each one, also of the ones in the modules:
;       .word   buffer, capacity
; In a STRING the high byte of the capacity is the initial length, 0.

; The table ends with the 0 of this file, the library is linked last.

        .export         INIT_BUFFERS, CLEAR_BUFFERS
        .import         clear_data, __BUFINIT_LOAD__
        .importzp       tmp1, tmp2

        .segment        "BUFINIT"
        .word   0

        .segment        "RUNTIME"

CLEAR_BUFFERS:                  ; CLR
        jsr     clear_data
.proc   INIT_BUFFERS
        lda     #<__BUFINIT_LOAD__
        sta     tmp1
        lda     #>__BUFINIT_LOAD__
        sta     tmp1+1
loop:   ldy     #1
        lda     (tmp1), y
        beq     end
        sta     tmp2+1
        dey
        lda     (tmp1), y
        sta     tmp2
        ldy     #3
        lda     (tmp1), y
        ldy     #1
        sta     (tmp2), y
        iny
        lda     (tmp1), y
        ldy     #0
        sta     (tmp2), y
        lda     tmp1
        clc
        adc     #4
        sta     tmp1
        bcc     loop
        inc     tmp1+1
        bne     loop
end:    rts
.endproc

; vi:syntax=asm_ca65
