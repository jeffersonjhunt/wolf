/* S2 on the host: the C reference against id's BuildCompScale as written, and the generated 65816 code, run in a
 * model of its five instructions, against the reference. Every even height 2 to COL_MAXH, at several view heights
 * and both pitches (320, a linear screen; 16, the tile layer's column). Prints "hostcheck: PASS" or fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "col.h"

#define GUARD 0xA5
#define ROWS 260u               /* the most a view is here, and room below it */

static uint8_t tex[COL_TEXELS];
static uint8_t want[ROWS * 320u], got[ROWS * 320u];
static unsigned long checks, drawn, failed;

/* id's BuildCompScale (WL_SCALE.C), its walk kept as written, storing the texel where id's code stores it. */
static void idscale(uint8_t *dest, unsigned pitch, unsigned height, unsigned viewheight)
{
    long fix = 0, step = ((long)height << 16) / 64;
    int toppix = ((int)viewheight - (int)height) / 2, startpix, endpix;
    unsigned src;

    for (src = 0; src <= 64; src++) {
        startpix = (int)(fix >> 16);
        fix += step;
        endpix = (int)(fix >> 16);
        startpix += toppix;
        endpix += toppix;
        if (startpix == endpix || endpix < 0 || startpix >= (int)viewheight || src == 64)
            continue;
        for (; startpix < endpix; startpix++) {
            if (startpix >= (int)viewheight)
                break;
            if (startpix < 0)
                continue;
            dest[(unsigned)startpix * pitch] = tex[src];
        }
    }
}

/* The generated code, run: A, X and Y as the 65816's (A 8 bits, X and Y 16), memory the buffer at offset 0, and the
 * texture pointer as COL_TEXDP's. Fails on any other byte, and on a store outside the buffer. */
static int run(const uint8_t *code, unsigned n, uint8_t *mem, unsigned len, unsigned x)
{
    unsigned pc = 0, y = 0, off;
    uint8_t a = 0;
    for (;;) {
        if (pc >= n) return 0;
        switch (code[pc]) {
        case 0xA0: y = code[pc + 1] | (code[pc + 2] << 8); pc += 3; break;
        case 0xC8: y = (y + 1) & 0xFFFFu; pc += 1; break;
        case 0xB7:
            if (code[pc + 1] != COL_TEXDP || y >= COL_TEXELS) return 0;
            a = tex[y]; pc += 2; break;
        case 0x9D:
            off = (code[pc + 1] | (code[pc + 2] << 8)) + x;
            if (off >= len) return 0;
            mem[off] = a; pc += 3; break;
        case 0x6B: return pc + 1 == n;
        default: return 0;
        }
    }
}

static void fail(const char *what, unsigned h, unsigned vh, unsigned pitch)
{
    if (failed++ < 10)
        printf("hostcheck: FAIL %s: height %u, view %u, pitch %u\n", what, h, vh, pitch);
}

int main(void)
{
    static const unsigned vhs[] = { 200, 160, 152, 120, 64, 2 };
    static const unsigned pitches[] = { 320, 16 };
    static uint8_t code[4096];
    unsigned i, v, p, h, vh, pitch, n, x, col = 3, len, maxcode = 0, colours = 0;
    unsigned long total;
    unsigned seen[256] = { 0 };

    for (i = 0; i < COL_TEXELS; ++i) tex[i] = (uint8_t)(i * 4u + 2u);    /* 64 even colours: none is GUARD */
    for (v = 0; v < sizeof vhs / sizeof vhs[0]; ++v)
        for (p = 0; p < 2; ++p) {
            vh = vhs[v];
            pitch = pitches[p];
            len = ROWS * pitch;
            total = 0;
            for (h = 2; h <= COL_MAXH; h += 2) {
                memset(want, GUARD, len);
                memset(got, GUARD, len);
                idscale(want + col, pitch, h, vh);
                col_ref(got + col, pitch, tex, h, vh);
                ++checks;
                if (memcmp(want, got, len) != 0) fail("col_ref against id's", h, vh, pitch);
                for (x = 0; x < len; ++x)                               /* what was drawn: the column, in the view */
                    if (got[x] != GUARD) {
                        if (x % pitch != col || x / pitch >= vh) fail("a store outside the column", h, vh, pitch);
                        ++drawn;
                        if (!seen[got[x]]++) ++colours;
                    }
                n = col_gen(NULL, h, vh, pitch);
                if (n > sizeof code || col_gen(code, h, vh, pitch) != n) { fail("col_gen's size", h, vh, pitch); continue; }
                if (n > maxcode) maxcode = n;
                total += n;
                memset(got, GUARD, len);
                ++checks;
                if (!run(code, n, got, len, col)) fail("the generated code ran wrong", h, vh, pitch);
                else if (memcmp(want, got, len) != 0) fail("the generated code against col_ref", h, vh, pitch);
            }
            if (pitch == 320u)
                printf("hostcheck: view %3u: the scalers for heights 2-%u: %lu bytes\n", vh, COL_MAXH, total);
        }
    /* A check that compared nothing fails: it must have drawn many pixels, in all 64 colours. */
    for (i = 0; i < COL_TEXELS; ++i) if (!seen[tex[i]]) printf("missing texel %u\n", i);
    if (drawn < 100000UL || colours != COL_TEXELS) { printf("hostcheck: FAIL drew %lu pixels, %u colours\n", drawn, colours); return 1; }
    printf("hostcheck: %lu comparisons, %lu pixels drawn in %u colours, largest scaler %u bytes\n",
           checks, drawn, colours, maxcode);
    if (failed) { printf("hostcheck: FAIL %lu mismatches\n", failed); return 1; }
    printf("hostcheck: PASS\n");
    return 0;
}
