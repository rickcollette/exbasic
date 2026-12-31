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

; INPUT of LONG and UWORD variables
; ---------------------------------

        .import         get_str_eol, long_negate
        .importzp       long_a, long_b, tmp1, saddr, IOERROR, next_instruction

        .include        "target.inc"

        .segment        "RUNTIME"

; Convert the string in AX and store the value in the address in SADDR.  On an
; invalid number the variable is not changed and ERR() is 18, as in VAL_DPOKE.
.proc   EXE_VAL_UWORD
        jsr     read_long
        bcs     error
        lda     long_a+2        ; From 0 to 65535
        ora     long_a+3
        bne     error
        ldx     #1
        bne     store
.endproc

.proc   EXE_VAL_LONG
        jsr     read_long
        bcs     error
        ldx     #3
.endproc        ; Fall through

.proc   store                   ; Stores X+1 bytes
        ldy     #0
:       lda     long_a, y
        sta     (saddr), y
        iny
        dex
        bpl     :-
        ldy     #1
        .byte   $2C             ; BIT abs, skips the LDY
::error:
        ldy     #18
        sty     IOERROR
        jmp     next_instruction
.endproc

; Reads the number to long_a, C = 1 on error
.proc   read_long
SKBLANK = $DBA1
        jsr     get_str_eol
        jsr     SKBLANK
        ldx     #3
        lda     #0
:       sta     long_a, x
        dex
        bpl     :-
        lda     (INBUFF), y
        cmp     #'-'
        php                     ; Z = 1 if negative
        beq     sign
        cmp     #'+'
        bne     :+
sign:   iny
:       sty     tmp1            ; To check that there is a digit
loop:   lda     (INBUFF), y
        eor     #'0'
        cmp     #10
        bcs     end
        pha
        iny
        ; long_a = long_a * 10 + digit
        jsr     double
        bcs     big
        ldx     #3
:       lda     long_a, x
        sta     long_b, x
        dex
        bpl     :-
        jsr     double
        bcs     big
        jsr     double
        bcs     big
        ldx     #$FC            ; Keeps the carry in the loop
:       lda     <(long_a-$FC), x
        adc     <(long_b-$FC), x
        sta     <(long_a-$FC), x
        inx
        bne     :-
        bcs     big
        pla
        adc     long_a          ; C = 0
        sta     long_a
        bcc     loop
        ldx     #$FD
:       inc     <(long_a+1-$FD), x
        bne     loop
        inx
        bne     :-
        pha                     ; More than 32 bits
big:    pla
error:  plp
        sec
        rts

end:    cpy     tmp1
        beq     error           ; No digits
        plp
        bne     positive
        lda     long_a
        ora     long_a+1
        ora     long_a+2
        ora     long_a+3
        beq     ok
        ldx     #long_a
        jsr     long_negate
        lda     long_a+3
        eor     #$80            ; Must be negative now
        asl
        rts
positive:
        lda     long_a+3
        asl
        rts
ok:     clc
        rts

double: asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        rts
.endproc

        .include "deftok.inc"
        deftoken "VAL_UWORD"
        deftoken "VAL_LONG"

; vi:syntax=asm_ca65
