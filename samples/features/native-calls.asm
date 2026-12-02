        .segment "CODE"
        .export ADD_10, FAST_DOUBLE

; LEGACY: the single argument is on the CPU stack.
ADD_10:
        pla
        tax
        pla
        clc
        adc #10
        bcc :+
        inx
:       rts

; FASTCALL: the first argument arrives in AX.
FAST_DOUBLE:
        asl
        tay
        txa
        rol
        tax
        tya
        rts
