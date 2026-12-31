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


; INSTR
; -----

        .import         clamp_pos, pop_ax, pop_str
        .importzp       tmp1, tmp2, tmp3, next_instruction

str     = tmp1          ; pointer to the string
src     = tmp2          ; second string, or temporary
len     = tmp3          ; length of the string
cnt     = tmp3+1        ; count

        .segment        "RUNTIME"

; Stack: string, search, AX = start.  Returns the position of "search" in
; "string" from "start", or 0 if not found.
.proc   EXE_STR_INSTR
        jsr     clamp_pos
        sta     cnt             ; Position to test (0 if > 255)
        jsr     pop_ax          ; Search string
        sta     src
        stx     src+1
        jsr     pop_str
        lda     cnt
        beq     not_found
        ; Last position: len - search length + 1, in len
        ldy     #0
        lda     len
        sec
        sbc     (src), y
        bcc     not_found       ; The search is longer than the string
        sta     len
        inc     len
        ; str = string + position - 1: (str),y is the character at
        ; position + y - 1
        lda     cnt
        sec
        sbc     #1
        clc
        adc     str
        sta     str
        bcc     pos
        inc     str+1
pos:    lda     len             ; Position after the last?
        cmp     cnt
        bcc     not_found
        ldy     #0
        lda     (src), y
        beq     found           ; An empty search is found at the start
        tax
        ldy     #1
cmp_ch: lda     (src), y
        cmp     (str), y
        bne     next
        iny
        dex
        bne     cmp_ch
found:  lda     cnt
        ldx     #0
        jmp     next_instruction
next:   inc     str
        bne     :+
        inc     str+1
:       inc     cnt
        bne     pos
not_found:
        lda     #0
        tax
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "STR_INSTR"

; vi:syntax=asm_ca65
