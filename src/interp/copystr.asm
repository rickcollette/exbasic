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


; String copy (assign) and concatenate
; ------------------------------------

        .import         alloc_array
        .importzp       next_instruction, tmp1, saddr
        .importzp       move_source, move_dest, move_loop
        .export         get_pointers
        .exportzp       string_capacity

        .zeropage
string_capacity:
        .res    1

        .segment        "RUNTIME"

; Store source and destination pointers, allocating destination string if needed.
; Returns Y=0
.proc   get_pointers
        ; Store source pointer
        sta     move_source
        stx     move_source+1
        ; Get destination pointer - allocate if 0
        ldy     #1
        lda     (saddr), y
        beq     alloc

        sta     move_dest+1
        dey
        lda     (saddr), y
        sta     move_dest
        ; Managed strings keep their capacity in the byte immediately before
        ; the length byte addressed by the variable.
        lda     move_dest
        bne     :+
        dec     move_dest+1
:       dec     move_dest
        lda     (move_dest), y
        sta     string_capacity
        inc     move_dest
        bne     :+
        inc     move_dest+1
:       ldy     #0
        rts

alloc:
        ; Allocate capacity + length + 255 data bytes.  Legacy implicit
        ; strings retain their 255-byte capacity.
        lda     #1
        ldx     #1
        jsr     alloc_array
        ldy     #0
        lda     #255
        sta     (move_dest), y
        sta     string_capacity
        inc     move_dest
        bne     :+
        inc     move_dest+1
:       lda     move_dest
        sta     (saddr), y
        iny
        lda     move_dest+1
        sta     (saddr), y
        dey
        rts
.endproc

; Copy one string to another, allocating the destination if necessary
.proc   EXE_COPY_STR    ; AX: source string   (SP): destination *variable* address
        jsr     get_pointers

        ; Copy length
        lda     (move_source), y
        cmp     string_capacity
        bcc     :+
        lda     string_capacity
:
        sta     (move_dest), y
        tay
        beq     xit

        ; Copy data
cloop:  jsr     move_loop
xit:    jmp     next_instruction
.endproc

; Concatenate the source string to the end of the destination string
.proc   EXE_CAT_STR    ; AX: source string   (SP): destination *variable* address
        jsr     get_pointers

        lda     (move_dest), y  ; Destination length
        sta     tmp1

        ; Copy at most the remaining capacity.
        lda     string_capacity
        sec
        sbc     tmp1
        cmp     (move_source), y
        bcc     :+
        lda     (move_source), y
:       clc
        adc     tmp1
        sta     (move_dest), y  ; Store new length

        ; Get ending source position into Y
        sec
        sbc     tmp1
        beq     EXE_COPY_STR::xit       ; No bytes to copy
        tay

        ; Fix destination pointer and jump to copy loop
        lda     tmp1
        clc
        adc     move_dest
        sta     move_dest
        bcc     EXE_COPY_STR::cloop
        inc     move_dest+1
        bcs     EXE_COPY_STR::cloop
.endproc

        .include "deftok.inc"
        deftoken "COPY_STR"
        deftoken "CAT_STR"

; vi:syntax=asm_ca65
