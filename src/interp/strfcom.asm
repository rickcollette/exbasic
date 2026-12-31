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


; Common code of the string functions
; -----------------------------------
;
; The compiler first copies the string argument to a hidden string variable (as
; with "+"), so the functions change that copy in place and return it.
;
; Positions start at 1, counts below 0 are 0 and above 255 are 255.

        .export         clamp_count, clamp_pos, pop_ax, pop_str, set_str
        .export         ret_str, set_len
        .import         stack_l, stack_h
        .importzp       sptr, tmp1, tmp3, next_instruction

str     = tmp1          ; pointer to the string
len     = tmp3          ; length of the string

        .segment        "RUNTIME"

        ; Converts AX to a count from 0 to 255 in A
.proc   clamp_count
        cpx     #0
        beq     ok
        bmi     zero
        lda     #255
        rts
zero:   lda     #0
ok:     rts
.endproc

        ; Converts AX to a position from 1 to 255 in A, 0 if bigger
.proc   clamp_pos
        cpx     #0
        bmi     one
        bne     big
        cmp     #0
        bne     ok
one:    lda     #1
ok:     rts
big:    lda     #0
        rts
.endproc

        ; Pops a value from the stack into AX
.proc   pop_ax
        ldy     sptr
        lda     stack_l, y
        ldx     stack_h, y
        inc     sptr
        rts
.endproc

        ; Pops a string pointer from the stack into str, and its length
.proc   pop_str
        jsr     pop_ax
.endproc        ; Fall through
.proc   set_str         ; AX = string
        sta     str
        stx     str+1
        ldy     #0
        lda     (str), y
        sta     len
        rts
.endproc

        ; Sets the length of the string to A and returns it
.proc   set_len
        ldy     #0
        sta     (str), y
.endproc        ; Fall through

        ; Returns str in AX
.proc   ret_str
        lda     str
        ldx     str+1
        jmp     next_instruction
.endproc

; vi:syntax=asm_ca65
