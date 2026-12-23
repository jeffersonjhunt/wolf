; S2: Wolfenstein 3D's scaled column in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md).
; Each gives exactly what col_draw_c gives (colgen.c, col_ref: id's BuildCompScale); coltest.c compares them.
;
;   void col_draw(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);
;   void col_loop(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);
;   void col_copy(uint8_t *dst, const uint8_t *src, unsigned len);
;
; dest in A and X, then tex at 4,s, h at 8,s and s at 10,s (col.h). dest is reached through DBR, set to its bank,
; and X, its offset, so the column must not take X past $FFFF: true for a frame at a bank's start and for the tile
; layer's slots. tex is reached by [r0],y.
;
; col_draw runs height h's generated scaler (colgen.c, col_gen): the texture pointer in r0, A 8 bits, and an RTL into
; the scaler, whose own RTL comes back here. col_loop is the same column as a plain loop: id's texel for row r of the
; column is (64r + 63) / h, kept as a quotient and remainder stepped by 64 a row.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _col_draw, _col_loop, _col_copy

        .include "oocc816.inc"
        .forceimport __oocc_model_large

TEX     = r0                    ; the texture column
DEST    = r1                    ; dest: offset, then bank; col_loop's row count after
SET     = r2                    ; the set; col_loop's pitch (r2) and view height (r2+2) after
HT      = r3                    ; col_loop: the height (r3) and the remainder (r3+2)

; struct colset's offsets (col.h)
CS_HMAX  = 0
CS_PITCH = 2
CS_VH    = 4
CS_TAB   = 6

        .segment "BSS"
mtop:   .res    2               ; col_loop's multiply
mres:   .res    2
stub:   .res    4               ; col_copy's MVN dst,src and RTL

        .segment "CODE"

; The arguments, after a PHB: dest into DEST, tex into TEX, the set into SET; A the height, made as col_norm does:
; even, 0 as 2, over hmax as hmax.
.macro  ARGS
        phb
        sta     DEST
        stx     DEST+2
        lda     5,s
        sta     TEX
        lda     7,s
        sta     TEX+2
        lda     11,s
        sta     SET
        lda     13,s
        sta     SET+2
        lda     9,s
        and     #$FFFE
        bne     :+
        lda     #2
:       cmp     [SET]           ; CS_HMAX
        bcc     :+
        lda     [SET]
:
.endmacro

_col_draw:
        ARGS
        asl     a               ; h / 2 entries of 4 bytes: 2h
        clc
        adc     #CS_TAB+2
        tay                     ; the scaler's bank
        phk                     ; the return, for the scaler's RTL
        per     back-1
        lda     [SET],y
        sep     #$20
        .a8
        pha                     ; the scaler, for the RTL below: its bank,
        rep     #$20
        .a16
        dey
        dey
        lda     [SET],y
        dec     a
        pha                     ; and its address - 1
        sep     #$20
        .a8
        lda     DEST+2
        pha
        plb                     ; DBR: dest's bank
        ldx     DEST            ; X: its offset
        rtl                     ; into the scaler, A 8 bits
back:   rep     #$20
        .a16
        plb
        rtl

_col_loop:
        ARGS
        sta     HT
        ldy     #CS_VH
        lda     [SET],y
        tax                     ; the view height
        ldy     #CS_PITCH
        lda     [SET],y
        sta     SET             ; the pitch
        stx     SET+2
        txa
        sec
        sbc     HT
        cmp     #$8000
        ror     a               ; top = (vh - h) / 2, signed: vh - h is even
        bmi     clipped
        ; The whole column shows: rows top to top + h - 1, from row 0 of the column.
        sta     mtop            ; dest += top * pitch, by shift and add (top is under 256)
        stz     mres
        lda     SET
mloop:  ldx     mtop
        beq     mdone
        lsr     mtop
        bcc     :+
        tax
        clc
        adc     mres
        sta     mres
        txa
:       asl     a
        bra     mloop
mdone:  lda     mres
        clc
        adc     DEST
        sta     DEST
        ldx     HT              ; h rows
        lda     #63             ; row 0: 64 * 0 + 63
        bra     common
clipped:
        ; Taller than the view: rows 0 to vh - 1, from row -top of the column.
        eor     #$FFFF
        inc     a               ; -top
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        ora     #63             ; 64 * -top + 63
        ldx     SET+2           ; vh rows
common:
        ldy     #0              ; the texel: the quotient of A / h; A the remainder
:       cmp     HT
        bcc     :+
        sbc     HT
        iny
        bra     :-
:       sta     HT+2
        ; DBR and X from DEST, then the rows into DEST's low word.
        txa
        pha                     ; the rows
        lda     DEST
        pha                     ; the offset
        sep     #$20
        .a8
        lda     DEST+2
        pha
        plb
        rep     #$20
        .a16
        plx
        pla
        sta     DEST            ; the rows
loop:   sep     #$20
        .a8
        lda     [TEX],y
        sta     a:0,x
        rep     #$21            ; 16 bits, carry clear
        .a16
        txa
        adc     SET             ; the next row (no carry: X stays within its bank, but after the last store)
        tax
        lda     HT+2
        adc     #64
step:   cmp     HT
        bcc     :+
        sbc     HT
        iny
        bra     step
:       sta     HT+2
        dec     DEST
        bne     loop
        plb
        rtl

_col_copy:
        phb
        sta     DEST
        stx     DEST+2
        sep     #$20
        .a8
        lda     #$54            ; MVN
        sta     stub
        lda     DEST+2          ; to dst's bank
        sta     stub+1
        lda     7,s             ; from src's bank
        sta     stub+2
        lda     #$6B            ; RTL
        sta     stub+3
        rep     #$20
        .a16
        lda     5,s             ; src's offset
        tax
        ldy     DEST            ; dst's
        lda     9,s
        dec     a               ; len - 1
        jsl     f:stub          ; MVN sets DBR to dst's bank
        plb
        rtl

; coltest.c's measure of the call alone: col_draw's arguments, and nothing done.
        .export _col_none
_col_none:
        rtl
