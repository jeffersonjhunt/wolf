/* S2: the scaled column on the OO-2. The assembly (col.s: the generated scalers and the loop) against the C
 * reference (colgen.c) on a 320 x 200 view, then timed. Prints "column: PASS" only if every comparison matched and
 * each compared something; "column: ...: FAIL." if one didn't (oo2-test stops at
 * the text it fails on, so it ends the line). Times are machine time (tm_ms), at the
 * OO-2's 10.23 MHz: 10,230 cycles a millisecond.
 *
 * The frames:
 * - RAM, linear: 320 x 200 at a pitch of 320, each at a bank's start (DOOM's screen as built, D5).
 * - RAM, tile layout: the tile layer's columns of tiles, 20 slots of 200 rows of 16 bytes (pitch 16), one bank.
 * - The card: the tile layer, 320 x 240 shown doubled, 16 x 16 tiles at 8 bits, numbered column by column (DOOM's
 *   spike S2): screen column x is a run of bytes 16 apart, from its slot + (x & 15). The view is rows 20-219.
 *
 * The textures are made here: texel t of texture column c is 1 + (4t + 7c) mod 255, so the 64 of a column all
 * differ, and none is 0, the background. Palette index i is colour $0RGB, R = i >> 4, G = i & 15, B = 5.
 * mktest.py writes column.test, whose pixel checks are the screen's last frame: scene 0 (the first random one),
 * drawn by col_draw into the card. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>
#include "col.h"

#define KHZ 10230UL
#define VW 320u
#define VH 200u
#define HMAX 480u               /* id's tallest at a 320-wide view is 478 (SetupScaling(viewwidth * 1.5)) */
#define TOPROW 20u              /* the view's first row in the 240 of the tile layer */
#define SLOTS 22u
#define SLOT 4096UL
#define COLBYTES 3840UL         /* 240 rows of 16 */
#define TSLOT 3200u             /* the RAM tile frame: 200 rows of 16 */
#define BG 0u
#define SCENES 8u

/* A line to the screen and to COM1: from OODOS 2.13 COM1 is a terminal of its own, so the line goes again as an
 * ESC _ string, which the screen never shows (DOOM's src/oo2/oosay.c; the SDK's starter). */
static void say(const char *fmt, ...)
{
    static char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fputs(buf, stdout);
    fputs("\033_", stdout);
    fputs(buf, stdout);
    fputs("\033\\", stdout);
    fflush(stdout);
}

void col_none(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);  /* col.s: RTL alone */

#define SEED 2463534242UL
static unsigned long rs = SEED;
static unsigned long rnd(void)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs & 0xFFFFFFFFUL;
}

static uint8_t *tex;                    /* 64 texture columns of 64 */
static uint8_t *lin[2], *tram;          /* RAM frames: linear (two), tile layout */
static unsigned long card[20];          /* the card's columns of tiles: each slot's first byte, in the aperture */
static unsigned tilesurf, mapsurf;
static struct colset set320, set16;
static unsigned hs[VW], tcs[VW];        /* a scene: each column's height and texture column */
static unsigned failed;

/* Heights at the edges: the smallest, a texel a row, the view's height and either side, the tallest, and the ones
 * col_norm changes (0, odd, over HMAX). */
static const unsigned edge[] = { 2, 4, 6, 62, 64, 66, 126, 128, 130, 198, 200, 202, 204, 398, 400, 476, 478, 480,
                                 0, 1, 3, 63, 199, 201, 479, 481, 482, 512, 1000 };
#define NEDGE (sizeof edge / sizeof edge[0])

static void scene_fixed(unsigned h)
{
    unsigned x;
    for (x = 0; x < VW; ++x) {
        hs[x] = h;
        tcs[x] = (x * 5u) & 63u;
    }
}

static void scene_random(void)
{
    unsigned x;
    for (x = 0; x < VW; ++x) {
        switch ((unsigned)(rnd() & 3UL)) {
        case 0: hs[x] = edge[(unsigned)(rnd() % NEDGE)]; break;
        case 1: hs[x] = 2u + 2u * (unsigned)(rnd() % 100UL); break;     /* within the view */
        case 2: hs[x] = 2u + 2u * (unsigned)(rnd() % 240UL); break;     /* any of id's */
        default: hs[x] = (unsigned)(rnd() % 1024UL); break;             /* any at all */
        }
        tcs[x] = (unsigned)(rnd() & 63UL);
    }
}

static uint8_t *lincol(uint8_t *f, unsigned x) { return f + x; }
static uint8_t *tcol(unsigned x) { return tram + (x >> 4) * TSLOT + (x & 15u); }
static uint8_t *ccol(unsigned x) { return (uint8_t *)(card[x >> 4] + TOPROW * 16u + (x & 15u)); }

typedef void (*colfn)(uint8_t *, const uint8_t *, unsigned, const struct colset *);

static void draw_lin(colfn f, uint8_t *frame)
{
    unsigned x;
    for (x = 0; x < VW; ++x) f(lincol(frame, x), tex + tcs[x] * 64u, hs[x], &set320);
}
static void draw_tram(colfn f)
{
    unsigned x;
    for (x = 0; x < VW; ++x) f(tcol(x), tex + tcs[x] * 64u, hs[x], &set16);
}
static void draw_card(colfn f)
{
    unsigned x;
    for (x = 0; x < VW; ++x) f(ccol(x), tex + tcs[x] * 64u, hs[x], &set16);
}

static void clear_card(void)
{
    unsigned s;
    for (s = 0; s < 20u; ++s) memset((void *)card[s], BG, (unsigned)COLBYTES);
}
static void copy_card(void)
{
    unsigned s;
    for (s = 0; s < 20u; ++s) col_copy((uint8_t *)(card[s] + TOPROW * 16u), tram + s * TSLOT, TSLOT);
}

/* The pixels a scene draws: each column's height as col_norm makes it, to the view's. */
static unsigned long expect(void)
{
    unsigned x, h;
    unsigned long n = 0;
    for (x = 0; x < VW; ++x) {
        h = col_norm(&set320, hs[x]);
        n += h < VH ? h : VH;
    }
    return n;
}

static unsigned char seen[256];        /* the colours a check has compared */

/* got against want, n bytes; and want must hold the scene's pixels, in many colours, or the check proves nothing. */
static int compare(const char *what, const uint8_t *got, const uint8_t *want, unsigned n, unsigned long *drawn,
                   unsigned *colours)
{
    unsigned i, bad = 0, first = 0;
    for (i = 0; i < n; ++i) {
        if (got[i] != want[i] && bad++ == 0)
            first = i;
        if (want[i] != BG) {
            ++*drawn;
            if (!seen[want[i]]) { seen[want[i]] = 1; ++*colours; }
        }
    }
    if (bad) {
        if (failed++ < 40)
            say("column: bad %s: %u bytes differ, the first at %u: %u, not %u\n", what, bad, first, got[first],
                   want[first]);
        return 0;
    }
    return 1;
}

static void check(const char *what, unsigned long drawn, unsigned colours)
{
    unsigned long e = expect();
    if (drawn != e || colours < 16u) {
        if (failed++ < 40)
            say("column: bad %s compared %lu drawn pixels in %u colours; the scene has %lu\n", what, drawn,
                   colours, e);
    }
}

static void memclr(uint8_t *f) { memset(f, BG, (unsigned)(VW * VH)); }

/* One scene, every way: the generated scalers and the loop against C in linear RAM; the scalers in the card's tile
 * layer and the RAM tile layout against C; and the copy from RAM into the card. */
static void verify(const char *name)
{
    unsigned long drawn;
    unsigned colours, s;
    char what[48];

    memclr(lin[0]); draw_lin(col_draw_c, lin[0]);
    memclr(lin[1]); draw_lin(col_draw, lin[1]);
    drawn = 0; colours = 0; memset(seen, 0, sizeof seen);
    sprintf(what, "%s: col_draw, linear", name);
    if (compare(what, lin[1], lin[0], VW * VH, &drawn, &colours)) check(what, drawn, colours);
    memclr(lin[1]); draw_lin(col_loop, lin[1]);
    drawn = 0; colours = 0; memset(seen, 0, sizeof seen);
    sprintf(what, "%s: col_loop, linear", name);
    if (compare(what, lin[1], lin[0], VW * VH, &drawn, &colours)) check(what, drawn, colours);

    memclr(tram); draw_tram(col_draw_c);
    clear_card(); draw_card(col_draw);
    drawn = 0; colours = 0; memset(seen, 0, sizeof seen);
    sprintf(what, "%s: col_draw, the card", name);
    for (s = 0; s < 20u; ++s)
        if (!compare(what, (uint8_t *)(card[s] + TOPROW * 16u), tram + s * TSLOT, TSLOT, &drawn, &colours)) break;
    if (s == 20u) check(what, drawn, colours);

    clear_card(); copy_card();
    drawn = 0; colours = 0; memset(seen, 0, sizeof seen);
    sprintf(what, "%s: col_copy into the card", name);
    for (s = 0; s < 20u; ++s)
        if (!compare(what, (uint8_t *)(card[s] + TOPROW * 16u), tram + s * TSLOT, TSLOT, &drawn, &colours)) break;
    if (s == 20u) check(what, drawn, colours);
}

static unsigned long pixels(void) { return expect(); }

static void report(const char *what, unsigned long ms, unsigned frames, unsigned long px)
{
    unsigned long cyc = ms * KHZ / frames;
    say("column: %s: %lu ms for %u frames: %lu cycles a frame, %lu.%lu a pixel\n", what, ms, frames, cyc,
           cyc / px, (cyc * 10UL / px) % 10UL);
}

static void timeall(const char *name, unsigned h)
{
    unsigned long t0, px;
    unsigned i;
    char what[64];

    scene_fixed(h);
    px = pixels();
    say("column: %s, height %u: %lu pixels a frame\n", name, h, px);
#define TIME(label, n, body) \
    t0 = tm_ms(); for (i = 0; i < (n); ++i) { body; } \
    sprintf(what, "%s %s", name, label); report(what, tm_ms() - t0, (n), px)
    TIME("C, RAM linear", 1u, draw_lin(col_draw_c, lin[0]));
    TIME("scalers, RAM linear", 20u, draw_lin(col_draw, lin[1]));
    TIME("scalers, RAM tile layout", 20u, draw_tram(col_draw));
    TIME("scalers, the card (aperture)", 20u, draw_card(col_draw));
    TIME("loop, RAM linear", 4u, draw_lin(col_loop, lin[1]));
    TIME("320 calls of nothing", 20u, draw_lin(col_none, lin[1]));
#undef TIME
}

static int make_card(void)
{
    struct vid_surface s;
    void *ap, *mp;
    unsigned long base, a;
    unsigned k, tx = 0, ty, n, e;

    memset(&s, 0, sizeof s);
    s.len = sizeof s;
    s.width = 256;
    s.height = (unsigned)(SLOTS * SLOT / 256u);
    s.format = VFMT_I8;
    s.flags = VSF_CLEAR | VSF_MAPPABLE;
    if ((e = vid_alloc(&s, &tilesurf)) != 0) { say("column: tile surface: error %u: FAIL.\n", e); return 0; }
    s.width = 64;
    s.height = 32;
    if ((e = vid_alloc(&s, &mapsurf)) != 0) { say("column: map surface: error %u: FAIL.\n", e); return 0; }
    if ((e = vid_map(tilesurf, &ap)) != 0) { say("column: map tiles: error %u: FAIL.\n", e); return 0; }
    base = (unsigned long)ap;
    for (k = 0; k < SLOTS && tx < 20u; ++k) {
        a = base + k * SLOT;
        if ((a & 0xFFFFUL) + COLBYTES > 0x10000UL)
            continue;                                   /* it would cross a bank */
        card[tx] = a;
        if ((e = vid_map(mapsurf, &mp)) != 0) { say("column: map map: error %u: FAIL.\n", e); return 0; }
        for (ty = 0; ty < 15u; ++ty) {
            n = k * 16u + ty;
            *(uint8_t *)((unsigned long)mp + (ty * 32u + tx) * 2u) = (uint8_t)n;
            *(uint8_t *)((unsigned long)mp + (ty * 32u + tx) * 2u + 1u) = (uint8_t)(n >> 8);
        }
        ++tx;
    }
    if (tx < 20u) { say("column: only %u columns of tiles fit: FAIL.\n", tx); return 0; }
    if ((e = vid_map(tilesurf, &ap)) != 0 || (unsigned long)ap != base) {
        say("column: the tiles moved: FAIL.\n");
        return 0;
    }
    return 1;
}

static int show(void)
{
    struct vid_layer l, off;
    memset(&off, 0, sizeof off);
    off.len = sizeof off;
    off.layer = 1;
    off.which = VLW_ON;
    vid_layer(&off);
    memset(&l, 0, sizeof l);
    l.len = sizeof l;
    l.layer = 0;
    l.which = VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS;
    l.flags = VLF_ON;
    l.config = VLT_TILE | VCF_TILE16 | VCF_TILE8BPP;
    l.map = mapsurf;
    l.tile = tilesurf;
    return vid_layer(&l);
}

static uint8_t *frame(void)
{
    void *a;
    if (mem_alloc(250u, MAF_BANK, 0, &a) != 0) return NULL;    /* 64,000 bytes at a bank's start */
    return (uint8_t *)a;
}

int main(void)
{
    static uint16_t pal[256];
    unsigned i, c, t, e;
    unsigned long t0;
    char name[16];

    tex = malloc(64u * 64u);
    lin[0] = frame();
    lin[1] = frame();
    tram = frame();
    if (!tex || !lin[0] || !lin[1] || !tram) { say("column: no memory: FAIL.\n"); return 1; }
    for (c = 0; c < 64u; ++c)
        for (t = 0; t < 64u; ++t)
            tex[c * 64u + t] = (uint8_t)(1u + (4u * t + 7u * c) % 255u);
    for (i = 0; i < 256u; ++i) pal[i] = (uint16_t)(((i >> 4) << 8) | ((i & 15u) << 4) | 5u);

    t0 = tm_ms();
    if (col_init(&set320, VW, VH, HMAX) != 0) { say("column: no memory for the scalers: FAIL.\n"); return 1; }
    say("column: scalers for heights 2-%u, pitch 320: %lu bytes in %u blocks, made in %lu ms\n", HMAX,
           (unsigned long)set320.bytes, set320.nblock, tm_ms() - t0);
    t0 = tm_ms();
    if (col_init(&set16, 16u, VH, HMAX) != 0) { say("column: no memory for the scalers: FAIL.\n"); return 1; }
    say("column: scalers for heights 2-%u, pitch 16: %lu bytes in %u blocks, made in %lu ms\n", HMAX,
           (unsigned long)set16.bytes, set16.nblock, tm_ms() - t0);

    if ((e = vid_open()) != 0) { say("column: vid_open: error %u: FAIL.\n", e); return 1; }
    if (!make_card()) { vid_close(); return 1; }
    vid_palset(0, 256, pal);

    scene_fixed(24); verify("far");
    scene_fixed(128); verify("mid");
    scene_fixed(400); verify("close");
    for (i = 0; i < VW; ++i) {          /* every edge height, side by side, each with many texture columns */
        hs[i] = edge[i % NEDGE];
        tcs[i] = (i * 11u) & 63u;
    }
    verify("edges");
    rs = SEED;
    for (i = 0; i < SCENES; ++i) {
        scene_random();
        sprintf(name, "random %u", i);
        verify(name);
    }
    say("column: compared %u scenes of %u columns\n", 4u + SCENES, VW);

    timeall("far", 24);
    timeall("mid", 128);
    timeall("close", 400);
    {
        unsigned long ms;
        t0 = tm_ms();
        for (i = 0; i < 20u; ++i) copy_card();
        ms = tm_ms() - t0;
        say("column: copy RAM to the card, 64,000 bytes by MVN: %lu ms for 20 frames: %lu cycles a frame, %lu.%lu a byte\n",
               ms, ms * KHZ / 20UL, ms * KHZ / 20UL / 64000UL, (ms * KHZ / 20UL * 10UL / 64000UL) % 10UL);
    }

    /* The screen: scene 0, drawn by the scalers straight into the card. */
    rs = SEED;
    scene_random();
    clear_card();
    draw_card(col_draw);
    if ((e = show()) != 0) { say("column: vid_layer: error %u: FAIL.\n", e); vid_close(); return 1; }
    vid_vsync();
    if (failed) { say("column: %u comparisons failed: FAIL.\n", failed); vid_close(); return 1; }
    say("column: PASS\n");
    con_getc();
    vid_close();
    col_free(&set320);
    col_free(&set16);
    say("column: done\n");
    return 0;
}
