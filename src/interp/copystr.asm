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

        .import         alloc_array, stack_l, stack_h
        .importzp       array_ptr, tmp1, tmp2, tmp3, saddr, sptr, next_instruction
        .importzp       move_source, move_dest, move_loop

        .segment        "RUNTIME"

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

; Resolve a statically allocated TEXT destination. TEXT variables point at a
; 16-bit length word; the 16-bit capacity is stored immediately before it.
; AX is the source pointer. Returns source in move_source, destination length
; pointer in move_dest and capacity in tmp2.
.proc   get_text_pointers
        sta     move_source
        stx     move_source+1
        ldy     #0
        lda     (saddr), y
        sta     move_dest
        iny
        lda     (saddr), y
        sta     move_dest+1
        lda     move_dest
        sec
        sbc     #2
        sta     tmp1
        lda     move_dest+1
        sbc     #0
        sta     tmp1+1
        ldy     #0
        lda     (tmp1), y
        sta     tmp2
        iny
        lda     (tmp1), y
        sta     tmp2+1
        rts
.endproc

; Copy tmp3 bytes from move_source to move_dest. Both pointers already address
; the first data byte and are advanced by the routine.
.proc   copy_text_bytes
        lda     tmp3
        ora     tmp3+1
        beq     done
loop:   ldy     #0
        lda     (move_source), y
        sta     (move_dest), y
        inc     move_source
        bne     :+
        inc     move_source+1
:       inc     move_dest
        bne     :+
        inc     move_dest+1
:       lda     tmp3
        bne     :+
        dec     tmp3+1
:       dec     tmp3
        lda     tmp3
        ora     tmp3+1
        bne     loop
done:   jmp     next_instruction
.endproc

; Common final half of TEXT assignment. tmp1 is the source length and tmp2 is
; destination capacity. The shorter value becomes the destination length.
.proc   text_copy_length
        lda     tmp1
        cmp     tmp2
        lda     tmp1+1
        sbc     tmp2+1
        bcc     source_fits
        lda     tmp2
        sta     tmp3
        lda     tmp2+1
        bcs     store
source_fits:
        lda     tmp1
        sta     tmp3
        lda     tmp1+1
store:  sta     tmp3+1
        ldy     #0
        lda     tmp3
        sta     (move_dest), y
        iny
        lda     tmp3+1
        sta     (move_dest), y
        clc
        lda     move_dest
        adc     #2
        sta     move_dest
        bcc     :+
        inc     move_dest+1
:       jmp     copy_text_bytes
.endproc

; Assign one TEXT value to another. Runtime values are truncated to the
; destination's declared capacity.
.proc   EXE_TEXT_COPY
        jsr     get_text_pointers
        ldy     #0
        lda     (move_source), y
        sta     tmp1
        iny
        lda     (move_source), y
        sta     tmp1+1
        clc
        lda     move_source
        adc     #2
        sta     move_source
        bcc     :+
        inc     move_source+1
:       jmp     text_copy_length
.endproc

; Implicit STRING-to-TEXT widening. AX addresses an 8-bit Pascal string.
.proc   EXE_TEXT_COPY_STR
        jsr     get_text_pointers
        ldy     #0
        lda     (move_source), y
        sta     tmp1
        lda     #0
        sta     tmp1+1
        inc     move_source
        bne     :+
        inc     move_source+1
:       jmp     text_copy_length
.endproc

; Common concatenation half. tmp1 is the source length, tmp2 the destination
; capacity, and move_source already addresses the first source byte.
.proc   text_cat_length
        ; tmp3 = remaining destination capacity
        ldy     #0
        lda     (move_dest), y
        sta     text_old_length
        iny
        lda     (move_dest), y
        sta     text_old_length+1
        lda     tmp2
        sec
        sbc     text_old_length
        sta     tmp3
        lda     tmp2+1
        sbc     text_old_length+1
        sta     tmp3+1
        ; Copy min(source length, remaining capacity).
        lda     tmp1
        cmp     tmp3
        lda     tmp1+1
        sbc     tmp3+1
        bcs     :+
        lda     tmp1
        sta     tmp3
        lda     tmp1+1
        sta     tmp3+1
:       ; Store old length + copied count.
        clc
        lda     text_old_length
        adc     tmp3
        ldy     #0
        sta     (move_dest), y
        lda     text_old_length+1
        adc     tmp3+1
        iny
        sta     (move_dest), y
        ; Destination data pointer plus old length.
        clc
        lda     move_dest
        adc     #2
        sta     move_dest
        bcc     :+
        inc     move_dest+1
:       clc
        lda     move_dest
        adc     text_old_length
        sta     move_dest
        lda     move_dest+1
        adc     text_old_length+1
        sta     move_dest+1
        jmp     copy_text_bytes
.endproc

.proc   EXE_TEXT_CAT
        jsr     get_text_pointers
        ldy     #0
        lda     (move_source), y
        sta     tmp1
        iny
        lda     (move_source), y
        sta     tmp1+1
        clc
        lda     move_source
        adc     #2
        sta     move_source
        bcc     :+
        inc     move_source+1
:       jmp     text_cat_length
.endproc

.proc   EXE_TEXT_CAT_STR
        jsr     get_text_pointers
        ldy     #0
        lda     (move_source), y
        sta     tmp1
        lda     #0
        sta     tmp1+1
        inc     move_source
        bne     :+
        inc     move_source+1
:       jmp     text_cat_length
.endproc

; Slice a TEXT value into the destination selected by saddr. The source pointer
; and start index are on the expression stack; AX is the requested length.
.proc   EXE_TEXT_SLICE
        sta     text_slice_request
        stx     text_slice_request+1
        ldy     sptr
        lda     stack_l, y
        sta     text_slice_start
        lda     stack_h, y
        sta     text_slice_start+1
        lda     stack_l+1, y
        ldx     stack_h+1, y
        inc     sptr
        inc     sptr
        jsr     get_text_pointers
        ldy     #0
        lda     (move_source), y
        sta     text_source_length
        iny
        lda     (move_source), y
        sta     text_source_length+1
        lda     text_slice_start
        cmp     text_source_length
        lda     text_slice_start+1
        sbc     text_source_length+1
        bcs     empty_slice
        lda     text_source_length
        sec
        sbc     text_slice_start
        sta     tmp3
        lda     text_source_length+1
        sbc     text_slice_start+1
        sta     tmp3+1
        lda     text_slice_request
        cmp     tmp3
        lda     text_slice_request+1
        sbc     tmp3+1
        bcs     :+
        lda     text_slice_request
        sta     tmp3
        lda     text_slice_request+1
        sta     tmp3+1
:       lda     tmp3
        cmp     tmp2
        lda     tmp3+1
        sbc     tmp2+1
        bcc     count_ready
        lda     tmp2
        sta     tmp3
        lda     tmp2+1
        sta     tmp3+1
count_ready:
        clc
        lda     move_source
        adc     #2
        sta     move_source
        bcc     :+
        inc     move_source+1
:       clc
        lda     move_source
        adc     text_slice_start
        sta     move_source
        lda     move_source+1
        adc     text_slice_start+1
        sta     move_source+1
        jmp     store_slice_length
empty_slice:
        lda     #0
        sta     tmp3
        sta     tmp3+1
store_slice_length:
        ldy     #0
        lda     tmp3
        sta     (move_dest), y
        iny
        lda     tmp3+1
        sta     (move_dest), y
        clc
        lda     move_dest
        adc     #2
        sta     move_dest
        bcc     :+
        inc     move_dest+1
:       jmp     copy_text_bytes
.endproc

; Explicit TEXT-to-STRING narrowing. The destination is the string variable
; selected by saddr; its actual capacity (legacy 255 or bounded) is honored.
.proc   EXE_TEXT_TO_STRING
        jsr     get_pointers
        ldy     #1
        lda     (move_source), y
        bne     use_capacity           ; source length >= 256
        dey
        lda     (move_source), y
        cmp     string_capacity
        bcc     length_ready
use_capacity:
        lda     string_capacity
length_ready:
        ldy     #0
        sta     (move_dest), y
        tay
        beq     text_to_string_done
        ; move_loop copies offsets Y..1. TEXT data starts at source+2, so
        ; source+1 gives its first byte offset 1 just like a Pascal string.
        inc     move_source
        bne     :+
        inc     move_source+1
:       jsr     move_loop
text_to_string_done:
        lda     move_dest
        ldx     move_dest+1
        jmp     next_instruction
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
        deftoken "TEXT_COPY"
        deftoken "TEXT_COPY_STR"
        deftoken "TEXT_CAT"
        deftoken "TEXT_CAT_STR"
        deftoken "TEXT_SLICE"
        deftoken "TEXT_TO_STRING"

        .data
text_old_length:
        .word   0
text_slice_request: .word 0
text_slice_start:   .word 0
text_source_length: .word 0

; vi:syntax=asm_ca65
