/* S1: the ray cast on a synthetic map, over seeded random views, on the card and on the host.
 *
 * Both builds print one line a view, "rc: v N WIDTH SUM": SUM folds in every column's wall height, texture offset,
 * tile and intercepts, every post, the spotvis cells the rays marked, and the state the cast carries to the next
 * frame. compare.py compares the two. The card build then times the cast (machine time from tm_ms, at the OO-2's
 * 10.23 MHz: 10,230 cycles a millisecond).
 *
 *   RAYCAST              (card)  the views, then the timings
 *   raycast [-n N]       (host)  the views; N of them (default 1000)
 *   raycast -d V         (host)  view V's columns and posts, one a line, to see where two runs part */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ray.h"
#ifdef __OODOS__              /* oocc -t oodos */
#include <os.h>
#define CARD 1
#else
#define CARD 0
#endif

#define NVIEWS 1000u
#define SEED 0x5317A11Du

/* xorshift32: the same sequence on both builds */
static wu32 rs;
static wu32 rnd(void)
{
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}

/* The map: a 4 x 4 grid of 15 x 15 rooms inside a border, each wall tile one of 40 types. Each wall between two
 * rooms has an opening in the middle: a gap, or a door (vertical in a wall along y, horizontal in one along x),
 * whose neighbours get id's door-side flag (0x40), as SpawnDoor sets them. Two pillars a room, and a push wall. */
static wu16 ndoors;

static void wall(w16 x, w16 y)
{
    tilemap[x][y] = (byte)(1 + (x*7 + y*13) % 40);
}

static void SpawnDoor(w16 x, w16 y, int vertical)
{
    doorposition[ndoors] = 0;
    doorlock[ndoors] = (byte)(ndoors % 6);
    tilemap[x][y] = (byte)(ndoors | 0x80);
    if (vertical) {
        tilemap[x][y-1] |= 0x40;
        tilemap[x][y+1] |= 0x40;
    } else {
        tilemap[x-1][y] |= 0x40;
        tilemap[x+1][y] |= 0x40;
    }
    ndoors++;
}

#define PWALLX 40
#define PWALLY 24

static void MakeMap(void)
{
    w16 x, y, k, r;

    memset(tilemap, 0, sizeof tilemap);
    for (x = 0; x < MAPSIZE; x++)
        for (y = 0; y < MAPSIZE; y++)
            if (x == 0 || y == 0 || x == MAPSIZE-1 || y == MAPSIZE-1 || x % 16 == 0 || y % 16 == 0)
                wall(x, y);
    for (k = 1; k <= 3; k++)
        for (r = 0; r < 4; r++) {
            if ((k + r) % 3 == 0)
                tilemap[16*k][16*r+8] = 0;
            else
                SpawnDoor(16*k, 16*r+8, 1);
            if ((k + r) % 3 == 1)
                tilemap[16*r+8][16*k] = 0;
            else
                SpawnDoor(16*r+8, 16*k, 0);
        }
    for (x = 0; x < 4; x++)
        for (y = 0; y < 4; y++) {
            wall(16*x+5, 16*y+5);
            wall(16*x+11, 16*y+10);
        }
    tilemap[PWALLX][PWALLY] = 0xc0 | 5;
}

static int open8(w16 x, w16 y)
{
    w16 dx, dy;
    for (dx = -1; dx <= 1; dx++)
        for (dy = -1; dy <= 1; dy++)
            if (tilemap[x+dx][y+dy])
                return 0;
    return 1;
}

/* A view: a player in an empty tile. Most keep 0x5800 from every tile edge, as id's player keeps MINDIST from
 * walls, so the focal point 0x5700 behind stays in the tile. One in eight stands anywhere in a tile whose eight
 * neighbours are empty, often on a tile edge or centre (xpartialdown 0 makes id's xpartialup 0, not 0x10000), and
 * faces a multiple of 45 degrees half the time. */
static fixed px, py;
static w16 pangle;

static wu16 frac16(int any)
{
    wu32 r = rnd();
    if (!any)
        return (wu16)(0x5800u + (wu16)(r % 0x5001u));
    switch ((wu16)(r & 3)) {
    case 0: return 0;
    case 1: return 0x8000u;
    default: return (wu16)(r >> 8);
    }
}

static void PickView(void)
{
    w16 x, y, d;
    int any = (rnd() & 7) == 0;

    for (d = 0; d < (w16)ndoors; d++)
        switch ((wu16)(rnd() & 3)) {
        case 0: doorposition[d] = 0; break;
        case 1: doorposition[d] = 0xffffu; break;
        default: doorposition[d] = (wu16)(rnd() >> 8); break;
        }
    pwallpos = (wu16)(rnd() & 63);
    do {
        x = (w16)(1 + rnd() % (MAPSIZE-2));
        y = (w16)(1 + rnd() % (MAPSIZE-2));
    } while (tilemap[x][y] || (any && !open8(x, y)));
    px = MKL(x, frac16(any));
    py = MKL(y, frac16(any));
    if (any && (rnd() & 1))
        pangle = (w16)((rnd() % 8) * 45);
    else
        pangle = (w16)(rnd() % ANGLES);
}

/* Fletcher's sum over 16-bit words, with no multiply (DOOM's findings, section 17) */
static wu16 s1, s2;
static void sum(wu16 w)
{
    s1 += w;
    if (s1 < w)
        s1++;
    s2 += s1;
    if (s2 < s1)
        s2++;
}
static wu16 t1, t2;                 /* the same over every view's sum */
static void tsum(wu16 w)
{
    t1 += w;
    if (t1 < w)
        t1++;
    t2 += t1;
    if (t2 < t1)
        t2++;
}
static void suml(w32 l)
{
    sum(LOW(l));
    sum((wu16)HIW(l));
}

static void SumView(void)
{
    wu16 c, i;
    const byte *vis = &spotvis[0][0];
    s1 = s2 = 0;
    sum(viewwidth);
    sum((wu16)pangle);
    suml(viewx);
    suml(viewy);
    for (c = 0; c < viewwidth; c++) {
        sum(wallheight[c]);
        sum(coltex[c]);
        sum(coltile[c]);
        suml(colxi[c]);
        suml(colyi[c]);
    }
    sum(nposts);
    for (i = 0; i < nposts; i++) {
        sum(posts[i].x);
        sum(posts[i].width);
        sum(posts[i].source);
        sum(posts[i].page);
        sum(posts[i].height);
    }
    for (i = 0; i < MAPSIZE*MAPSIZE; i++)
        if (vis[i])
            sum(i);
    sum((wu16)lastside);
    suml(lastintercept);
    sum((wu16)lasttilehit);
}

static void Dump(void)
{
    wu16 c, i;
    printf("view %ld %ld %d width %u focal %ld %ld\n", (long)px, (long)py, pangle, viewwidth, (long)viewx,
           (long)viewy);
    for (c = 0; c < viewwidth; c++)
        printf("col %u h %u tex %u tile %u xi %ld yi %ld\n", c, wallheight[c], coltex[c], coltile[c],
               (long)colxi[c], (long)colyi[c]);
    for (i = 0; i < nposts; i++)
        printf("post %u x %u w %u src %u page %u h %u\n", i, posts[i].x, posts[i].width, posts[i].source,
               posts[i].page, posts[i].height);
    for (i = 0; i < MAPSIZE*MAPSIZE; i++)
        if ((&spotvis[0][0])[i])
            printf("vis %u\n", i);
}

#if CARD
#define KHZ 10230UL
static unsigned long ms[NPROJ];
static unsigned long rays[NPROJ];

static unsigned long cyc(unsigned long t, unsigned long n)
{
    return (t * KHZ + n/2) / n;
}

/* The timings: a fixed view in the middle of a room, looking along it and through a door */
static void Timings(void)
{
    unsigned long t0, t1, t2;
    unsigned w, i;
    static const wu16 cols[3] = { 0, 160, 319 };
    volatile w32 sink = 0;

    for (w = 0; w < NPROJ; w++)
        printf("rc: t random-views width %u frames %lu ms %lu cycles/frame %lu cycles/ray %lu\n",
               projections[w].viewwidth, rays[w] / projections[w].viewwidth, ms[w],
               cyc(ms[w], rays[w] / projections[w].viewwidth), cyc(ms[w], rays[w]));

    for (i = 0; i < (wu16)ndoors; i++)
        doorposition[i] = 0x8000u;
    pwallpos = 32;
    for (w = 0; w < NPROJ; w++) {
        SetProjection(&projections[w]);
        t0 = tm_ms();
        for (i = 0; i < 20; i++) {
            memset(spotvis, 0, sizeof spotvis);
            WallRefresh(MKL(24, 0x8000u), MKL(40, 0x4000u), 20);
        }
        t1 = tm_ms();
        printf("rc: t fixed-view width %u x20 ms %lu cycles/frame %lu cycles/ray %lu\n", viewwidth, t1 - t0,
               cyc(t1 - t0, 20), cyc(t1 - t0, 20UL * viewwidth));
    }
    SetProjection(&projections[0]);
    WallRefresh(MKL(24, 0x8000u), MKL(40, 0x4000u), 20);
    for (w = 0; w < 3; w++) {
        t0 = tm_ms();
        for (i = 0; i < 2000; i++)
            CastRays(cols[w], cols[w]+1);
        t1 = tm_ms();
        printf("rc: t one-ray column %u tile %u height %u x2000 ms %lu cycles/ray %lu\n", cols[w],
               coltile[cols[w]], wallheight[cols[w]], t1 - t0, cyc(t1 - t0, 2000));
    }
    t0 = tm_ms();
    for (i = 0; i < 200; i++)
        memset(spotvis, 0, sizeof spotvis);
    t1 = tm_ms();
    printf("rc: t spotvis-clear x200 ms %lu cycles %lu\n", t1 - t0, cyc(t1 - t0, 200));
    /* Each helper against the same loop calling Nop with the same arguments, so the figure is the helper's body
     * less a call's; the loop, the arguments and the call itself are left out */
#define TIMEIT(name, expr, base) \
    t0 = tm_ms(); \
    for (i = 0; i < 2000; i++) \
        sink += (expr); \
    t1 = tm_ms(); \
    for (i = 0; i < 2000; i++) \
        sink += (base); \
    t2 = tm_ms(); \
    printf("rc: t %s x2000 ms %lu base-ms %lu cycles %lu\n", name, t1 - t0, t2 - t1, \
           cyc((t1 - t0) - (t2 - t1), 2000))
    TIMEIT("FixedByFrac", FixedByFrac(0x00234567L + i, sintable[i % 450]),
           Nop(0x00234567L + i, sintable[i % 450]));
    TIMEIT("MulPartial", MulPartialOf(finetangent[i % 900], (wu16)(i * 33u)),
           Nop(finetangent[i % 900], (wu16)(i * 33u)));
    TIMEIT("CalcHeight", CalcHeightAt(viewx + 0x30000L + i, viewy - 0x50000L - i),
           Nop(viewx + 0x30000L + i, viewy - 0x50000L - i));
    TIMEIT("CalcHeight-divide", HeightDiv((w16)(88 + i)), Nop(88 + i, 0));
}
#endif

int main(int argc, char **argv)
{
    wu16 v, nviews = NVIEWS, w;
    int dump = -1;
    wu16 distinct = 0, prev1 = 0, prev2 = 0;
#if CARD
    unsigned long t0;
    (void)argc;
    (void)argv;
#else
    unsigned long steps[NPROJ] = { 0 }, nrays[NPROJ] = { 0 };
    if (argc == 3 && strcmp(argv[1], "-n") == 0)
        nviews = (wu16)atoi(argv[2]);
    else if (argc == 3 && strcmp(argv[1], "-d") == 0)
        dump = atoi(argv[2]);
    else if (argc != 1) {
        fprintf(stderr, "usage: raycast [-n VIEWS | -d VIEW]\n");
        return 2;
    }
#endif

    SetupWalls();
    MakeMap();
    rs = SEED;
    printf("rc: start doors %u seed %08lx\n", ndoors, (unsigned long)SEED);
    for (v = 0; v < nviews; v++) {
        w = v % NPROJ;
        SetProjection(&projections[w]);
        PickView();
        memset(spotvis, 0, sizeof spotvis);   /* ThreeDRefresh clears it each frame */
#if CARD
        t0 = tm_ms();
        WallRefresh(px, py, pangle);
        ms[w] += tm_ms() - t0;
        rays[w] += viewwidth;
#else
        raysteps = 0;
        WallRefresh(px, py, pangle);
        steps[w] += raysteps;
        nrays[w] += viewwidth;
#endif
        SumView();
        printf("rc: v %u %u %04x%04x\n", v, viewwidth, s2, s1);
        if (dump == (int)v) {
            Dump();
            return 0;
        }
        if (v == 0 || s1 != prev1 || s2 != prev2)
            distinct++;
        prev1 = s1;
        prev2 = s2;
        tsum(s1);
        tsum(s2);
    }
    printf("rc: views %u changes %u all %04x%04x\n", nviews, distinct, t2, t1);
#if CARD
    Timings();
#else
    for (w = 0; w < NPROJ; w++)
        printf("rc: steps width %u rays %lu tiles-passed %lu per-ray %lu.%02lu\n", projections[w].viewwidth,
               nrays[w], steps[w], steps[w] / nrays[w], (steps[w] % nrays[w]) * 100 / nrays[w]);
#endif
    printf("rc: done\n");
    return 0;
}
