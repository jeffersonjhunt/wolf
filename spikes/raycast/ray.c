/* S1: id's ray cast in C, from its meaning.
 *
 *   AsmRefresh (WL_DR_A.ASM)   -> CastRays: one ray a view column through the tile map, doors and push walls
 *   xpartialbyystep, ypartialbyxstep (WL_DR_A.ASM) -> MulPartial
 *   FixedByFrac, CalcHeight, HitVertWall, HitHorizWall, HitHorizDoor, HitVertDoor, HitHorizPWall, HitVertPWall,
 *   WallRefresh (WL_DRAW.C)    -> the same names; the C ones nearly as id wrote them
 *
 * The 8086 code's arithmetic is kept exactly: its 16 x 16 -> 32 multiplies of a magnitude, its sign handling
 * (truncation toward zero, not floor), its arithmetic shifts (floor), its 16-bit indexes and compares, and its
 * 32 / 16 divide. ScalePost doesn't draw: it records the post. */
#include "ray.h"

byte tilemap[MAPSIZE][MAPSIZE];
byte spotvis[MAPSIZE][MAPSIZE];
wu16 doorposition[MAXDOORS];
byte doorlock[MAXDOORS];
wu16 pwallpos;

wu16 viewwidth;
w32 heightnumerator;
const w16 *pixelangle;
fixed mindist = MINDIST;
fixed focallength = FOCALLENGTH;

/* id's wallheight[pixx-1] is read at pixx 0 when a frame's first column continues the last frame's door or push
 * wall (the "wide scale" case). In id's data segment that reads the word before the array (pixx is unsigned, but
 * the 16-bit offset wraps to -2); here it reads wallbuf[0], which stays 0, so the read is defined and the same on
 * both builds. The index is written (w16)pixx-1 so that oocc's 24-bit pointers don't step 128 KB forward. */
static wu16 wallbuf[MAXVIEWWIDTH+1];
wu16 *wallheight = wallbuf+1;

w16 horizwall[MAXWALLTILES], vertwall[MAXWALLTILES];

w16 lastside;
w32 lastintercept;
w16 lasttilehit;

fixed viewx, viewy, viewsin, viewcos;
w16 viewangle, midangle, focaltx, focalty, viewtx, viewty;
wu16 xpartialup, xpartialdown, ypartialup, ypartialdown;

/* AsmRefresh's variables, globals in id's code */
static wu16 tilehit;
static wu16 pixx;
static w16 xtile, ytile, xtilestep, ytilestep;
static w32 xintercept, yintercept, xstep, ystep;

static w32 postsource;
static wu16 postx, postwidth;

struct post posts[MAXVIEWWIDTH+2];
wu16 nposts;
wu16 coltex[MAXVIEWWIDTH];
byte coltile[MAXVIEWWIDTH];
w32 colxi[MAXVIEWWIDTH], colyi[MAXVIEWWIDTH];

/* The host build counts the tiles each ray passes (make host); the card build doesn't, so its timings are the
 * cast's own */
#ifdef COUNTSTEPS
wu32 raysteps;
#define COUNTSTEP (raysteps++)
#else
#define COUNTSTEP ((void)0)
#endif

/* 32-bit adds and the 8086's SAR, without signed overflow or implementation-defined shifts */
#define ADDL(a, b) ((w32)((wu32)(a) + (wu32)(b)))
#define SUBL(a, b) ((w32)((wu32)(a) - (wu32)(b)))
static w32 sar(w32 v, unsigned n)
{
    if (v < 0)
        return (w32)~(~(wu32)v >> n);
    return (w32)((wu32)v >> n);
}

#define SETLOW(l, w) ((l) = (w32)(((wu32)(l) & 0xFFFF0000UL) | (wu16)(w)))
#define SETHIGH(l, w) ((l) = (w32)(((wu32)(l) & 0xFFFFUL) | ((wu32)(wu16)(w) << 16)))

/* xpartialbyystep and ypartialbyxstep: a signed 16.16 step times an unsigned 16-bit fraction of a tile. The 8086
 * multiplies the step's magnitude, hi*f + (lo*f >> 16) modulo 2^32, and negates the result: so a negative product
 * truncates toward zero. */
static w32 MulPartial(w32 step, wu16 partial)
{
    wu32 mag, r;
    if (step < 0)
        mag = (wu32)0 - (wu32)step;
    else
        mag = (wu32)step;
    r = (wu32)(wu16)(mag >> 16) * partial + (((wu32)(wu16)mag * partial) >> 16);
    if (step < 0)
        r = (wu32)0 - r;
    return (w32)r;
}

/* FixedByFrac: a 16.16 two's complement number times a fraction given as sign and magnitude (bit 31 the sign, the
 * low word the fraction; sintable's form). Its bits 16-30 are ignored, so a sine of exactly 1.0 multiplies by 0,
 * as id's does. */
fixed FixedByFrac(fixed a, fixed b)
{
    wu16 frac = LOW(b);
    wu16 sign = (wu16)((wu32)b >> 16) & 0x8000u;
    wu32 mag, r;
    if (a < 0) {
        mag = (wu32)0 - (wu32)a;
        sign ^= 0x8000u;
    } else
        mag = (wu32)a;
    r = (wu32)(wu16)(mag >> 16) * frac + (((wu32)(wu16)mag * frac) >> 16);
    if (sign)
        r = (wu32)0 - r;
    return (fixed)r;
}

/* CalcHeight: heightnumerator / (nx>>8), by the 8086's IDIV of DX:AX by the word at nx+1. IDIV truncates toward
 * zero, as C's / does. mindist keeps the quotient within 16 bits (IDIV would fault otherwise). */
w16 CalcHeight(void)
{
    fixed gxt, gyt, nx;
    w32 gx, gy;
    w16 div;

    gx = SUBL(xintercept, viewx);
    gxt = FixedByFrac(gx, viewcos);
    gy = SUBL(yintercept, viewy);
    gyt = FixedByFrac(gy, viewsin);
    nx = SUBL(gxt, gyt);
    if (nx < mindist)
        nx = mindist;
    div = (w16)(wu16)((wu32)nx >> 8);
    return (w16)(heightnumerator / div);
}

/* For the timings: CalcHeight of a given intercept */
w16 CalcHeightAt(w32 xi, w32 yi)
{
    xintercept = xi;
    yintercept = yi;
    return CalcHeight();
}

w32 MulPartialOf(w32 step, wu16 partial)
{
    return MulPartial(step, partial);
}

w16 HeightDiv(w16 div)
{
    return (w16)(heightnumerator / div);
}

w32 Nop(w32 a, w32 b)
{
    (void)b;
    return a;
}

/* ScalePost draws id's post; the spike records it */
static void ScalePost(void)
{
    struct post *p;
    if (nposts >= MAXVIEWWIDTH+2)
        return;
    p = &posts[nposts++];
    p->x = postx;
    p->width = postwidth;
    p->source = LOW(postsource);
    p->page = (wu16)((wu32)postsource >> 16);
    p->height = postx < MAXVIEWWIDTH ? wallheight[postx] : 0;
}

#define PM_GetPage(n) ((wu16)(n))
#define SETSOURCE(page, tex) (postsource = MKL(PM_GetPage(page), (tex)))

static void record(wu16 texture)
{
    coltex[pixx] = texture;
    coltile[pixx] = (byte)tilehit;
    colxi[pixx] = xintercept;
    colyi[pixx] = yintercept;
}

static void HitVertWall(void)
{
    w16 wallpic;
    wu16 texture;

    texture = (wu16)((yintercept >> 4) & 0xfc0);
    if (xtilestep == -1) {
        texture = 0xfc0 - texture;
        xintercept = ADDL(xintercept, TILEGLOBAL);
    }
    wallheight[pixx] = CalcHeight();
    record(texture);

    if (lastside == 1 && lastintercept == xtile && lasttilehit == (w16)tilehit) {
        if (texture == LOW(postsource)) {
            postwidth++;
            wallheight[pixx] = wallheight[(w16)pixx-1];
            return;
        } else {
            ScalePost();
            SETLOW(postsource, texture);
            postwidth = 1;
            postx = pixx;
        }
    } else {
        if (lastside != -1)
            ScalePost();
        lastside = 1;
        lastintercept = xtile;
        lasttilehit = (w16)tilehit;
        postx = pixx;
        postwidth = 1;
        if (tilehit & 0x40) {
            ytile = HIW(yintercept);
            if (tilemap[xtile-xtilestep][ytile] & 0x80)
                wallpic = DOORWALL+3;
            else
                wallpic = vertwall[tilehit & ~0x40];
        } else
            wallpic = vertwall[tilehit];
        SETSOURCE(wallpic, texture);
    }
}

static void HitHorizWall(void)
{
    w16 wallpic;
    wu16 texture;

    texture = (wu16)((xintercept >> 4) & 0xfc0);
    if (ytilestep == -1)
        yintercept = ADDL(yintercept, TILEGLOBAL);
    else
        texture = 0xfc0 - texture;
    wallheight[pixx] = CalcHeight();
    record(texture);

    if (lastside == 0 && lastintercept == ytile && lasttilehit == (w16)tilehit) {
        if (texture == LOW(postsource)) {
            postwidth++;
            wallheight[pixx] = wallheight[(w16)pixx-1];
            return;
        } else {
            ScalePost();
            SETLOW(postsource, texture);
            postwidth = 1;
            postx = pixx;
        }
    } else {
        if (lastside != -1)
            ScalePost();
        lastside = 0;
        lastintercept = ytile;
        lasttilehit = (w16)tilehit;
        postx = pixx;
        postwidth = 1;
        if (tilehit & 0x40) {
            xtile = HIW(xintercept);
            if (tilemap[xtile][ytile-ytilestep] & 0x80)
                wallpic = DOORWALL+2;
            else
                wallpic = horizwall[tilehit & ~0x40];
        } else
            wallpic = horizwall[tilehit];
        SETSOURCE(wallpic, texture);
    }
}

static wu16 doorpageof(wu16 doornum)
{
    switch (doorlock[doornum]) {
    case dr_lock1: case dr_lock2: case dr_lock3: case dr_lock4:
        return DOORWALL+6;
    case dr_elevator:
        return DOORWALL+4;
    default:
        return DOORWALL;
    }
}

/* HitHorizDoor and HitVertDoor differ only in the intercept they read and the page (+1 for the vertical side) */
static void HitDoor(w32 intercept, wu16 pageoffset)
{
    wu16 texture, doornum;

    doornum = tilehit & 0x7f;
    texture = (wu16)((SUBL(intercept, (w32)doorposition[doornum]) >> 4) & 0xfc0);
    wallheight[pixx] = CalcHeight();
    record(texture);

    if (lasttilehit == (w16)tilehit) {
        if (texture == LOW(postsource)) {
            postwidth++;
            wallheight[pixx] = wallheight[(w16)pixx-1];
            return;
        } else {
            ScalePost();
            SETLOW(postsource, texture);
            postwidth = 1;
            postx = pixx;
        }
    } else {
        if (lastside != -1)
            ScalePost();
        lastside = 2;
        lasttilehit = (w16)tilehit;
        postx = pixx;
        postwidth = 1;
        SETSOURCE(doorpageof(doornum) + pageoffset, texture);
    }
}

static void HitHorizDoor(void) { HitDoor(xintercept, 0); }
static void HitVertDoor(void) { HitDoor(yintercept, 1); }

/* The push wall routines don't set lastside: id's don't either */
static void PWallPost(wu16 texture, w16 wallpic)
{
    wallheight[pixx] = CalcHeight();
    record(texture);
    if (lasttilehit == (w16)tilehit) {
        if (texture == LOW(postsource)) {
            postwidth++;
            wallheight[pixx] = wallheight[(w16)pixx-1];
            return;
        } else {
            ScalePost();
            SETLOW(postsource, texture);
            postwidth = 1;
            postx = pixx;
        }
    } else {
        if (lastside != -1)
            ScalePost();
        lasttilehit = (w16)tilehit;
        postx = pixx;
        postwidth = 1;
        SETSOURCE(wallpic, texture);
    }
}

static void HitHorizPWall(void)
{
    wu16 texture, offset;

    texture = (wu16)((xintercept >> 4) & 0xfc0);
    offset = (wu16)(pwallpos << 10);
    if (ytilestep == -1)
        yintercept = ADDL(yintercept, TILEGLOBAL - (w32)offset);
    else {
        texture = 0xfc0 - texture;
        yintercept = ADDL(yintercept, (w32)offset);
    }
    PWallPost(texture, horizwall[tilehit & 63]);
}

static void HitVertPWall(void)
{
    wu16 texture, offset;

    texture = (wu16)((yintercept >> 4) & 0xfc0);
    offset = (wu16)(pwallpos << 10);
    if (xtilestep == -1) {
        xintercept = ADDL(xintercept, TILEGLOBAL - (w32)offset);
        texture = 0xfc0 - texture;
    } else
        xintercept = ADDL(xintercept, (w32)offset);
    PWallPost(texture, vertwall[tilehit & 63]);
}

/* AsmRefresh. The 8086 code keeps xtile in BX, ytile in BP, the intercepts' high words (the tiles they are in) in
 * CX and DX, and the two map offsets in SI and DI; those are the locals here. It patches its two compares for the
 * quadrant (JLE or JGE); here they are tests of the step's sign. */
void CastRays(wu16 first, wu16 end)
{
    w16 angle;
    wu16 xpartial, ypartial;
    wu16 xspot, yspot;          /* SI, DI: (tile << 6) + tile, 16 bits */
    w16 xinttile, yinttile;     /* CX, DX */
    byte tile;
    wu16 doornum;
    w32 t;
    const byte *map = &tilemap[0][0];
    byte *vis = &spotvis[0][0];

    for (pixx = first; pixx < end; pixx++) {
        /* The angle of this column's ray, and its quadrant's steps */
        angle = (w16)(midangle + pixelangle[pixx]);
        if (angle < 0) {
            angle += FINEANGLES;            /* -90..-1 is 270..359 */
            goto entry360;
        }
        if (angle < DEG90) {
entry90:    xtilestep = 1;
            ytilestep = -1;
            xstep = finetangent[DEG90-1-angle];
            ystep = SUBL(0, finetangent[angle]);
            xpartial = xpartialup;
            ypartial = ypartialdown;
        } else if (angle < DEG180) {
            xtilestep = -1;
            ytilestep = -1;
            xstep = SUBL(0, finetangent[angle-DEG90]);
            ystep = SUBL(0, finetangent[DEG180-1-angle]);
            xpartial = xpartialdown;
            ypartial = ypartialdown;
        } else if (angle < DEG270) {
            xtilestep = -1;
            ytilestep = 1;
            xstep = SUBL(0, finetangent[DEG270-1-angle]);
            ystep = finetangent[angle-DEG180];
            xpartial = xpartialdown;
            ypartial = ypartialup;
        } else if (angle < DEG360) {
entry360:   xtilestep = 1;
            ytilestep = 1;
            xstep = finetangent[angle-DEG270];
            ystep = finetangent[DEG360-1-angle];
            xpartial = xpartialup;
            ypartial = ypartialup;
        } else {
            angle -= FINEANGLES;            /* 360..449 is 0..89 */
            goto entry90;
        }

        /* The first intercepts */
        yintercept = ADDL(MulPartial(ystep, xpartial), viewy);
        xtile = (w16)(focaltx + xtilestep);
        yinttile = HIW(yintercept);
        xspot = (wu16)(((wu16)xtile << 6) + (wu16)yinttile);
        xintercept = ADDL(MulPartial(xstep, ypartial), viewx);
        xinttile = HIW(xintercept);
        ytile = (w16)(focalty + ytilestep);
        yspot = (wu16)(((wu16)xinttile << 6) + (wu16)ytile);

        /* Trace until a wall is hit. vertcheck: is the next vertical (x) crossing nearer than the next horizontal? */
vertcheck:
        if (ytilestep == -1 ? yinttile <= ytile : yinttile >= ytile)
            goto horizentry;
vertentry:
        tile = map[xspot];
        if (tile)
            goto hitvert;
passvert:
        COUNTSTEP;
        vis[xspot] = 1;
        xtile = (w16)(xtile + xtilestep);
        yintercept = ADDL(yintercept, ystep);
        yinttile = HIW(yintercept);
        xspot = (wu16)(((wu16)xtile << 6) + (wu16)yinttile);
        goto vertcheck;

horizcheck:
        if (xtilestep == -1 ? xinttile <= xtile : xinttile >= xtile)
            goto vertentry;
horizentry:
        tile = map[yspot];
        if (tile)
            goto hithoriz;
passhoriz:
        COUNTSTEP;
        vis[yspot] = 1;
        ytile = (w16)(ytile + ytilestep);
        xintercept = ADDL(xintercept, xstep);
        xinttile = HIW(xintercept);
        yspot = (wu16)(((wu16)xinttile << 6) + (wu16)ytile);
        goto horizcheck;

hitvert:
        tilehit = tile;                     /* the 8086 writes only tilehit's low byte; its high byte stays 0 */
        if (tile & 0x80)
            goto vertdoor;
        xintercept = MKL(xtile, 0);
        ytile = yinttile;
        HitVertWall();
        continue;

hithoriz:
        tilehit = tile;
        if (tile & 0x80)
            goto horizdoor;
        xtile = xinttile;
        yintercept = MKL(ytile, 0);
        HitHorizWall();
        continue;

        /* A door or push wall met at a horizontal (y) crossing: is it hit halfway through the tile (a door, if
         * it is closed that far), or pwallpos/64 of a step in (a push wall)? If the point is outside the tile, the
         * ray passed the tile's side and goes on. */
horizdoor:
        if (tile & 0x40)
            goto horizpushwall;
        doornum = tile & 0x7f;
        t = ADDL(xintercept, sar(xstep, 1));
        if (HIW(t) != xinttile)
            goto passhoriz;
        if (LOW(t) < doorposition[doornum])
            goto passhoriz;
        xintercept = t;
        yintercept = MKL(ytile, 0x8000u);
        HitHorizDoor();
        continue;

horizpushwall:
        t = ADDL(xintercept, sar((w32)((wu32)xstep * pwallpos), 6));
        if (HIW(t) != xinttile)
            goto passhoriz;
        xintercept = t;
        yintercept = MKL(ytile, 0);
        HitHorizPWall();
        continue;

vertdoor:
        if (tile & 0x40)
            goto vertpushwall;
        doornum = tile & 0x7f;
        t = ADDL(yintercept, sar(ystep, 1));
        if (HIW(t) != yinttile)
            goto passvert;
        if (LOW(t) < doorposition[doornum])
            goto passvert;
        yintercept = t;
        xintercept = MKL(xtile, 0x8000u);
        HitVertDoor();
        continue;

vertpushwall:
        t = ADDL(yintercept, sar((w32)((wu32)ystep * pwallpos), 6));
        if (HIW(t) != yinttile)
            goto passvert;
        yintercept = t;
        xintercept = MKL(xtile, 0);
        HitVertPWall();
        continue;
    }
}

void AsmRefresh(void)
{
    CastRays(0, viewwidth);
}

void SetupWalls(void)
{
    w16 i;
    for (i = 1; i < MAXWALLTILES; i++) {
        horizwall[i] = (w16)((i-1)*2);
        vertwall[i] = (w16)((i-1)*2+1);
    }
}

void SetProjection(const struct projection *p)
{
    viewwidth = p->viewwidth;
    heightnumerator = p->heightnumerator;
    pixelangle = p->pixelangle;
}

/* WallRefresh, with the player's position and angle as arguments instead of player-> */
void WallRefresh(fixed playerx, fixed playery, w16 angle)
{
    viewangle = angle;
    midangle = (w16)(viewangle*(FINEANGLES/ANGLES));
    viewsin = sintable[viewangle];
    viewcos = costable[viewangle];
    viewx = SUBL(playerx, FixedByFrac(focallength, viewcos));
    viewy = ADDL(playery, FixedByFrac(focallength, viewsin));

    focaltx = HIW(viewx);
    focalty = HIW(viewy);
    viewtx = HIW(playerx);
    viewty = HIW(playery);

    xpartialdown = LOW(viewx);
    xpartialup = (wu16)(TILEGLOBAL - xpartialdown);
    ypartialdown = LOW(viewy);
    ypartialup = (wu16)(TILEGLOBAL - ypartialdown);

    nposts = 0;
    lastside = -1;
    AsmRefresh();
    ScalePost();
}
