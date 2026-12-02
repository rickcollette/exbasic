;
; exBASIC - true per-call frame allocation and frame-relative addresses
;
; FRAME_ENTER subtracts a 16-bit byte size from the downward-growing frame
; pointer and checks it against the upward-growing heap. FRAME_LEAVE releases
; exactly that allocation. FRAME_ADDR returns frame_ptr + a 16-bit offset.
;

        .import         frame_ptr, err_nomem
        .importzp       array_ptr, cptr, tmp1, next_instruction

        .segment "RUNTIME"

.proc read_word
        ldy     #0
        lda     (cptr), y
        sta     tmp1
        iny
        lda     (cptr), y
        sta     tmp1+1
        clc
        lda     cptr
        adc     #2
        sta     cptr
        bcc     :+
        inc     cptr+1
:       rts
.endproc

.proc EXE_FRAME_ENTER
        jsr     read_word
        lda     frame_ptr
        sec
        sbc     tmp1
        tay
        lda     frame_ptr+1
        sbc     tmp1+1
        bcc     overflow
        tax
        ; The new frame begins at Y:X and must not overlap the heap.
        tya
        cmp     array_ptr
        txa
        sbc     array_ptr+1
        bcc     overflow
        sty     frame_ptr
        stx     frame_ptr+1
        jmp     next_instruction
overflow:
        jmp     err_nomem
.endproc

.proc EXE_FRAME_LEAVE
        jsr     read_word
        clc
        lda     frame_ptr
        adc     tmp1
        sta     frame_ptr
        lda     frame_ptr+1
        adc     tmp1+1
        sta     frame_ptr+1
        jmp     next_instruction
.endproc

.proc EXE_FRAME_ADDR
        jsr     read_word
        clc
        lda     frame_ptr
        adc     tmp1
        tay
        lda     frame_ptr+1
        adc     tmp1+1
        tax
        tya
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "FRAME_ENTER"
        deftoken "FRAME_LEAVE"
        deftoken "FRAME_ADDR"

; vi:syntax=asm_ca65
