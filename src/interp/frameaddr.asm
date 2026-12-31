;
; exBASIC - true per-call frame allocation
;
; FRAME_ENTER subtracts a 16-bit byte size from the downward-growing frame
; pointer and checks it against the upward-growing heap. FRAME_LEAVE releases
; exactly that allocation. The machine code calls nat_frame_enter and
; nat_frame_leave with the size in tmp1.
;

        .export         nat_frame_enter, nat_frame_leave
        .import         err_nomem, frame_word
        .importzp       frame_ptr, array_ptr, tmp1, next_instruction

        .segment "RUNTIME"

.proc EXE_FRAME_ENTER
        jsr     frame_word
        jsr     nat_frame_enter
        jmp     next_instruction
.endproc

.proc nat_frame_enter
        lda     frame_ptr
        sec
        sbc     tmp1
        tay
        lda     frame_ptr+1
        sbc     tmp1+1
        bcc     overflow
        tax
        ; The new frame begins at X:Y and must not overlap the heap.
        cpy     array_ptr
        sbc     array_ptr+1
        bcc     overflow
        sty     frame_ptr
        stx     frame_ptr+1
        rts
overflow:
        jmp     err_nomem
.endproc

.proc EXE_FRAME_LEAVE
        jsr     frame_word
        jsr     nat_frame_leave
        jmp     next_instruction
.endproc

.proc nat_frame_leave
        clc
        lda     frame_ptr
        adc     tmp1
        sta     frame_ptr
        lda     frame_ptr+1
        adc     tmp1+1
        sta     frame_ptr+1
        rts
.endproc

        .include "deftok.inc"
        deftoken "FRAME_ENTER"
        deftoken "FRAME_LEAVE"

; vi:syntax=asm_ca65
