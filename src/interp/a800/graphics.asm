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


; GRAPHICS: OPEN #6,12,MODE,"S:"
; ------------------------------

        .import         set_memtop, os_memtop, update_frames, protect_frames
        .importzp       next_instruction, IOERROR, array_ptr

        .include "atari.inc"

        .segment        "RUNTIME"

        ; The OS places the screen below RAMTOP, sets MEMTOP and gives error
        ; 147 if MEMTOP is lower than APPMHI.  While a FUNC frame is active,
        ; the screen can't use the memory of the frames: use APPMHI to
        ; protect them.
.proc   EXE_GRAPHICS    ; OPEN #6,12,MODE,"S:"
        tax
        jsr     protect_frames
        lda     os_memtop       ; In case the open does not set it
        sta     MEMTOP
        lda     os_memtop+1
        sta     MEMTOP+1
        txa
        ldx     #$60
        sta     ICAX2, x; Store BASIC mode into AUX2
        and     #$F0
        eor     #$1C    ; and flags into AUX1
        sta     ICAX1, x
        lda     #>device_s
        sta     ICBAH, x
        lda     #<device_s
        sta     ICBAL, x
        lda     #OPEN
        sta     ICCOM, x
        jsr     CIOV
        sty     IOERROR
        lda     array_ptr
        sta     APPMHI
        lda     array_ptr+1
        sta     APPMHI+1
        jsr     set_memtop
        jsr     update_frames
        jmp     next_instruction
.endproc

device_s: .byte "S:", $9B

        .include "deftok.inc"
        deftoken "GRAPHICS"

; vi:syntax=asm_ca65
