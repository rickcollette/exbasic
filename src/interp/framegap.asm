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


; Memory of the FUNC frames in programs that open the screen inside a FUNC
; ------------------------------------------------------------------------
;
; Active frames can't be moved, so in these programs the frames start below
; the largest screen and P/M area that a FUNC opens.  From the compiler:
;       eb_screen_gap   bytes from MEMTOP in that graphics mode to RAMTOP
;       eb_pm_pages     pages of the P/M area, or 0

        .export         update_frames_gap
        .import         frame_limit, set_frames
        .import         eb_screen_gap, __EXB_RESERVE_TOP__
        .importzp       eb_pm_pages, tmp1, heap_top

        .include        "target.inc"

        .segment        "RUNTIME"

GAP = eb_screen_gap + __EXB_RESERVE_TOP__

.proc   update_frames_gap
        jsr     frame_limit
        sta     tmp1
        sty     tmp1+1
        lda     #0
        sec
        sbc     #<GAP
        tax
        lda     RAMTOP
        sbc     #>GAP
        tay
        ; Use the lower one
        cpx     tmp1
        sbc     tmp1+1
        bcc     pm
        ldx     tmp1
        ldy     tmp1+1
pm:     lda     #eb_pm_pages    ; As in PMGRAPHICS
        beq     done
        lda     heap_top        ; Already below the P/M area
        bne     done
        tax
        tya
        and     #<-eb_pm_pages
        sec
        sbc     #eb_pm_pages
        tay
done:   txa
        jmp     set_frames
.endproc

; vi:syntax=asm_ca65
