; OO2_CrcOf in 65816 assembly, to oocc's LARGE convention (oocc spec/abi-65816.md, sections 1-6 and 9), as DOOM's
; src/oo2/fixed.s is written (W4, #13, the owner's decision 3): zlib's CRC-32 of a buffer, the reflected polynomial
; $EDB88320, starting from all ones and inverted at the end. It gives exactly what its C reference gives,
; src/port/crc.c's OO2_CrcOf, which on the card is named OO2_CrcOfC; -oocrctest (src/oo2/crctest.c) compares the two
; on the card, and the host build runs the C.
;
;   uint32_t OO2_CrcOf(const void *p, uint16_t n);   p in A (low) and X (bank), n at 4,s; the CRC in A (low) and X.
;
; The C's way, byte for byte: the CRC so far in two halves, lo and hi, and its table in two halves of 16 bits, so that
; each byte is 16-bit work. For each byte b, with i = (lo ^ b) & 255:
;     lo = (lo >> 8 | hi << 8) ^ tlo[i]          hi = (hi >> 8) ^ thi[i]
; The CRC is kept in the direct page as 4 bytes, C0 the lowest, with a 0 above them: so lo >> 8 | hi << 8 is the word
; at C0+1, and hi >> 8 the word at C0+3. The buffer is read through [P],y, one byte a step: each step reads the word
; at y, uses its low byte and steps Y by one. The word read keeps the loop in 16 bits, with no change of width a byte;
; the next byte, which it reads too, is still in the buffer. The last byte is read alone, in 8 bits, so nothing past
; the buffer's end is read. [P],y carries into the bank, but no C object crosses a bank (the ABI's 9.3), so a buffer
; never needs it.
;
; The table is made here, by the assembler, from the polynomial, as crc.c's crctable makes it, and is in this file's
; code bank, read with long addressing (f:): none of it is in the data bank.

        .setcpu "65816"
        .a16
        .i16
        .smart  off

        .export _OO2_CrcOf

        .include "oocc816.inc"
        .forceimport __oocc_model_large ; LARGE only: refused at link beside another model (oocc spec 9.1)

P       = r0                    ; the buffer: 24 bits, for [P],y
C0      = r1                    ; the CRC so far, inverted: C0 to C0+3, low byte first
ZERO    = r2                    ; 0: the byte above the CRC, so that the word at C0+3 is hi >> 8
LAST    = r3                    ; n - 1: the offset of the last byte, which is read alone

POLY    = $EDB88320

        .segment "CODE"

; ONE: one byte of the CRC, the byte in A's low byte (its high byte any): i = (lo ^ b) & 255, then lo and hi.
.macro  ONE
        eor     C0
        and     #$00FF
        asl     a
        tax                     ; 2i: the tables' entries are words
        lda     C0+1            ; lo >> 8 | hi << 8
        eor     f:tlo,x
        sta     C0
        lda     C0+3            ; hi >> 8: C0+3, then ZERO's first byte
        eor     f:thi,x
        sta     C0+2
.endmacro

_OO2_CrcOf:
        sta     P
        stx     P+2
        lda     #$FFFF
        sta     C0
        sta     C0+2
        stz     ZERO
        lda     4,s             ; n
        beq     done            ; no bytes: the CRC of nothing, 0
        dec     a
        sta     LAST
        ldy     #0
        cpy     LAST
        beq     last            ; one byte: only the last
step:   lda     [P],y           ; the word at y: byte y, and y + 1, still in the buffer
        ONE
        iny
        cpy     LAST
        bne     step
last:   sep     #$20            ; the last byte alone
        .a8
        lda     [P],y
        rep     #$20
        .a16
        ONE
done:   lda     C0+2            ; the CRC, inverted back: X its high word, A its low
        eor     #$FFFF
        tax
        lda     C0
        eor     #$FFFF
        rtl

; The table: entry i is the CRC of the byte i, by eight shifts, crc.c's crctable. ca65's numbers are 32 bits and
; signed, and its >> keeps the sign, so each shift takes the sign bit off.
.macro  TABLE   half
        .repeat 256, i
c       .set    i
        .repeat 8
        .if     c & 1
c       .set    ((c >> 1) & $7FFFFFFF) ^ POLY
        .else
c       .set    (c >> 1) & $7FFFFFFF
        .endif
        .endrepeat
        .word   (c >> (16 * half)) & $FFFF
        .endrepeat
.endmacro

tlo:    TABLE   0               ; the entries' low halves, 256 words
thi:    TABLE   1               ; and their high halves
