;
; exBASIC - unsigned 16-bit comparisons
;

        .import         stack_l, stack_h
        .export         nat_ult, nat_ugt
        .importzp       tmp1, next_instruction, sptr

        .segment "RUNTIME"

.proc   EXE_ULT                 ; AX = unsigned (stack < AX)
        jsr     nat_ult
        jmp     next_instruction
.endproc

.proc   nat_ult
        sta     tmp1
        stx     tmp1+1
        ldy     sptr
        ldx     #0
        lda     stack_h, y
        cmp     tmp1+1
        bcc     yes
        bne     no
        lda     stack_l, y
        cmp     tmp1
        bcc     yes
no:     lda     #0
        beq     done
yes:    lda     #1
done:   inc     sptr
        rts
.endproc

.proc   EXE_UGT                 ; AX = unsigned (stack > AX)
        jsr     nat_ugt
        jmp     next_instruction
.endproc

.proc   nat_ugt
        sta     tmp1
        stx     tmp1+1
        ldy     sptr
        ldx     #0
        lda     stack_h, y
        cmp     tmp1+1
        bcc     no
        bne     yes
        lda     stack_l, y
        cmp     tmp1
        bcc     no
        beq     no
yes:    lda     #1
        bne     done
no:     lda     #0
done:   inc     sptr
        rts
.endproc

        .include "deftok.inc"
        deftoken "ULT"
        deftoken "UGT"

; vi:syntax=asm_ca65
