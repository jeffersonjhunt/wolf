; The ray cast, id's WL_DR_A.ASM's AsmRefresh, in 65816 assembly, to oocc's LARGE convention (oocc
; spec/abi-65816.md, sections 1-6 and 9), as src/oo2/crc816.s is (W6, #15: the owner's decision 2 on its plan,
; comment 9432). It gives exactly what its C reference gives, src/port/raycast.c's, which on the card is named
; OO2_CastRaysC; -oocasttest (src/oo2/casttest.c) compares the two on the card over S1's 1,000 random views, and the
; host build runs the C. id's x86 is not translated: this is raycast.c's C, which S1 wrote from the x86's meaning.
;
;   void OO2_CastRays(uint16_t first, uint16_t end);   first in A, end at 4,s: AsmRefresh is OO2_CastRays(0, viewwidth)
;
; For each column pixx from first to end - 1, the ray at midangle + pixelangle[pixx] is traced through tilemap,
; marking each tile it passes in spotvis, to the first wall, door or push wall it hits; then id's own C Hit routine
; for what it hit (WL_DRAW.C) is called, which works out the height and the post, as the x86 called it. On the way
; it leaves in id's globals what raycast.c leaves: angle, xtilestep, ytilestep, xstep and ystep, then at the hit
; xtile, ytile, xintercept, yintercept and tilehit, and pixx.
;
; How it keeps raycast.c's arithmetic:
; - MulPartial (a 16.16 step times a 16-bit fraction, the magnitude's, then the sign put back: so a negative product
;   truncates toward zero) is two 16 x 16 multiplies, each of four 8 x 8 ones by quarter squares, x*y = q(x+y) -
;   q(|x-y|) with q(n) = floor(n*n/4), from a table of 511 words in this file's code bank (QSQ), made by the
;   assembler. A product whose high byte of the first factor is 0 takes two of the four.
; - The tile tests are signed 16-bit compares (raycast.c's yinttile <= ytile and the others), by the subtraction's
;   sign corrected for overflow; the map offsets are 16-bit, (tile << 6) + tile.
; - The door's half step and the push wall's step are the 8086's SAR: an arithmetic shift of the 32-bit value; the
;   push wall's step * pwallpos is the product's low 32 bits.
; - The door's open test is the unsigned compare of the point's fraction with doorposition.
;
; Each quadrant has its own copy of the trace (the macro TRACE), with its tile steps and the sense of its two tile
; tests built in, where raycast.c tests the step's sign: as the x86 patched its two compares for the quadrant.
;
; Where things are kept: the direct page's eight registers (oocc816.inc). r0 to r3 are scratch, which a call to C may
; change: they hold what one ray needs until its Hit routine is called (the intercepts and the steps). r4 to r7 are
; the caller's, kept on the stack and put back at the end: they hold the finetangent table's pointer and end, and the
; ray's tiles and map offsets. The rest, which the trace reads rarely or only in the multiplies, is in this file's BSS,
; in the data bank. All of id's globals are in the data bank, read with absolute addressing (the ABI's data bank is
; fixed); finetangent is a block off the data bank (src/port/tables.c), read through its far pointer.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _OO2_CastRays, _CalcHeight, _FixedByFrac, _OO2_IDiv
        .export _oo2_divfast, _oo2_divc, _oo2_hcalls, _oo2_hclamp, _oo2_hcdiv
        .export _OO2_Transform, _OO2_SeenNear, _OO2_NextStatic, _OO2_Farthest, _OO2_ClearSpotvis
        .export _oo2_dpaths

        .import _midangle, _angle, _pixelangle, _finetangent
        .import _xpartialup, _xpartialdown, _ypartialup, _ypartialdown
        .import _viewx, _viewy, _focaltx, _focalty
        .import _xtilestep, _ytilestep, _xstep, _ystep, _xtile, _ytile, _xintercept, _yintercept
        .import _tilehit, _pixx, _tilemap, _spotvis, _doorposition, _pwallpos
        .import _HitVertWall, _HitHorizWall, _HitVertDoor, _HitHorizDoor, _HitVertPWall, _HitHorizPWall
        .import _viewcos, _viewsin, _mindist, _heightnumerator, _OO2_IDivC
        .import _oo2_nx, _oo2_ny, _oo2_vx, _oo2_vh, _scale, _centerx, _laststatobj
        .import _vislist, _visptr, _visstep, _farthest

        .include "oocc816.inc"
        .forceimport __oocc_model_large ; LARGE only: refused at link beside another model (oocc spec 9.1)
        .macpack longbranch

; r0 to r3: the ray's, until its Hit routine
YIL     = r0                    ; yintercept: its low word, the fraction
YIH     = r0+2                  ;   and its high word, yinttile
XIL     = r1                    ; xintercept
XIH     = r1+2                  ;   xinttile
YSL     = r2                    ; ystep
YSH     = r2+2
XSL     = r3                    ; xstep
XSH     = r3+2
; r4 to r7: the caller's, kept
FTP     = r4                    ; finetangent: 24 bits, for [FTP],y
END     = r5                    ; the column past the last
XT      = r5+2                  ; xtile
YT      = r6                    ; ytile
XT64    = r6+2                  ; xtile << 6, 16 bits
XSPOT   = r7                    ; (xtile << 6) + yinttile: the tile the next vertical crossing is in
YSPOT   = r7+2                  ; (xinttile << 6) + ytile: and the horizontal one's

DEG90   = 900
DEG180  = 1800
DEG270  = 2700
DEG360  = 3600

        .segment "BSS"
mp_l:   .res    2               ; MulPartial: the step's magnitude, low word
mp_s:   .res    2               ;   the step's high word: its sign
mp_p:   .res    2               ;   the fraction
mp_rl:  .res    2               ;   the result, low word
mp_rh:  .res    2               ;   high word
m_a2l:  .res    2               ; mul16: a's low byte, doubled (a table offset)
m_a2h:  .res    2               ;   a's high byte, doubled
m_b2l:  .res    2               ;   b's
m_b2h:  .res    2
m_p0:   .res    2               ;   aL*bL
m_p1:   .res    2               ;   aH*bL
m_p2:   .res    2               ;   aL*bH
m_p3:   .res    2               ;   aH*bH
m_mid:  .res    4               ;   aH*bL + aL*bH: 17 bits, its carry in the word after it
m_t:    .res    2               ;   q(|x-y|)
t_l:    .res    2               ; a door's or push wall's point: its low word
t_h:    .res    2               ;   high word
fb_bh:  .res    2               ; FixedByFrac: b's high word, for its sign
ch_l:   .res    2               ; CalcHeight: gxt, then nx: its low word
ch_h:   .res    2               ;   high word
ch_yl:  .res    2               ;   gyt
ch_yh:  .res    2
dv_d:   .res    2               ; the divide: the divisor
dv_q:   .res    2               ;   the quotient, built a bit at a time
; What the paths were, counted here, 32 bits each, for -oocasttest (casttest.c): OO2_IDiv's own divide and its
; hand-over to the C; CalcHeight's calls, its mindist clamp, and its divides handed to the C
_oo2_divfast:   .res    4
_oo2_divc:      .res    4
_oo2_hcalls:    .res    4
_oo2_hclamp:    .res    4
_oo2_hcdiv:     .res    4

        .segment "CODE"

; --- OO2_CastRays (first, end) ---
_OO2_CastRays:
        sta     a:_pixx
        pei     (r4)            ; the caller's r4 to r7: 16 bytes, so end is now at 20,s
        pei     (r4+2)
        pei     (r5)
        pei     (r5+2)
        pei     (r6)
        pei     (r6+2)
        pei     (r7)
        pei     (r7+2)
        lda     20,s
        sta     END
        lda     a:_finetangent
        sta     FTP
        lda     a:_finetangent+2
        sta     FTP+2
ray:    lda     a:_pixx         ; for (pixx = first; pixx < end; pixx++)
        cmp     END
        bcc     ray1
        pla
        sta     r7+2
        pla
        sta     r7
        pla
        sta     r6+2
        pla
        sta     r6
        pla
        sta     r5+2
        pla
        sta     r5
        pla
        sta     r4+2
        pla
        sta     r4
        rtl

; The ray's angle, and its quadrant's steps. A is pixx.
ray1:   asl     a
        tax
        lda     a:_pixelangle,x
        clc
        adc     a:_midangle
        sta     a:_angle
        bmi     neg             ; -90..-1 is 270..359
        cmp     #DEG90
        bcc     q90
        cmp     #DEG180
        jcc     q180
        cmp     #DEG270
        jcc     q270
        cmp     #DEG360
        jcc     q360
        sec                     ; 360..449 is 0..89
        sbc     #DEG360
        sta     a:_angle
        bra     q90
neg:    clc
        adc     #DEG360
        sta     a:_angle
        jmp     q360

; FT dst, neg: dst = finetangent[A], or 0 - it if neg. Changes A and Y.
.macro  FT      dst, negate
        asl     a
        asl     a
        tay
.if negate
        lda     #0
        sec
        sbc     [FTP],y
        sta     dst
        iny
        iny
        lda     #0
        sbc     [FTP],y
        sta     dst+2
.else
        lda     [FTP],y
        sta     dst
        iny
        iny
        lda     [FTP],y
        sta     dst+2
.endif
.endmacro

; STEPS xs, ys: the globals xtilestep, ytilestep, xstep and ystep from the quadrant's
.macro  STEPS   xs, ys
        lda     #(xs) & $FFFF
        sta     a:_xtilestep
        lda     #(ys) & $FFFF
        sta     a:_ytilestep
        lda     XSL
        sta     a:_xstep
        lda     XSH
        sta     a:_xstep+2
        lda     YSL
        sta     a:_ystep
        lda     YSH
        sta     a:_ystep+2
.endmacro

q90:    lda     #DEG90-1        ; xstep = finetangent[899 - angle], ystep = -finetangent[angle]
        sec
        sbc     a:_angle
        FT      XSL, 0
        lda     a:_angle
        FT      YSL, 1
        STEPS   1, -1
        ldy     a:_xpartialup
        ldx     a:_ypartialdown
        jsr     intercepts
        jmp     trace90

q180:   sec                     ; xstep = -finetangent[angle - 900], ystep = -finetangent[1799 - angle]
        sbc     #DEG90
        FT      XSL, 1
        lda     #DEG180-1
        sec
        sbc     a:_angle
        FT      YSL, 1
        STEPS   -1, -1
        ldy     a:_xpartialdown
        ldx     a:_ypartialdown
        jsr     intercepts
        jmp     trace180

q270:   lda     #DEG270-1       ; xstep = -finetangent[2699 - angle], ystep = finetangent[angle - 1800]
        sec
        sbc     a:_angle
        FT      XSL, 1
        lda     a:_angle
        sec
        sbc     #DEG180
        FT      YSL, 0
        STEPS   -1, 1
        ldy     a:_xpartialdown
        ldx     a:_ypartialup
        jsr     intercepts
        jmp     trace270

q360:   lda     a:_angle        ; xstep = finetangent[angle - 2700], ystep = finetangent[3599 - angle]
        sec
        sbc     #DEG270
        FT      XSL, 0
        lda     #DEG360-1
        sec
        sbc     a:_angle
        FT      YSL, 0
        STEPS   1, 1
        ldy     a:_xpartialup
        ldx     a:_ypartialup
        jsr     intercepts
        jmp     trace360

; intercepts: the first intercepts, Y the x partial and X the y partial: yintercept = MulPartial (ystep, xpartial)
; + viewy, xintercept = MulPartial (xstep, ypartial) + viewx
intercepts:
        phx
        lda     YSL
        ldx     YSH
        jsr     mulpartial
        clc
        adc     a:_viewy
        sta     YIL
        txa
        adc     a:_viewy+2
        sta     YIH
        ply
        lda     XSL
        ldx     XSH
        jsr     mulpartial
        clc
        adc     a:_viewx
        sta     XIL
        txa
        adc     a:_viewx+2
        sta     XIH
        rts

; The next column
next:   inc     a:_pixx
        jmp     ray

; TRACE xs, ys: the trace of one quadrant, xtilestep xs and ytilestep ys, from its first tiles to the Hit routine
.macro  TRACE   xs, ys
        .local  vertcheck, vertentry, passvert, pv, horizcheck, horizentry, passhoriz, ph
        .local  hitvert, hithoriz, vertdoor, horizdoor, vertpush, horizpush, ok1, ok2, ok3, ok4

        lda     a:_focaltx      ; xtile = focaltx + xtilestep, xspot = (xtile << 6) + yinttile
        clc
        adc     #(xs) & $FFFF
        sta     XT
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        sta     XT64
        clc
        adc     YIH
        sta     XSPOT
        lda     a:_focalty      ; ytile = focalty + ytilestep, yspot = (xinttile << 6) + ytile
        clc
        adc     #(ys) & $FFFF
        sta     YT
        lda     XIH
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     YT
        sta     YSPOT

; Is the next vertical (x) crossing nearer than the next horizontal one? Not if yinttile is past ytile: with
; ytilestep -1, yinttile <= ytile; with 1, yinttile >= ytile.
vertcheck:
        lda     YIH
        sec
        sbc     YT
.if ys < 0
        beq     horizentry
.endif
        bvc     ok1
        eor     #$8000
ok1:
.if ys < 0
        bmi     horizentry
.else
        bpl     horizentry
.endif
vertentry:
        ldx     XSPOT
        sep     #$20
        .a8
        lda     a:_tilemap,x
        bne     hitvert
        lda     #1
        sta     a:_spotvis,x
        rep     #$20
        .a16
        bra     pv
passvert:                       ; from a door or push wall the ray passes
        ldx     XSPOT
        sep     #$20
        .a8
        lda     #1
        sta     a:_spotvis,x
        rep     #$20
        .a16
pv:
.if xs > 0
        inc     XT
        lda     XT64
        clc
        adc     #64
.else
        dec     XT
        lda     XT64
        sec
        sbc     #64
.endif
        sta     XT64
        lda     YIL             ; yintercept += ystep
        clc
        adc     YSL
        sta     YIL
        lda     YIH
        adc     YSH
        sta     YIH
        clc
        adc     XT64
        sta     XSPOT
        bra     vertcheck

; And the horizontal (y) crossing: with xtilestep -1, the vertical one is nearer if xinttile <= xtile; with 1, if
; xinttile >= xtile.
horizcheck:
        lda     XIH
        sec
        sbc     XT
.if xs < 0
        beq     vertentry
.endif
        bvc     ok2
        eor     #$8000
ok2:
.if xs < 0
        bmi     vertentry
.else
        bpl     vertentry
.endif
horizentry:
        ldx     YSPOT
        sep     #$20
        .a8
        lda     a:_tilemap,x
        bne     hithoriz
        lda     #1
        sta     a:_spotvis,x
        rep     #$20
        .a16
        bra     ph
passhoriz:
        ldx     YSPOT
        sep     #$20
        .a8
        lda     #1
        sta     a:_spotvis,x
        rep     #$20
        .a16
ph:
.if ys > 0
        inc     YT
.else
        dec     YT
.endif
        lda     XIL             ; xintercept += xstep
        clc
        adc     XSL
        sta     XIL
        lda     XIH
        adc     XSH
        sta     XIH
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     YT
        sta     YSPOT
        bra     horizcheck

; A tile at a vertical crossing: a wall, or a door or push wall (bit 7). A is the tile, in 8 bits.
hitvert:
        rep     #$20
        .a16
        and     #$00FF
        sta     a:_tilehit
        bit     #$80
        jne     vertdoor
        lda     XT              ; xintercept = xtile << 16; ytile = yinttile
        sta     a:_xtile
        sta     a:_xintercept+2
        stz     a:_xintercept
        lda     YIH
        sta     a:_ytile
        sta     a:_yintercept+2
        lda     YIL
        sta     a:_yintercept
        jsl     f:_HitVertWall
        jmp     next

hithoriz:
        rep     #$20
        .a16
        and     #$00FF
        sta     a:_tilehit
        bit     #$80
        jne     horizdoor
        lda     XIH             ; xtile = xinttile; yintercept = ytile << 16
        sta     a:_xtile
        sta     a:_xintercept+2
        lda     XIL
        sta     a:_xintercept
        lda     YT
        sta     a:_ytile
        sta     a:_yintercept+2
        stz     a:_yintercept
        jsl     f:_HitHorizWall
        jmp     next

; A door (bit 6 clear) is hit if the point half a step on is still in the tile and the door is closed that far
; (its fraction at least doorposition); a push wall (bit 6) if the point pwallpos/64 of a step on is still in the
; tile. Otherwise the ray passes.
vertdoor:
        bit     #$40
        bne     vertpush
        and     #$007F          ; doornum
        asl     a
        tay
        lda     YSH             ; t = yintercept + (ystep SAR 1)
        cmp     #$8000
        ror     a
        tax
        lda     YSL
        ror     a
        clc
        adc     YIL
        sta     t_l
        txa
        adc     YIH
        cmp     YIH
        beq     ok3
        jmp     passvert
ok3:    lda     t_l
        cmp     a:_doorposition,y
        bcs     :+
        jmp     passvert
:       sta     a:_yintercept   ; yintercept = t; xintercept = (xtile << 16) + $8000
        lda     YIH
        sta     a:_yintercept+2
        lda     XT
        sta     a:_xtile
        sta     a:_xintercept+2
        lda     #$8000
        sta     a:_xintercept
        lda     YT
        sta     a:_ytile
        jsl     f:_HitVertDoor
        jmp     next

vertpush:
        lda     YSL             ; t = yintercept + ((ystep * pwallpos) SAR 6)
        ldx     YSH
        jsr     pushstep
        clc
        adc     YIL
        sta     t_l
        lda     t_h
        adc     YIH
        cmp     YIH
        beq     :+
        jmp     passvert
:       lda     t_l             ; yintercept = t; xintercept = xtile << 16
        sta     a:_yintercept
        lda     YIH
        sta     a:_yintercept+2
        lda     XT
        sta     a:_xtile
        sta     a:_xintercept+2
        stz     a:_xintercept
        lda     YT
        sta     a:_ytile
        jsl     f:_HitVertPWall
        jmp     next

horizdoor:
        bit     #$40
        bne     horizpush
        and     #$007F
        asl     a
        tay
        lda     XSH             ; t = xintercept + (xstep SAR 1)
        cmp     #$8000
        ror     a
        tax
        lda     XSL
        ror     a
        clc
        adc     XIL
        sta     t_l
        txa
        adc     XIH
        cmp     XIH
        beq     ok4
        jmp     passhoriz
ok4:    lda     t_l
        cmp     a:_doorposition,y
        bcs     :+
        jmp     passhoriz
:       sta     a:_xintercept   ; xintercept = t; yintercept = (ytile << 16) + $8000
        lda     XIH
        sta     a:_xintercept+2
        lda     YT
        sta     a:_ytile
        sta     a:_yintercept+2
        lda     #$8000
        sta     a:_yintercept
        lda     XT
        sta     a:_xtile
        jsl     f:_HitHorizDoor
        jmp     next

horizpush:
        lda     XSL             ; t = xintercept + ((xstep * pwallpos) SAR 6)
        ldx     XSH
        jsr     pushstep
        clc
        adc     XIL
        sta     t_l
        lda     t_h
        adc     XIH
        cmp     XIH
        beq     :+
        jmp     passhoriz
:       lda     t_l             ; xintercept = t; yintercept = ytile << 16
        sta     a:_xintercept
        lda     XIH
        sta     a:_xintercept+2
        lda     YT
        sta     a:_ytile
        sta     a:_yintercept+2
        stz     a:_yintercept
        lda     XT
        sta     a:_xtile
        jsl     f:_HitHorizPWall
        jmp     next
.endmacro

trace90:  TRACE  1, -1
trace180: TRACE -1, -1
trace270: TRACE -1,  1
trace360: TRACE  1,  1

; pushstep: (step * pwallpos) SAR 6, the step in A (low) and X (high): the product's low 32 bits, shifted as the
; 8086's SAR. Returns its low word in A, and its high word in t_h too.
pushstep:
        phx
        ldx     a:_pwallpos     ; step low * pwallpos: all 32 bits
        jsr     mul16
        sta     t_l
        stx     t_h
        pla                     ; step high * pwallpos: its low 16 bits, into the high word
        ldx     a:_pwallpos
        jsr     mul16
        clc
        adc     t_h
        ldx     #6
:       cmp     #$8000          ; SAR: the sign into the carry, then both words right
        ror     a
        ror     t_l
        dex
        bne     :-
        sta     t_h
        lda     t_l
        rts

; --- CalcHeight, FixedByFrac and the 8086's IDIV (W6, #15: the owner's decisions on the CalcHeight plan, comment
; 9752) ---
; Each gives exactly what its C reference gives: id's CalcHeight (WL_DRAW.C), named CalcHeightC on the card, and
; src/port/fixed.c's FixedByFrac and OO2_IDiv, named FixedByFracC and OO2_IDivC on the card; -oocasttest compares
; them. The card's C calls these: id's Hit routines CalcHeight, and every caller FixedByFrac and OO2_IDiv.
;
;   int CalcHeight(void);                          the height of xintercept,yintercept from viewx,viewy
;   fixed FixedByFrac(fixed a, fixed b);           a in A (low) and X (high), b at 4,s; the result in A and X
;   uint32_t OO2_IDiv(int32_t num, int16_t div);   num in A and X, div at 4,s; the quotient in A, the remainder in X
;
; FixedByFrac is MulPartial with b's sign put in too: |a|'s high word times b's fraction, all 32 bits, plus the low
; word's product's high 16 bits, then negated if a's and b's signs differ (so a negative product truncates toward
; zero), by mulpartial's own multiplies. b's bits 16 to 30 are ignored, as the 8086's were: a sine of 1.0 multiplies
; by 0. The divide takes the quotient a bit at a time, 16 bits of it, when it can: when num is not negative, div is
; positive and num's high word is less than div, so the quotient fits 16 bits, as it does after CalcHeight's mindist
; clamp. Anything else (never in id's game) goes to the C, whose answer for the 8086's faults it keeps.

; CalcHeight: gx = xintercept - viewx, gy = yintercept - viewy, nx = FixedByFrac (gx, viewcos) - FixedByFrac (gy,
; viewsin), at least mindist, then heightnumerator / (int)(nx >> 8): the quotient's low word.
.macro  COUNT   c               ; c's 32 bits, one more: A and X kept
        .local  done
        inc     a:c
        bne     done
        inc     a:c+2
done:
.endmacro

_CalcHeight:
        COUNT   _oo2_hcalls
        lda     a:_viewcos+2
        sta     fb_bh
        lda     a:_xintercept   ; gx
        sec
        sbc     a:_viewx
        pha
        lda     a:_xintercept+2
        sbc     a:_viewx+2
        tax
        pla
        ldy     a:_viewcos
        jsr     fbf
        sta     ch_l
        stx     ch_h
        lda     a:_viewsin+2
        sta     fb_bh
        lda     a:_yintercept   ; gy
        sec
        sbc     a:_viewy
        pha
        lda     a:_yintercept+2
        sbc     a:_viewy+2
        tax
        pla
        ldy     a:_viewsin
        jsr     fbf
        sta     ch_yl             ; gyt
        stx     ch_yh
        lda     ch_l            ; nx = gxt - gyt
        sec
        sbc     ch_yl
        sta     ch_l
        lda     ch_h
        sbc     ch_yh
        sta     ch_h
        lda     ch_l            ; nx < mindist, signed: nx - mindist's sign, corrected for overflow
        cmp     a:_mindist
        lda     ch_h
        sbc     a:_mindist+2
        bvc     :+
        eor     #$8000
:       bpl     chdiv
        COUNT   _oo2_hclamp
        lda     a:_mindist
        sta     ch_l
        lda     a:_mindist+2
        sta     ch_h
chdiv:  lda     ch_l+1          ; (int)(nx >> 8): bits 8 to 23
        sta     dv_d
        lda     a:_heightnumerator
        ldx     a:_heightnumerator+2
        jsr     idiv
        bcc     :+
        rtl                     ; the quotient, in A
:       COUNT   _oo2_hcdiv
        lda     dv_d            ; the C's, for the rest
        pha
        lda     a:_heightnumerator
        ldx     a:_heightnumerator+2
        jsl     f:_OO2_IDivC
        ply
        rtl

; FixedByFrac (a, b), from C
_FixedByFrac:
        pha
        lda     8,s             ; b's high word: its sign
        sta     fb_bh
        lda     6,s             ; its fraction
        tay
        pla
        jsr     fbf
        rtl

; OO2_IDiv (num, div), from C: the fast divide, or the C's
_OO2_IDiv:
        pha
        lda     6,s
        sta     dv_d
        pla
        jsr     idiv
        bcc     :+
        COUNT   _oo2_divfast
        rtl
:       COUNT   _oo2_divc
        jml     f:_OO2_IDivC    ; num still in A and X, div at 4,s: the C answers the caller

; fbf: FixedByFrac (a, b), a in A (low) and X (high), b's fraction in Y and its high word in fb_bh. Returns it in A
; and X.
fbf:    sty     mp_p
        pha
        txa
        eor     fb_bh
        sta     mp_s            ; bit 15: the result's sign
        pla
        cpx     #$8000
        bcc     :+
        eor     #$FFFF          ; the magnitude: 0 - a
        clc
        adc     #1
        tay
        txa
        eor     #$FFFF
        adc     #0
        tax
        tya
:       jmp     mpmag

; idiv: num in A (low) and X (high), the divisor in dv_d. If num >= 0, dv_d > 0 and num's high word < dv_d, returns
; with the carry set, the quotient in A and the remainder in X; else with the carry clear, and A and X as given.
idiv:   cpx     #$8000
        bcs     idno            ; num < 0
        cpx     dv_d
        bcs     idno            ; its high word >= dv_d, unsigned: so dv_d = 0 is refused too
        ldy     dv_d
        cpy     #$8000
        bcs     idno            ; dv_d negative
        sta     dv_q
        txa                     ; the remainder so far: the high word, less than dv_d
        ldy     #16
idbit:  asl     dv_q            ; the next bit of num into the remainder; a 0 into the quotient
        rol     a               ; dv_d < $8000, so the remainder fits 16 bits
        cmp     dv_d
        bcc     :+
        sbc     dv_d
        inc     dv_q            ; the quotient's new bit
:       dey
        bne     idbit
        tax
        lda     dv_q
        sec
        rts
idno:   clc
        rts

; mulpartial: MulPartial (step, partial), the step in A (low) and X (high), the partial in Y: |step| * partial >> 16,
; modulo 2^32, then 0 - that if the step is negative. Returns it in A (low) and X (high).
mulpartial:
        sty     mp_p
        stx     mp_s
        cpx     #$8000
        bcc     :+
        eor     #$FFFF          ; the magnitude: 0 - step
        clc
        adc     #1
        tay
        txa
        eor     #$FFFF
        adc     #0
        tax
        tya
:
mpmag:  sta     mp_l            ; fbf joins here, with the magnitude
        txa
        beq     mpz             ; |step| < 1.0: the high word's product is 0
        ldx     mp_p            ; high word * partial: all 32 bits
        jsr     mul16
        sta     mp_rl
        stx     mp_rh
        bra     mplo
mpz:    stz     mp_rl
        stz     mp_rh
mplo:   lda     mp_l            ; low word * partial: its high 16 bits, added in
        ldx     mp_p
        jsr     mul16
        txa
        clc
        adc     mp_rl
        sta     mp_rl
        lda     mp_rh
        adc     #0
        sta     mp_rh
        lda     mp_s            ; a negative step: 0 - the product
        bpl     :+
        lda     #0
        sec
        sbc     mp_rl
        sta     mp_rl
        lda     #0
        sbc     mp_rh
        sta     mp_rh
:       lda     mp_rl
        ldx     mp_rh
        rts

; MUL8 x2, y2: A = x * y, the factors 0 to 255, each given doubled (a table offset) at x2 and y2:
; q(x + y) - q(|x - y|). Changes X.
.macro  MUL8    x2, y2
        .local  pos
        lda     x2
        sec
        sbc     y2
        bcs     pos
        eor     #$FFFF
        inc     a
pos:    tax
        lda     f:QSQ,x
        sta     m_t
        lda     x2
        clc
        adc     y2
        tax
        lda     f:QSQ,x
        sec
        sbc     m_t
.endmacro

; mul16: A * X, 16 bits by 16, unsigned: the 32-bit product, its low word in A and its high word in X. Changes Y.
mul16:
        tay
        and     #$00FF
        asl     a
        sta     m_a2l
        tya
        xba
        and     #$00FF
        asl     a
        sta     m_a2h
        txa
        and     #$00FF
        asl     a
        sta     m_b2l
        txa
        xba
        and     #$00FF
        asl     a
        sta     m_b2h
        MUL8    m_a2l, m_b2l
        sta     m_p0
        MUL8    m_a2l, m_b2h
        sta     m_p2
        lda     m_a2h
        beq     m16short        ; a < 256: aH*bL and aH*bH are 0
        MUL8    m_a2h, m_b2l
        sta     m_p1
        MUL8    m_a2h, m_b2h
        sta     m_p3
        lda     m_p1            ; mid = aH*bL + aL*bH, 17 bits; the product is p0 + mid << 8 + p3 << 16
        clc
        adc     m_p2
        sta     m_mid
        lda     #0
        rol     a
        sta     m_mid+2
        lda     m_mid           ; the low word: p0 + (mid & 255) << 8
        xba
        and     #$FF00
        clc
        adc     m_p0
        tay
        lda     m_mid+1         ; the high word: p3 + mid >> 8 (its carry in m_mid+2) + the low word's carry
        adc     m_p3
        tax
        tya
        rts
m16short:                       ; p0 + aL*bH << 8
        lda     m_p2
        xba
        and     #$FF00
        clc
        adc     m_p0
        tay
        lda     m_p2
        xba
        and     #$00FF
        adc     #0
        tax
        tya
        rts

; --- DrawScaleds's steps and ThreeDRefresh's clear (W6, #15: the owner's decisions on the plan in comment 9959) ---
; Each gives exactly what its C reference gives: the functions of id's lines in WL_DRAW.C, named OO2_TransformC,
; OO2_SeenNearC, OO2_NextStaticC and OO2_FarthestC on the card, and for the clear id's memset; -oocasttest compares
; them. id's C calls these: TransformActor and TransformTile OO2_Transform, DrawScaleds the other three, and
; ThreeDRefresh OO2_ClearSpotvis.
;
;   int OO2_Transform(fixed gx, fixed gy, fixed size);   gx in A and X, gy at 4,s, size at 8,s; 0 if too close
;   int OO2_SeenNear(unsigned spotloc);                  spotloc in A: 1 if seen, else 0
;   statobj_t *OO2_NextStatic(statobj_t *statptr);       the pointer in A (low) and X (high), and back the same
;   void OO2_Farthest(void);                             over vislist to visptr: sets farthest and visstep
;   void OO2_ClearSpotvis(void);                         spotvis's 4,096 bytes to 0
;
; OO2_Transform: nx = FixedByFrac (gx, viewcos) - FixedByFrac (gy, viewsin) - size and ny = FixedByFrac (gy, viewcos)
; + FixedByFrac (gx, viewsin), by fbf, into oo2_nx and oo2_ny. If nx < mindist, signed, the height oo2_vh is 0 and it
; returns 0, oo2_vx untouched. Else oo2_vx = centerx + ny * scale / nx, as C's longs give it: the product's low 32
; bits (|ny| times scale by mul16, the low word's product and the high word's low 16 bits, then the sign put back),
; then divided by nx truncating toward zero: the magnitude's quotient, as many bits as it has, then the sign. nx is
; at least mindist, positive in id's game (0x5800); the divide takes nx as unsigned. Then oo2_vh is heightnumerator
; / (int)(nx >> 8), the quotient's low word, by idiv, or the C's (OO2_IDivC) for what idiv refuses, as CalcHeight does.
; It returns 1.
; OO2_SeenNear: spotvis at spotloc, or at a neighbour whose tilemap is 0, in id's order: -1, +1, -65, -64, -63, +65,
; +64 and +63; the bytes are read in the data bank at spotloc's offsets, as the C reads them. First the nine cells'
; spotvis by six words (each row's three by two that overlap): if all are 0, as for most actors, the answer is 0.
; OO2_NextStatic: from statptr up to laststatobj, the first whose shapenum is not -1 and whose *visspot is not 0, or
; laststatobj; statobjlist is a block off the data bank, read through the pointer in r0, visspot's through r1.
; OO2_Farthest: the first of vislist to visptr whose viewheight is less than all before it and than 32000, signed, as
; id's least; vislist is in the data bank, walked by its offset in X.
; Each counts its paths, 32 bits each, for -oocasttest.

        .segment "BSS"
tx_p:   .res    4               ; OO2_Transform: gyt, then the product, its magnitude, then the remainder
tx_s:   .res    2               ;   ny's sign, then the product's
tx_t:   .res    2               ;   twice the divisor's high word
_oo2_dpaths:                    ; the paths, in this order (drawtest.c's names)
_oo2_xcalls:    .res    4       ; OO2_Transform's calls,
_oo2_xclose:    .res    4       ;   too close,
_oo2_xneg:      .res    4       ;   a negative product,
_oo2_xzero:     .res    4       ;   a quotient of 0 (|product| < nx),
_oo2_xbig:      .res    4       ;   scale's high word not 0,
_oo2_xcdiv:     .res    4       ;   the height by the C's divide
_oo2_near:      .res    44      ; OO2_SeenNear's answers: seen by the tile itself, by each neighbour in id's order,
                                ;   not (a seen neighbour a wall), or none of the nine seen
_oo2_sfound:    .res    4       ; OO2_NextStatic's: a static returned,
_oo2_sdel:      .res    4       ;   a deleted one passed,
_oo2_sunseen:   .res    4       ;   an unseen one passed,
_oo2_send:      .res    4       ;   laststatobj returned
_oo2_fcalls:    .res    4       ; OO2_Farthest's calls,
_oo2_fnew:      .res    4       ;   each new least,
_oo2_fnone:     .res    4       ;   none below 32000: farthest kept
_oo2_clears:    .res    4       ; OO2_ClearSpotvis's calls

; In the direct page's scratch registers, which a call to C may change: OO2_Transform's gx, gy, size and a product
; kept, until ny is made; then |ny|, the divisor shifted and the quotient. OO2_Farthest's least, farthest and found.
tx_gx   = r0
tx_gy   = r1
tx_sz   = r2
tx_a    = r3
tx_d    = r0
tx_q    = r1
tx_m    = r2
fr_l    = r0
fr_f    = r0+2
fr_n    = r1

        .segment "CODE"

; NEG32 v: v = 0 - v, 32 bits
.macro  NEG32   v
        lda     #0
        sec
        sbc     v
        sta     v
        lda     #0
        sbc     v+2
        sta     v+2
.endmacro

_OO2_Transform:
        COUNT   _oo2_xcalls
        sta     tx_gx
        stx     tx_gx+2
        lda     4,s
        sta     tx_gy
        lda     6,s
        sta     tx_gy+2
        lda     8,s
        sta     tx_sz
        lda     10,s
        sta     tx_sz+2
        lda     a:_viewcos+2    ; gxt = FixedByFrac (gx, viewcos)
        sta     fb_bh
        ldy     a:_viewcos
        lda     tx_gx
        ldx     tx_gx+2
        jsr     fbf
        sta     tx_a
        stx     tx_a+2
        lda     a:_viewsin+2    ; gyt = FixedByFrac (gy, viewsin)
        sta     fb_bh
        ldy     a:_viewsin
        lda     tx_gy
        ldx     tx_gy+2
        jsr     fbf
        sta     tx_p
        stx     tx_p+2
        lda     tx_a            ; nx = gxt - gyt - size
        sec
        sbc     tx_p
        tay
        lda     tx_a+2
        sbc     tx_p+2
        tax
        tya
        sec
        sbc     tx_sz
        sta     a:_oo2_nx
        txa
        sbc     tx_sz+2
        sta     a:_oo2_nx+2
        lda     a:_viewsin+2    ; gxt = FixedByFrac (gx, viewsin)
        sta     fb_bh
        ldy     a:_viewsin
        lda     tx_gx
        ldx     tx_gx+2
        jsr     fbf
        sta     tx_a
        stx     tx_a+2
        lda     a:_viewcos+2    ; gyt = FixedByFrac (gy, viewcos)
        sta     fb_bh
        ldy     a:_viewcos
        lda     tx_gy
        ldx     tx_gy+2
        jsr     fbf
        clc                     ; ny = gyt + gxt
        adc     tx_a
        sta     a:_oo2_ny
        txa
        adc     tx_a+2
        sta     a:_oo2_ny+2
        lda     a:_oo2_nx       ; nx < mindist, signed
        cmp     a:_mindist
        lda     a:_oo2_nx+2
        sbc     a:_mindist+2
        bvc     :+
        eor     #$8000
:       bpl     txfar
        COUNT   _oo2_xclose
        stz     a:_oo2_vh
        lda     #0
        rtl
txfar:  lda     a:_oo2_ny+2     ; |ny|, its sign kept
        sta     tx_s
        sta     tx_m+2
        lda     a:_oo2_ny
        sta     tx_m
        lda     tx_s
        bpl     :+
        NEG32   tx_m
:       lda     tx_m            ; the product's low 32 bits: |ny|'s low word * scale's low word,
        ldx     a:_scale
        jsr     mul16
        sta     tx_p
        stx     tx_p+2
        ldx     tx_m+2          ;   + its high word * scale's low word << 16,
        beq     :+
        lda     a:_scale
        jsr     mul16
        clc
        adc     tx_p+2
        sta     tx_p+2
:       lda     a:_scale+2      ;   + |ny|'s low word * scale's high word << 16
        beq     :+
        COUNT   _oo2_xbig
        ldx     tx_m
        jsr     mul16
        clc
        adc     tx_p+2
        sta     tx_p+2
:       lda     tx_s            ; ny's sign back: the product ny * scale as C's longs give it
        bpl     :+
        NEG32   tx_p
:       lda     tx_p+2          ; its sign, kept for the quotient's, and its magnitude
        sta     tx_s
        bpl     :+
        COUNT   _oo2_xneg
        NEG32   tx_p
:       stz     tx_q
        stz     tx_q+2
        lda     tx_p            ; |product| < nx: the quotient is 0
        cmp     a:_oo2_nx
        lda     tx_p+2
        sbc     a:_oo2_nx+2
        bcs     :+
        COUNT   _oo2_xzero
        bra     txsum
:       lda     a:_oo2_nx       ; the divisor shifted up while twice it is still no more than |product|
        sta     tx_d
        lda     a:_oo2_nx+2
        sta     tx_d+2
        ldx     #1              ; the quotient's bits
txal:   lda     tx_d+2
        bmi     txdiv           ; twice it would not fit 32 bits
        lda     tx_d            ; twice it, in Y and tx_t
        asl     a
        tay
        lda     tx_d+2
        rol     a
        sta     tx_t
        sty     tx_a
        lda     tx_p            ; |product| < twice it: shifted far enough
        sec
        sbc     tx_a
        lda     tx_p+2
        sbc     tx_t
        bcc     txdiv
        sty     tx_d
        lda     tx_t
        sta     tx_d+2
        inx
        bra     txal
txdiv:  asl     tx_q            ; a bit at a time: the quotient's next bit is 1 if the remainder holds the divisor
        rol     tx_q+2
        lda     tx_p
        sec
        sbc     tx_d
        tay
        lda     tx_p+2
        sbc     tx_d+2
        bcc     :+
        sta     tx_p+2
        sty     tx_p
        inc     tx_q
:       lsr     tx_d+2
        ror     tx_d
        dex
        bne     txdiv
txsum:  lda     tx_q            ; oo2_vx = centerx + the quotient's low word, its sign the product's
        ldx     tx_s
        bpl     :+
        eor     #$FFFF
        inc     a
:       clc
        adc     a:_centerx
        sta     a:_oo2_vx
        lda     a:_oo2_nx+1     ; oo2_vh = heightnumerator / (int)(nx >> 8): bits 8 to 23
        sta     dv_d
        lda     a:_heightnumerator
        ldx     a:_heightnumerator+2
        jsr     idiv
        bcs     :+
        COUNT   _oo2_xcdiv
        lda     dv_d            ; the C's, for the rest
        pha
        lda     a:_heightnumerator
        ldx     a:_heightnumerator+2
        jsl     f:_OO2_IDivC
        ply
:       sta     a:_oo2_vh
        lda     #1
        rtl

; NEAR o, k: seen if spotvis at spotloc + o is not 0 and tilemap there is, the answer counted as k's. X holds
; spotloc - 65, so o + 65 is 0 to 130
.macro  NEAR    o, k
        .local  no
        lda     a:.loword(_spotvis+(65+(o))),x
        beq     no
        lda     a:.loword(_tilemap+(65+(o))),x
        bne     no
        ldx     #k*4
        jmp     seen
no:
.endmacro

; X is spotloc - 65, the first of the nine cells, and every displacement is 0 to 130 from it: absolute,X adds X to a
; 16-bit base with a carry into the bank, so a negative displacement from spotvis or tilemap would leave the data
; bank if either array sat below offset 65 of it, where the C's pointer arithmetic stays in the bank. An actor is
; never on the map's edge (spotloc is 65 to 4,030, as -oocasttest gives it), so X is never negative.
_OO2_SeenNear:
        sec
        sbc     #65
        tax
        lda     a:_spotvis+64,x ; the nine cells' spotvis, a word at a time: all 0, unseen
        ora     a:_spotvis+65,x
        ora     a:_spotvis+0,x
        ora     a:_spotvis+1,x
        ora     a:_spotvis+128,x
        ora     a:_spotvis+129,x
        bne     :+
        ldx     #10*4
        inc     a:_oo2_near,x
        bne     snno
        inc     a:_oo2_near+2,x
snno:   lda     #0
        rtl
:       sep     #$20
        .a8
        lda     a:_spotvis+65,x
        beq     :+
        ldx     #0
        jmp     seen
:       NEAR    -1, 1
        NEAR    1, 2
        NEAR    -65, 3
        NEAR    -64, 4
        NEAR    -63, 5
        NEAR    65, 6
        NEAR    64, 7
        NEAR    63, 8
        rep     #$20
        .a16
        ldx     #9*4
        inc     a:_oo2_near,x
        bne     :+
        inc     a:_oo2_near+2,x
:       lda     #0
        rtl
seen:   rep     #$20
        .a16
        inc     a:_oo2_near,x
        bne     :+
        inc     a:_oo2_near+2,x
:       lda     #1
        rtl

; statobj_t: tilex and tiley (2 bytes), visspot (a 4-byte pointer), shapenum, flags and itemnumber: 10 bytes
ST_VIS  = 2
ST_SHAPE = 6
ST_SIZE = 10

_OO2_NextStatic:
        sta     r0
        stx     r0+2
nsnext: lda     r0              ; statptr != laststatobj
        cmp     a:_laststatobj
        bne     :+
        lda     r0+2
        cmp     a:_laststatobj+2
        beq     nsend
:       ldy     #ST_SHAPE
        lda     [r0],y
        cmp     #$FFFF
        beq     nsdel           ; deleted
        ldy     #ST_VIS
        lda     [r0],y
        sta     r1
        iny
        iny
        lda     [r0],y
        sta     r1+2
        lda     [r1]
        and     #$00FF
        beq     nsunseen        ; not seen
        COUNT   _oo2_sfound
        lda     r0
        ldx     r0+2
        rtl
nsdel:  COUNT   _oo2_sdel
        bra     nsstep
nsunseen:
        COUNT   _oo2_sunseen
nsstep: lda     r0              ; statptr++
        clc
        adc     #ST_SIZE
        sta     r0
        bcc     nsnext
        inc     r0+2
        bra     nsnext
nsend:  COUNT   _oo2_send
        lda     r0
        ldx     r0+2
        rtl

; visobj_t: viewx, viewheight and shapenum: 6 bytes
VO_HEIGHT = 2
VO_SIZE = 6

_OO2_Farthest:
        COUNT   _oo2_fcalls
        lda     #32000          ; least
        sta     fr_l
        stz     fr_n
        ldx     #.loword(_vislist)
        bra     frtest
frloop: lda     a:VO_HEIGHT,x   ; height < least, signed
        sec
        sbc     fr_l
        bvc     :+
        eor     #$8000
:       bpl     frstep
        COUNT   _oo2_fnew
        lda     a:VO_HEIGHT,x
        sta     fr_l
        stx     fr_f
        inc     fr_n
frstep: txa
        clc
        adc     #VO_SIZE
        tax
frtest: cpx     a:_visptr       ; visstep < visptr: both in vislist, in the data bank
        bcc     frloop
        stx     a:_visstep
        lda     #^_vislist
        sta     a:_visstep+2
        lda     fr_n
        bne     :+
        COUNT   _oo2_fnone
        rtl
:       lda     fr_f
        sta     a:_farthest
        lda     #^_vislist
        sta     a:_farthest+2
        rtl

; OO2_ClearSpotvis: 32 bytes a pass, from the top
_OO2_ClearSpotvis:
        COUNT   _oo2_clears
        ldx     #64*64-32
:       stz     a:_spotvis,x
        stz     a:_spotvis+2,x
        stz     a:_spotvis+4,x
        stz     a:_spotvis+6,x
        stz     a:_spotvis+8,x
        stz     a:_spotvis+10,x
        stz     a:_spotvis+12,x
        stz     a:_spotvis+14,x
        stz     a:_spotvis+16,x
        stz     a:_spotvis+18,x
        stz     a:_spotvis+20,x
        stz     a:_spotvis+22,x
        stz     a:_spotvis+24,x
        stz     a:_spotvis+26,x
        stz     a:_spotvis+28,x
        stz     a:_spotvis+30,x
        txa
        sec
        sbc     #32
        tax
        bpl     :-
        rtl

; q(n) = floor(n * n / 4) for n from 0 to 510: x * y = q(x + y) - q(|x - y|) for x and y from 0 to 255
QSQ:
        .repeat 511, n
        .word   (n * n) / 4
        .endrepeat
