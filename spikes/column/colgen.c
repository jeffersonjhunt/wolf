/* S2: the scaled column's C reference, and the generator of its 65816 scalers (col.h). Built for the OO-2 and for
 * the host: the host's check (hostcheck.c) runs the generated code in a model of its five instructions. */
#include <stdlib.h>
#include <string.h>
#include "col.h"
#ifdef __OODOS__
#include <os.h>
#endif

/* id's BuildCompScale, as the pixels it draws: step = (h << 16) / 64, so fix >> 16 after s steps is (s * h) >> 6.
 * s * h is at most 64 * COL_MAXH = 32,768, which fits oocc's 16-bit unsigned. */
void col_ref(uint8_t *dest, unsigned pitch, const uint8_t *tex, unsigned h, unsigned vh)
{
    int top = ((int)vh - (int)h) / 2;   /* id's toppix */
    int start, end, p;
    unsigned src;
    uint8_t c;

    for (src = 0; src < COL_TEXELS; ++src) {
        start = (int)((src * h) >> 6) + top;
        end = (int)(((src + 1u) * h) >> 6) + top;
        if (start == end || end < 0 || start >= (int)vh)
            continue;
        c = tex[src];
        for (p = start; p < end; ++p) {
            if (p >= (int)vh)
                break;          /* off the bottom of the view */
            if (p < 0)
                continue;       /* not into the view yet */
            dest[(unsigned)p * pitch] = c;
        }
    }
}

unsigned col_norm(const struct colset *s, unsigned h)
{
    h &= ~1u;
    if (h == 0)
        h = 2;
    if (h > s->hmax)
        h = s->hmax;
    return h;
}

void col_draw_c(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s)
{
    col_ref(dest, s->pitch, tex, col_norm(s, h), s->vh);
}

/* The same walk as col_ref's, emitting code in place of the stores:
 *   LDY #src (A0 lo hi), or INY (C8) when Y is src - 1;  LDA [COL_TEXDP],Y (B7 dp): the texel, once
 *   STA off,X (9D lo hi), off = row * pitch: once a row it fills
 *   RTL (6B) at the end. */
#define EMIT(b) do { if (out) out[n] = (uint8_t)(b); ++n; } while (0)

unsigned col_gen(uint8_t *out, unsigned h, unsigned vh, unsigned pitch)
{
    int top = ((int)vh - (int)h) / 2;
    int start, end, p, y = -2;
    unsigned src, n = 0, off;

    for (src = 0; src < COL_TEXELS; ++src) {
        start = (int)((src * h) >> 6) + top;
        end = (int)(((src + 1u) * h) >> 6) + top;
        if (start == end || end < 0 || start >= (int)vh)
            continue;
        if (y == (int)src - 1) {
            EMIT(0xC8);
        } else {
            EMIT(0xA0);
            EMIT(src);
            EMIT(0);
        }
        y = (int)src;
        EMIT(0xB7);
        EMIT(COL_TEXDP);
        for (p = start; p < end; ++p) {
            if (p >= (int)vh)
                break;
            if (p < 0)
                continue;
            off = (unsigned)p * pitch;
            EMIT(0x9D);
            EMIT(off & 255u);
            EMIT((off >> 8) & 255u);
        }
    }
    EMIT(0x6B);
    return n;
}

/* A block of code: on the OO-2, 255 pages within one bank (the PC wraps within its bank, so no scaler may cross
 * one); on the host, as much from malloc. */
#define BLOCK 65280u

static uint8_t *getblock(void)
{
#ifdef __OODOS__
    void *a;
    if (mem_alloc(BLOCK / MEM_PAGE, 0, 0, &a) != 0)
        return NULL;
    return (uint8_t *)a;
#else
    return (uint8_t *)malloc(BLOCK);
#endif
}

void col_free(struct colset *s)
{
    unsigned i;
    for (i = 0; i < s->nblock; ++i) {
#ifdef __OODOS__
        mem_free(s->block[i]);
#else
        free(s->block[i]);
#endif
    }
    memset(s, 0, sizeof *s);
}

int col_init(struct colset *s, unsigned pitch, unsigned vh, unsigned hmax)
{
    unsigned h, size, used = BLOCK;
    uint8_t *b = NULL;

    memset(s, 0, sizeof *s);
    if (hmax > COL_MAXH)
        hmax = COL_MAXH;
    s->hmax = (uint16_t)(hmax & ~1u);
    s->pitch = (uint16_t)pitch;
    s->vh = (uint16_t)vh;
    for (h = 2; h <= s->hmax; h += 2) {
        size = col_gen(NULL, h, vh, pitch);
        if (size > BLOCK - used) {      /* (used + size could pass 16 bits) */
            if (s->nblock == COL_BLOCKS || (b = getblock()) == NULL) {
                col_free(s);
                return 1;
            }
            s->block[s->nblock++] = b;
            used = 0;
        }
        s->scaler[h / 2u] = b + used;
        col_gen(b + used, h, vh, pitch);
        used += size;
        s->bytes += size;
    }
    return 0;
}
