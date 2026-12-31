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


; Print TEXT
; ----------

        .import         putc
        .importzp       tmp1, tmp2, next_instruction
        .importzp       PRINT_COLOR

        .segment        "RUNTIME"

; Print TEXT in AX: a 16-bit length followed by the characters.
.proc   EXE_PRINT_TEXT
        sta     tmp1
        stx     tmp1+1
        ldy     #1
        lda     (tmp1), y
        sta     tmp2+1          ; Complete pages
        dey
        lda     (tmp1), y
        sta     tmp2            ; Characters in the last page
        lda     #2              ; Skip the length
        bne     advance

page:   ; Prints 256 characters
        jsr     print
        dec     tmp2+1
        inc     tmp1+1
next:   ldy     #0
        lda     tmp2+1
        bne     page
        cpy     tmp2
        beq     done
last:   jsr     char
        cpy     tmp2
        bne     last
done:   jmp     next_instruction

advance:
        clc
        adc     tmp1
        sta     tmp1
        bcc     next
        inc     tmp1+1
        bcs     next

print:  jsr     char
        bne     print
        rts
char:   lda     (tmp1), y
        eor     PRINT_COLOR
        jsr     putc
        iny
        rts
.endproc

        .include "deftok.inc"
        deftoken "PRINT_TEXT"

; vi:syntax=asm_ca65
