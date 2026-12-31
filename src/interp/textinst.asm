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

; INSTR in a TEXT
; ---------------

        .import         pop_ax
        .importzp       tmp1, tmp2, tmp3, move_source, next_instruction

text    = tmp1          ; address of the character before the position - 1
search  = tmp2          ; string to search
last    = tmp3          ; last position to test
pos     = move_source   ; position

        .segment        "RUNTIME"

; Stack: text, search, AX = start.  Returns the position of "search" in the
; text from "start", or 0 if not found.
.proc   EXE_TEXT_INSTR
        cpx     #$80            ; A start below 1 is 1, as in the strings
        bcs     :+
        sta     pos
        stx     pos+1
        ora     pos+1
        bne     start
:       lda     #1
        sta     pos
        lda     #0
        sta     pos+1
start:  jsr     pop_ax
        sta     search
        stx     search+1
        jsr     pop_ax
        sta     text
        stx     text+1
        ; Last position = length - search length + 1
        ldy     #0
        clc
        lda     (text), y
        sbc     (search), y     ; C = 0, subtracts one more
        sta     last
        iny
        lda     (text), y
        sbc     #0
        sta     last+1
        bcc     check_same
        inc     last            ; + 2
        bne     :+
        inc     last+1
:       inc     last
        bne     set_text
        inc     last+1
        bne     set_text
check_same:                     ; The same length: only position 1
        inc     last
        bne     not_found
        inc     last+1
        bne     not_found
        inc     last
set_text:
        clc
        lda     text
        adc     pos
        sta     text
        lda     text+1
        adc     pos+1
        sta     text+1
next:   lda     last
        cmp     pos
        lda     last+1
        sbc     pos+1
        bcc     not_found
        ldy     #0
        lda     (search), y
        beq     found           ; An empty search is found at the start
        tax
cmp_ch: iny
        lda     (search), y
        cmp     (text), y
        bne     different
        dex
        bne     cmp_ch
found:  lda     pos
        ldx     pos+1
        jmp     next_instruction
different:
        inc     text
        bne     :+
        inc     text+1
:       inc     pos
        bne     next
        inc     pos+1
        bne     next
not_found:
        lda     #0
        tax
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "TEXT_INSTR"

; vi:syntax=asm_ca65
