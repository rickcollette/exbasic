        .importzp       tmp1

        .segment        "CODE"
        .export         ADD_10, FAST_ADD, UNSIGNED_ID

; LEGACY receives every word on the CPU stack, high byte on top.
ADD_10:
        pla
        tax
        pla
        clc
        adc     #10
        bcc     :+
        inx
:       rts

; FASTCALL receives X in AX and the remaining word on the CPU stack.
FAST_ADD:
        sta     tmp1
        stx     tmp1+1
        pla
        tax
        pla
        clc
        adc     tmp1
        sta     tmp1
        txa
        adc     tmp1+1
        tax
        lda     tmp1
        rts

; FASTCALL already has the unsigned word in AX.
UNSIGNED_ID:
        rts
