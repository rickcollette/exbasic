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


; Block-GET and Block-PUT
; -----------------------

        .export         IOCOUNT
        .import         stack_l, stack_h, IOCHN_16, next_ins_incsp_2
        .importzp       sptr, IOERROR, next_instruction

        .include "atari.inc"

        .segment        "RUNTIME"

.proc   EXE_BPUT
        clc
        .byte   $B0     ; BCS not taken, skips next SEC
.endproc        ; Fall through
.proc   EXE_BGET
        sec

        ; A length of 0 transfers nothing (CIO would transfer one byte)
        tay
        bne     go
        txa
        bne     go
        lda     #1
        sta     IOERROR
        lda     #0
        sta     IOCOUNT
        sta     IOCOUNT+1
        jmp     next_ins_incsp_2
go:     tya
        ldy     sptr
        pha                     ; Length
        txa
        pha

        lda     stack_h, y      ; Address H
        pha

        lda     stack_l, y      ; Address L
        pha

        lda     stack_l+1,y     ; I/O channel

        ldy     #GETCHR         ; Command
        bcs     bget
        ldy     #PUTCHR
bget:

        jsr     IOCHN_16

        ; Set the IOCB address and length, then call CIO here so its returned
        ; transfer length can be exposed before advancing the interpreter.
        pla
        sta     ICBAL, x
        pla
        sta     ICBAH, x
        pla
        sta     ICBLH, x
        pla
        sta     ICBLL, x
        tya
        sta     ICCOM, x
        jsr     CIOV
        sty     IOERROR
        lda     ICBLL, x
        sta     IOCOUNT
        lda     ICBLH, x
        sta     IOCOUNT+1
        inc     sptr
        inc     sptr
        jmp     next_instruction
.endproc

        .bss
IOCOUNT:
        .res    2

        .include "deftok.inc"
        deftoken "BPUT"
        deftoken "BGET"

; vi:syntax=asm_ca65
