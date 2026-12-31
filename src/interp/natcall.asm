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

; Call of a FUNC, from native code
; --------------------------------

        .export         nat_call
        .import         err_stack, CALL_STACK_MIN
        .importzp       tmp1

        .segment        "RUNTIME"

        ; Used as "JSR nat_call / JMP function".  Pushes the address after the
        ; JMP, in the order used by the CALL instruction, and does the JMP.
.proc   nat_call
        pla
        clc
        adc     #1
        sta     tmp1
        pla
        adc     #0
        sta     tmp1+1
        lda     tmp1
        adc     #3              ; C = 0
        pha
        lda     tmp1+1
        adc     #0
        pha
        tsx
        cpx     #<CALL_STACK_MIN
        bcc     overflow
        jmp     (tmp1)
overflow:
        jmp     err_stack
.endproc

; vi:syntax=asm_ca65
