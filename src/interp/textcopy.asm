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


; TEXT assignment
; ---------------
;
; A TEXT variable has the address of a 16-bit length, followed by the
; characters.  The 16-bit capacity is stored before the length.

        .importzp       tmp1, tmp2, tmp3, saddr, next_instruction
        .importzp       move_source, move_dest
        .export         text_source, text_source_str, text_store, text_bytes

        .segment        "RUNTIME"

; Prepares an assignment to the TEXT variable at SADDR.  AX is the source, TEXT
; or STRING.  Returns:
;   tmp1        source length
;   tmp2        capacity of the destination
;   move_source first character of the source
;   move_dest   length of the destination
.proc   text_source
        jsr     get_text_pointers
        lda     (move_source), y        ; Y = 1
        sta     tmp1+1
        dey
        lda     (move_source), y
        sta     tmp1
        lda     #2
        bne     skip_length
.endproc

.proc   text_source_str
        jsr     get_text_pointers
        dey
        sty     tmp1+1
        lda     (move_source), y
        sta     tmp1
        lda     #1
.endproc        ; Fall through

.proc   skip_length
        clc
        adc     move_source
        sta     move_source
        bcc     :+
        inc     move_source+1
:       rts
.endproc

; Returns Y = 1
.proc   get_text_pointers
        sta     move_source
        stx     move_source+1
        ldy     #1
        lda     (saddr), y
        sta     move_dest+1
        tax
        dey
        lda     (saddr), y
        sta     move_dest
        ; The capacity is before the length
        sec
        sbc     #2
        sta     tmp1
        bcs     :+
        dex
:       stx     tmp1+1
        lda     (tmp1), y
        sta     tmp2
        iny
        lda     (tmp1), y
        sta     tmp2+1
        rts
.endproc

.proc   EXE_TEXT_COPY           ; TEXT variable at SADDR = TEXT in AX
        jsr     text_source
copy:   ; Copy up to the capacity
        ldx     tmp1
        ldy     tmp1+1
        cpx     tmp2
        tya
        sbc     tmp2+1
        bcc     :+
        ldx     tmp2
        ldy     tmp2+1
:       stx     tmp3
        sty     tmp3+1
.endproc        ; Fall through

; Stores the length tmp3 to move_dest and copies tmp3 characters
.proc   text_store
        ldy     #0
        lda     tmp3
        sta     (move_dest), y
        iny
        lda     tmp3+1
        sta     (move_dest), y
        lda     #2
        clc
        adc     move_dest
        sta     move_dest
        bcc     :+
        inc     move_dest+1
:
.endproc        ; Fall through

; Copies tmp3 characters from move_source to move_dest
.proc   text_bytes
        ldy     #0
        ldx     tmp3+1
        beq     tail
page:   lda     (move_source), y
        sta     (move_dest), y
        iny
        bne     page
        inc     move_source+1
        inc     move_dest+1
        dex
        bne     page
tail:   cpy     tmp3
        beq     done
        lda     (move_source), y
        sta     (move_dest), y
        iny
        bne     tail
done:   jmp     next_instruction
.endproc

.proc   EXE_TEXT_COPY_STR       ; TEXT variable at SADDR = STRING in AX
        jsr     text_source_str
        jmp     EXE_TEXT_COPY::copy
.endproc

        .include "deftok.inc"
        deftoken "TEXT_COPY"
        deftoken "TEXT_COPY_STR"

; vi:syntax=asm_ca65
