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


; TEXT concatenation
; ------------------

        .import         text_source, text_source_str, text_bytes
        .importzp       tmp1, tmp2, tmp3, move_dest

        .segment        "RUNTIME"

.proc   EXE_TEXT_CAT            ; TEXT variable at SADDR =+ TEXT in AX
        jsr     text_source
append: ; tmp3 = free characters in the destination
        ldy     #0
        lda     tmp2
        sec
        sbc     (move_dest), y
        sta     tmp3
        iny
        lda     tmp2+1
        sbc     (move_dest), y
        sta     tmp3+1
        ; Copy min(source length, free)
        lda     tmp1
        cmp     tmp3
        lda     tmp1+1
        sbc     tmp3+1
        bcs     :+
        lda     tmp1
        sta     tmp3
        lda     tmp1+1
        sta     tmp3+1
:       ; Add to the length, keep the old one in AX
        ldy     #0
        lda     (move_dest), y
        pha
        clc
        adc     tmp3
        sta     (move_dest), y
        iny
        lda     (move_dest), y
        tax
        adc     tmp3+1
        sta     (move_dest), y
        ; Destination = length address + 2 + old length
        pla
        sec
        adc     #1
        bcc     :+
        inx
        clc
:       adc     move_dest
        sta     move_dest
        txa
        adc     move_dest+1
        sta     move_dest+1
        jmp     text_bytes
.endproc

.proc   EXE_TEXT_CAT_STR        ; TEXT variable at SADDR =+ STRING in AX
        jsr     text_source_str
        jmp     EXE_TEXT_CAT::append
.endproc

        .include "deftok.inc"
        deftoken "TEXT_CAT"
        deftoken "TEXT_CAT_STR"

; vi:syntax=asm_ca65
