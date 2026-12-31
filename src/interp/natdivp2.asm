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

; Signed division by a power of two, used by the DIV_POW2 instruction and by
; native code
; --------------------------------------------------------------------------

        .export         nat_divpow2
        .import         neg_AX
        .importzp       tmp1

        .segment        "RUNTIME"

; AX = AX / 2^Y, signed, see EXE_DIV_POW2
.proc   nat_divpow2
        cpx     #$80
        bcc     pos
        jsr     neg_AX
        jsr     pos
        jmp     neg_AX

pos:    cpy     #8
        bcc     shift
        ; The high byte is the result / 256
        stx     tmp1
        tya
        sbc     #8              ; C = 1
        tay
        lda     tmp1
        ldx     #0
        cpy     #0
        beq     done
byte:   lsr
        dey
        bne     byte
done:   rts

shift:  stx     tmp1
loop:   lsr     tmp1
        ror
        dey
        bne     loop
        ldx     tmp1
        rts
.endproc

; vi:syntax=asm_ca65
