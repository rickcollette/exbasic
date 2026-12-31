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


; Memory of the FUNC frames, after a change of the screen or P/M graphics
; -----------------------------------------------------------------------

        .export         protect_frames, frame_limit, set_frames
        .import         frame_top, err_nomem
        .importzp       frame_ptr, heap_top

        .include        "target.inc"

        .segment        "RUNTIME"

        ; Before opening the screen: if a frame is active, the screen can't use
        ; the memory of the frames.  Keeps X.
.proc   protect_frames
        lda     frame_ptr
        cmp     frame_top
        bne     active
        lda     frame_ptr+1
        cmp     frame_top+1
        beq     idle
active: lda     frame_top
        sta     APPMHI
        lda     frame_top+1
        sta     APPMHI+1
idle:   rts
.endproc

        ; Returns in A (low) and Y (high) the lowest of MEMTOP and the P/M
        ; graphics area
.proc   frame_limit
        ldy     MEMTOP+1
        lda     heap_top
        beq     top
        cpy     heap_top
        bcc     top
        tay
        lda     #0
        rts
top:    lda     MEMTOP
        rts
.endproc

        ; Moves the start of the frames to A (low), Y (high).  Active frames
        ; can't be moved: stops the program if they are over the limit.
.proc   set_frames
        ldx     frame_ptr
        cpx     frame_top
        bne     active
        ldx     frame_ptr+1
        cpx     frame_top+1
        bne     active
        sta     frame_ptr
        sta     frame_top
        sty     frame_ptr+1
        sty     frame_top+1
        rts
active: cmp     frame_top
        tya
        sbc     frame_top+1
        bcs     ok
        jmp     err_nomem
ok:     rts
.endproc

; vi:syntax=asm_ca65
