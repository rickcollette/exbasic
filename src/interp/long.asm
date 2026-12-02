;
; exBASIC - 32-bit signed integer runtime
;
; LONG keeps its low word in AX and its high word in long_hi. The normal
; expression stack stores the low words; two linked arrays store the high
; bytes at the same stack index. All arithmetic wraps modulo 2^32.
;

        .export         long_hi, nat_long_push, nat_long_pop
        .export         nat_long_add, nat_long_sub, nat_long_mul
        .export         nat_long_div, nat_long_mod, nat_long_neg
        .export         nat_long_and, nat_long_or, nat_long_exor
        .export         nat_long_eq, nat_long_neq, nat_long_lt, nat_long_gt
        .import         get_op_var, stack_l, stack_h, pushAX, putc, err_div0
        .importzp       cptr, sptr, tmp1, saddr, next_instruction

STACK_ENTRIES = 64

        .data
long_hi:       .word   0
long_a:        .res    4
long_b:        .res    4
long_r:        .res    4
long_sign:     .byte   0
long_digits:   .res    10

        .bss
long_stack_2:  .res    STACK_ENTRIES
long_stack_3:  .res    STACK_ENTRIES

        .segment "RUNTIME"

.proc load_r
        lda     long_r+2
        sta     long_hi
        lda     long_r+3
        sta     long_hi+1
        lda     long_r
        ldx     long_r+1
        rts
.endproc

.proc current_to_b
        sta     long_b
        stx     long_b+1
        lda     long_hi
        sta     long_b+2
        lda     long_hi+1
        sta     long_b+3
        rts
.endproc

.proc prepare_binary
        jsr     current_to_b
        ldy     sptr
        lda     stack_l, y
        sta     long_a
        lda     stack_h, y
        sta     long_a+1
        lda     long_stack_2, y
        sta     long_a+2
        lda     long_stack_3, y
        sta     long_a+3
        inc     sptr
        rts
.endproc

.proc load_a
        lda     long_a+2
        sta     long_hi
        lda     long_a+3
        sta     long_hi+1
        lda     long_a
        ldx     long_a+1
        rts
.endproc

.proc result_a
        jsr     load_a
        jmp     next_instruction
.endproc

.proc bool_result
        ldx     #0
        stx     long_hi
        stx     long_hi+1
        rts
.endproc

.proc bool_a
        jsr     bool_result
        jmp     next_instruction
.endproc

.proc EXE_LONG_ZERO
        lda     #0
        tax
        sta     long_hi
        sta     long_hi+1
        jmp     next_instruction
.endproc

.proc EXE_LONG_NUM
        ldy     #0
        lda     (cptr), y
        pha
        iny
        lda     (cptr), y
        tax
        iny
        lda     (cptr), y
        sta     long_hi
        iny
        lda     (cptr), y
        sta     long_hi+1
        clc
        lda     cptr
        adc     #4
        sta     cptr
        bcc     :+
        inc     cptr+1
:       pla
        jmp     next_instruction
.endproc

.proc EXE_LONG_LOAD
        jsr     get_op_var
        sta     tmp1
        stx     tmp1+1
        ldy     #0
        lda     (tmp1), y
        pha
        iny
        lda     (tmp1), y
        tax
        iny
        lda     (tmp1), y
        sta     long_hi
        iny
        lda     (tmp1), y
        sta     long_hi+1
        pla
        jmp     next_instruction
.endproc

; Load a four-byte value through the address in AX (LONG array element).
.proc EXE_LONG_DPEEK
        sta     tmp1
        stx     tmp1+1
        ldy     #0
        lda     (tmp1), y
        pha
        iny
        lda     (tmp1), y
        tax
        iny
        lda     (tmp1), y
        sta     long_hi
        iny
        lda     (tmp1), y
        sta     long_hi+1
        pla
        jmp     next_instruction
.endproc

.proc EXE_LONG_STORE
        sta     long_a
        stx     long_a+1
        lda     long_hi
        sta     long_a+2
        lda     long_hi+1
        sta     long_a+3
        ldy     #3
:       lda     long_a, y
        sta     (saddr), y
        dey
        bpl     :-
        jmp     result_a
.endproc

.proc EXE_LONG_PUSH
        jsr     nat_long_push
        jmp     next_instruction
.endproc

.proc nat_long_push
        sta     long_a
        stx     long_a+1
        lda     long_hi
        sta     long_a+2
        lda     long_hi+1
        sta     long_a+3
        lda     long_a
        ldx     long_a+1
        ldy     sptr
        jsr     pushAX
        lda     long_a+2
        sta     long_stack_2-1, y
        lda     long_a+3
        sta     long_stack_3-1, y
        rts
.endproc

.proc EXE_LONG_POP
        jsr     nat_long_pop
        jmp     next_instruction
.endproc

.proc nat_long_pop
        ldy     sptr
        lda     long_stack_2, y
        sta     long_hi
        lda     long_stack_3, y
        sta     long_hi+1
        lda     stack_l, y
        ldx     stack_h, y
        inc     sptr
        rts
.endproc

.proc EXE_LONG_FROM_WORD
        ldy     #0
        cpx     #$80
        bcc     :+
        dey
:       sty     long_hi
        sty     long_hi+1
        jmp     next_instruction
.endproc

.proc EXE_LONG_FROM_UWORD
        ldy     #0
        sty     long_hi
        sty     long_hi+1
        jmp     next_instruction
.endproc

.proc EXE_LONG_TO_WORD
        ldy     #0
        sty     long_hi
        sty     long_hi+1
        jmp     next_instruction
.endproc

.proc EXE_LONG_ADD
        jsr     nat_long_add
        jmp     next_instruction
.endproc

.proc nat_long_add
        jsr     prepare_binary
        clc
        lda     long_a
        adc     long_b
        sta     long_r
        lda     long_a+1
        adc     long_b+1
        sta     long_r+1
        lda     long_a+2
        adc     long_b+2
        sta     long_r+2
        lda     long_a+3
        adc     long_b+3
        sta     long_r+3
        jmp     load_r
.endproc

.proc EXE_LONG_SUB
        jsr     nat_long_sub
        jmp     next_instruction
.endproc

.proc nat_long_sub
        jsr     prepare_binary
        sec
        lda     long_a
        sbc     long_b
        sta     long_r
        lda     long_a+1
        sbc     long_b+1
        sta     long_r+1
        lda     long_a+2
        sbc     long_b+2
        sta     long_r+2
        lda     long_a+3
        sbc     long_b+3
        sta     long_r+3
        jmp     load_r
.endproc

.macro long_bit_op op
        jsr     prepare_binary
        lda     long_b
        op      long_a
        sta     long_r
        lda     long_b+1
        op      long_a+1
        sta     long_r+1
        lda     long_b+2
        op      long_a+2
        sta     long_r+2
        lda     long_b+3
        op      long_a+3
        sta     long_r+3
        jmp     load_r
.endmacro

.proc EXE_LONG_AND
        jsr     nat_long_and
        jmp     next_instruction
.endproc
.proc nat_long_and
        long_bit_op and
.endproc
.proc EXE_LONG_OR
        jsr     nat_long_or
        jmp     next_instruction
.endproc
.proc nat_long_or
        long_bit_op ora
.endproc
.proc EXE_LONG_EXOR
        jsr     nat_long_exor
        jmp     next_instruction
.endproc
.proc nat_long_exor
        long_bit_op eor
.endproc

.proc neg_a
        sec
        lda     #0
        sbc     long_a
        sta     long_a
        lda     #0
        sbc     long_a+1
        sta     long_a+1
        lda     #0
        sbc     long_a+2
        sta     long_a+2
        lda     #0
        sbc     long_a+3
        sta     long_a+3
        rts
.endproc

.proc neg_b
        sec
        lda     #0
        sbc     long_b
        sta     long_b
        lda     #0
        sbc     long_b+1
        sta     long_b+1
        lda     #0
        sbc     long_b+2
        sta     long_b+2
        lda     #0
        sbc     long_b+3
        sta     long_b+3
        rts
.endproc

.proc neg_r
        sec
        lda     #0
        sbc     long_r
        sta     long_r
        lda     #0
        sbc     long_r+1
        sta     long_r+1
        lda     #0
        sbc     long_r+2
        sta     long_r+2
        lda     #0
        sbc     long_r+3
        sta     long_r+3
        rts
.endproc

.proc EXE_LONG_NEG
        jsr     nat_long_neg
        jmp     next_instruction
.endproc

.proc nat_long_neg
        sta     long_a
        stx     long_a+1
        lda     long_hi
        sta     long_a+2
        lda     long_hi+1
        sta     long_a+3
        jsr     neg_a
        jmp     load_a
.endproc

.proc EXE_LONG_MUL
        jsr     nat_long_mul
        jmp     next_instruction
.endproc

.proc nat_long_mul
        jsr     prepare_binary
        lda     #0
        sta     long_r
        sta     long_r+1
        sta     long_r+2
        sta     long_r+3
        ldx     #32
loop:   lda     long_b
        lsr
        bcc     no_add
        clc
        lda     long_r
        adc     long_a
        sta     long_r
        lda     long_r+1
        adc     long_a+1
        sta     long_r+1
        lda     long_r+2
        adc     long_a+2
        sta     long_r+2
        lda     long_r+3
        adc     long_a+3
        sta     long_r+3
no_add: asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        lsr     long_b+3
        ror     long_b+2
        ror     long_b+1
        ror     long_b
        dex
        bne     loop
        jmp     load_r
.endproc

; Unsigned long_a / long_b. Quotient replaces long_a, remainder is long_r.
.proc udiv32
        lda     long_b
        ora     long_b+1
        ora     long_b+2
        ora     long_b+3
        bne     :+
        jmp     err_div0
:       lda     #0
        sta     long_r
        sta     long_r+1
        sta     long_r+2
        sta     long_r+3
        ldx     #32
loop:   asl     long_a
        rol     long_a+1
        rol     long_a+2
        rol     long_a+3
        rol     long_r
        rol     long_r+1
        rol     long_r+2
        rol     long_r+3
        lda     long_r+3
        cmp     long_b+3
        bcc     next
        bne     subtract
        lda     long_r+2
        cmp     long_b+2
        bcc     next
        bne     subtract
        lda     long_r+1
        cmp     long_b+1
        bcc     next
        bne     subtract
        lda     long_r
        cmp     long_b
        bcc     next
subtract:
        sec
        lda     long_r
        sbc     long_b
        sta     long_r
        lda     long_r+1
        sbc     long_b+1
        sta     long_r+1
        lda     long_r+2
        sbc     long_b+2
        sta     long_r+2
        lda     long_r+3
        sbc     long_b+3
        sta     long_r+3
        inc     long_a
next:   dex
        bne     loop
        rts
.endproc

.proc signed_divide
        jsr     prepare_binary
        lda     #0
        sta     long_sign
        lda     long_a+3
        bpl     :+
        inc     long_sign
        jsr     neg_a
:       lda     long_b+3
        bpl     :+
        lda     long_sign
        eor     #2
        sta     long_sign
        jsr     neg_b
:       jmp     udiv32
.endproc

.proc EXE_LONG_DIV
        jsr     nat_long_div
        jmp     next_instruction
.endproc

.proc nat_long_div
        jsr     signed_divide
        lda     long_sign
        lsr
        eor     long_sign
        lsr
        bcc     :+
        jsr     neg_a
:       jmp     load_a
.endproc

.proc EXE_LONG_MOD
        jsr     nat_long_mod
        jmp     next_instruction
.endproc

.proc nat_long_mod
        jsr     signed_divide
        lda     long_sign
        lsr
        bcc     :+
        jsr     neg_r
:       jmp     load_r
.endproc

.proc equal_ab
        lda     long_a
        cmp     long_b
        bne     no
        lda     long_a+1
        cmp     long_b+1
        bne     no
        lda     long_a+2
        cmp     long_b+2
        bne     no
        lda     long_a+3
        cmp     long_b+3
        bne     no
        lda     #1
        rts
no:     lda     #0
        rts
.endproc

.proc EXE_LONG_EQ
        jsr     nat_long_eq
        jmp     next_instruction
.endproc

.proc nat_long_eq
        jsr     prepare_binary
        jsr     equal_ab
        jmp     bool_result
.endproc

.proc EXE_LONG_NEQ
        jsr     nat_long_neq
        jmp     next_instruction
.endproc

.proc nat_long_neq
        jsr     prepare_binary
        jsr     equal_ab
        eor     #1
        jmp     bool_result
.endproc

.proc less_ab
        lda     long_a+3
        eor     #$80
        sta     long_r
        lda     long_b+3
        eor     #$80
        cmp     long_r
        bne     done
        lda     long_b+2
        cmp     long_a+2
        bne     done_reverse
        lda     long_b+1
        cmp     long_a+1
        bne     done_reverse
        lda     long_b
        cmp     long_a
done_reverse:
        bcc     false
        beq     false
        lda     #1
        rts
done:   bcc     true                    ; biased b < biased a means a > b
false:  lda     #0
        rts
true:   lda     #1
        rts
.endproc

; Direct, explicit signed comparisons avoid depending on the 16-bit flags.
.proc EXE_LONG_LT
        jsr     nat_long_lt
        jmp     next_instruction
.endproc

.proc nat_long_lt
        jsr     prepare_binary
        lda     long_a+3
        eor     #$80
        sta     long_r
        lda     long_b+3
        eor     #$80
        cmp     long_r
        bcc     lt_false
        bne     lt_true
        lda     long_a+2
        cmp     long_b+2
        bcc     lt_true
        bne     lt_false
        lda     long_a+1
        cmp     long_b+1
        bcc     lt_true
        bne     lt_false
        lda     long_a
        cmp     long_b
        bcc     lt_true
lt_false:
        lda     #0
        jmp     bool_result
lt_true:
        lda     #1
        jmp     bool_result
.endproc

.proc EXE_LONG_GT
        jsr     nat_long_gt
        jmp     next_instruction
.endproc

.proc nat_long_gt
        jsr     prepare_binary
        lda     long_a+3
        eor     #$80
        sta     long_r
        lda     long_b+3
        eor     #$80
        cmp     long_r
        bcc     gt_true
        bne     gt_false
        lda     long_a+2
        cmp     long_b+2
        bcc     gt_false
        bne     gt_true
        lda     long_a+1
        cmp     long_b+1
        bcc     gt_false
        bne     gt_true
        lda     long_a
        cmp     long_b
        bcc     gt_false
        beq     gt_false
gt_true:
        lda     #1
        bne     gt_done
gt_false:
        lda     #0
gt_done:
        jmp     bool_result
.endproc

; Decimal output for the current signed LONG value.
.proc EXE_PRINT_LONG
        sta     long_a
        stx     long_a+1
        lda     long_hi
        sta     long_a+2
        lda     long_hi+1
        sta     long_a+3
        bpl     positive
        lda     #'-'
        jsr     putc
        jsr     neg_a
positive:
        lda     long_a
        ora     long_a+1
        ora     long_a+2
        ora     long_a+3
        bne     convert
        lda     #'0'
        jsr     putc
        jmp     next_instruction
convert:
        lda     #0
        sta     long_sign
digit: lda     #10
        sta     long_b
        lda     #0
        sta     long_b+1
        sta     long_b+2
        sta     long_b+3
        jsr     udiv32
        ldx     long_sign
        lda     long_r
        ora     #'0'
        sta     long_digits, x
        inc     long_sign
        lda     long_a
        ora     long_a+1
        ora     long_a+2
        ora     long_a+3
        bne     digit
        ldx     long_sign
print:  dex
        stx     long_sign
        lda     long_digits, x
        jsr     putc
        ldx     long_sign
        cpx     #0
        bne     print
        jmp     next_instruction
.endproc

        .include "deftok.inc"
        deftoken "LONG_ZERO"
        deftoken "LONG_NUM"
        deftoken "LONG_LOAD"
        deftoken "LONG_DPEEK"
        deftoken "LONG_STORE"
        deftoken "LONG_PUSH"
        deftoken "LONG_POP"
        deftoken "LONG_FROM_WORD"
        deftoken "LONG_FROM_UWORD"
        deftoken "LONG_TO_WORD"
        deftoken "LONG_ADD"
        deftoken "LONG_SUB"
        deftoken "LONG_MUL"
        deftoken "LONG_DIV"
        deftoken "LONG_MOD"
        deftoken "LONG_NEG"
        deftoken "LONG_AND"
        deftoken "LONG_OR"
        deftoken "LONG_EXOR"
        deftoken "LONG_EQ"
        deftoken "LONG_NEQ"
        deftoken "LONG_LT"
        deftoken "LONG_GT"
        deftoken "PRINT_LONG"

; vi:syntax=asm_ca65
