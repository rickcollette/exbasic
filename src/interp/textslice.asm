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


; Part of a TEXT
; --------------

        .import         text_source, text_store, stack_l, stack_h
        .importzp       tmp1, tmp2, tmp3, sptr, move_source

        .bss
text_start:     .res    2
text_count:     .res    2

        .segment        "RUNTIME"

; TEXT variable at SADDR = TEXT[start, count].  The TEXT and the start are in the
; stack, AX is the count.
.proc   EXE_TEXT_SLICE
        sta     text_count
        stx     text_count+1
        lda     stack_l, y
        sta     text_start
        lda     stack_h, y
        sta     text_start+1
        lda     stack_l+1, y
        ldx     stack_h+1, y
        inc     sptr
        inc     sptr
        jsr     text_source
        ; tmp3 = characters from the start, 0 if it is after the end
        lda     tmp1
        sec
        sbc     text_start
        sta     tmp3
        lda     tmp1+1
        sbc     text_start+1
        sta     tmp3+1
        bcs     :+
        lda     #0
        sta     tmp3
        sta     tmp3+1
:       ; Limit to the count and to the capacity
        lda     text_count
        ldx     text_count+1
        jsr     limit
        lda     tmp2
        ldx     tmp2+1
        jsr     limit
        clc
        lda     move_source
        adc     text_start
        sta     move_source
        lda     move_source+1
        adc     text_start+1
        sta     move_source+1
        jmp     text_store

        ; tmp3 = min(tmp3, AX)
limit:  cmp     tmp3
        tay
        txa
        sbc     tmp3+1
        bcs     :+
        sty     tmp3
        stx     tmp3+1
:       rts
.endproc

        .include "deftok.inc"
        deftoken "TEXT_SLICE"

; vi:syntax=asm_ca65
