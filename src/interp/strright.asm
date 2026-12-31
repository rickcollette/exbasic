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


; RIGHT$
; ------

        .import         clamp_count, pop_str, ret_str, move_down
        .importzp       tmp3

len     = tmp3          ; length of the string
cnt     = tmp3+1        ; count

        .segment        "RUNTIME"

; Stack: string, AX = count
.proc   EXE_STR_RIGHT
        jsr     clamp_count
        pha
        jsr     pop_str
        pla
        cmp     len
        bcs     all
        sta     cnt
        lda     len             ; First character: len - cnt + 1
        sec
        sbc     cnt
        tay
        iny
        jmp     move_down
all:    jmp     ret_str
.endproc

        .include "deftok.inc"
        deftoken "STR_RIGHT"

; vi:syntax=asm_ca65
