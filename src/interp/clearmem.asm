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


; Clear Memory
; ------------

        .export         start_memory, set_memtop, os_memtop, frame_top
        .export         clear_data, alloc_array, mem_set, mem_set_0
        .import         err_nomem
        .export         CLEAR_DATA
        .exportzp       saved_cpu_stack, heap_top, frame_ptr

        .import         __HEAPA_RUN__, __HEAPA_SIZE__, EXB_FREE
        .import         __EXB_MEMTOP__, __EXB_RESERVE_TOP__
        .importzp       tmp1, array_ptr, move_dest

        .include        "target.inc"


        ; Allocation size
alloc_size=     tmp1

        ; Uppercase to export as exBASIC symbol
CLEAR_DATA = clear_data

        ; ZP location to save the old CPU stack
        .zeropage
saved_cpu_stack:
        .res    1
        ; Page where the memory for arrays ends, if lower than MEMTOP, or 0:
        ; set by PMGRAPHICS to protect the P/M graphics area.
heap_top:
        .res    1
        ; FUNC frames grow down from frame_top to frame_ptr, over the heap.
        ; No frame is active when both are the same.
frame_ptr:
        .res    2

        .bss
frame_top:
        .res    2
        ; MEMTOP as set by the OS, restored at exit
os_memtop:
        .res    2

        ; The variables, also of the modules: cleared at start and by CLR
        .segment        "HEAPA": absolute

;----------------------------------------------------------
; Following routines are part of the runtime
        .segment        "RUNTIME"

        ; Takes the MEMTOP set by the OS, at start and after opening the
        ; screen, and lowers it to the limit of the program: all the users of
        ; MEMTOP (FRE, arrays, frames, P/M graphics and RUN) see the same
        ; memory.  MEMTOP is an exclusive limit, __EXB_MEMTOP__ is the last
        ; address.  Returns the limit in A (low) and Y (high).
.proc   set_memtop
configured_top = __EXB_MEMTOP__ + 1
        ldx     MEMTOP
        stx     os_memtop
        ldy     MEMTOP+1
        sty     os_memtop+1
        cpx     #<configured_top
        tya
        sbc     #>configured_top
        bcc     lower
        ldx     #<configured_top
        ldy     #>configured_top
lower:  txa
        sec
        sbc     #<__EXB_RESERVE_TOP__
        sta     MEMTOP
        tax
        tya
        sbc     #>__EXB_RESERVE_TOP__
        sta     MEMTOP+1
        tay
        txa
        rts
.endproc

        ; Prepares the memory at the start of the program
start_memory:
        jsr     set_memtop
        sta     frame_ptr
        sta     frame_top
        sty     frame_ptr+1
        sty     frame_top+1
        ; Fall through

        ; Clears all the variables and frees the arrays and strings.  Active
        ; frames are kept, so CLR can be used in a FUNC.
.proc   clear_data
        ; Clear the variables, "allocating" them: EXB_FREE is at the end
        lda     #<__HEAPA_RUN__
        sta     array_ptr
        lda     #>__HEAPA_RUN__
        sta     array_ptr+1
        lda     #<(EXB_FREE - __HEAPA_RUN__)
        ldx     #>(EXB_FREE - __HEAPA_RUN__)
        ; Fall through
.endproc

        ; Allocate space for a new array AX = SIZE
        ; Returns: pointer to allocated memory in MOVE_DEST
        ;          size of allocated memory in ALLOC_SIZE
        ;          X=0 and Y=0
.proc alloc_array

        sta     alloc_size
        stx     alloc_size + 1

        lda     array_ptr
        sta     move_dest
        clc
        adc     alloc_size
        sta     array_ptr

        lda     array_ptr+1
        sta     move_dest+1
        adc     alloc_size+1
        sta     array_ptr+1
        bcs     nomem

        ; Must end below MEMTOP, the same rule as the check at load
        lda     array_ptr
        cmp     MEMTOP
        lda     array_ptr+1
        sbc     MEMTOP+1
        bcs     nomem

        ; and below the FUNC frames and the P/M graphics area
        lda     frame_ptr
        cmp     array_ptr
        lda     frame_ptr+1
        sbc     array_ptr+1
        bcc     nomem

        ; Tell the OS where the program memory ends, so opening a graphics
        ; mode can't put the screen over the arrays (it gives error 147).
        lda     array_ptr
        sta     APPMHI
        lda     array_ptr+1
        sta     APPMHI+1

        ; Clears memory from (move_dest) of (alloc_size) size
::mem_set_0:
        ldy     #0      ; Value to set

::mem_set:
        txa     ; X = (alloc_size+1)
        clc
        adc     move_dest+1
        sta     move_dest+1
        tya
        inx
        ldy     alloc_size
        jmp     nxt     ; Start loop

pgloop: dec     move_dest+1
loop:   dey
        sta     (move_dest), y
nxt:    bne     loop

        dex
        bne     pgloop

        rts
.endproc

nomem:  jmp     err_nomem

; vi:syntax=asm_ca65
