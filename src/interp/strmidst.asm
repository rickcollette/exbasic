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


; MID$ statement
; --------------

        .import         clamp_count, clamp_pos, pop_ax, pop_str
        .importzp       tmp1, tmp2, tmp3, next_instruction

str     = tmp1          ; pointer to the string
src     = tmp2          ; second string, or temporary
len     = tmp3          ; length of the string
cnt     = tmp3+1        ; count

        .segment        "RUNTIME"

; Stack: string, start, count, AX = new text.  Replaces characters of the string
; without changing its length.
.proc   EXE_STR_MIDSET
        sta     src             ; New text
        stx     src+1
        jsr     pop_ax          ; Count
        jsr     clamp_count
        sta     cnt
        jsr     pop_ax          ; Start
        jsr     clamp_pos
        pha
        jsr     pop_str
        pla
        beq     done            ; Start > 255
        cmp     len
        beq     :+
        bcs     done            ; Start after the end
:       ; Available: len - start + 1
        tax
        eor     #$FF
        sec
        adc     len
        clc
        adc     #1
        cmp     cnt
        bcs     :+
        sta     cnt
:       ldy     #0              ; Length of the text
        lda     (src), y
        cmp     cnt
        bcs     :+
        sta     cnt
:       ; str = string + start - 1, so the copy is (src),y to (str),y
        dex
        txa
        clc
        adc     str
        sta     str
        bcc     :+
        inc     str+1
:       ldy     cnt
        beq     done
copy:   lda     (src), y
        sta     (str), y
        dey
        bne     copy
done:   jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "STR_MIDSET"

; vi:syntax=asm_ca65
