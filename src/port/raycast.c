/*
 * raycast.c: id's ray cast, WL_DR_A.ASM's AsmRefresh, in C: S1's (spikes/raycast/ray.c), taken into the port
 * over id's own globals (WL_DRAW.C) and calling id's own Hit routines. S1 checked it on the card against the
 * host; against id's asm it is checked by the goldens, which read what it leaves in spotvis (FL_VISABLE, the
 * pickups), and by DrawScaleds' use of it.
 *
 * id's code was 16-bit: every value the 8086 kept in a 16-bit register is stored in a 16-bit type here before it
 * is used again, so the result is the same at any int width. See S1's README for how each of the asm's tricks is
 * kept (MulPartial's truncation toward zero, the door's half step as SAR, the patched compares).
 *
 * On the card the cast is 65816 assembly (src/oo2/cast816.s: W6, #15, the owner's decision 2 on its plan), and this
 * one is its C reference, OO2_CastRaysC, which the card's -oocasttest compares it with (src/oo2/casttest.c). The
 * host runs this one.
 */
#include "WL_DEF.H"

/* What WL_DRAW.C and WL_ACT1.C declare for the asm */
extern int16_t	midangle,angle,focaltx,focalty;
extern uint16_t	xpartialup,xpartialdown,ypartialup,ypartialdown;
extern uint16_t	tilehit,pixx;
extern int16_t	xtile,ytile,xtilestep,ytilestep;
extern int32_t	xintercept,yintercept,xstep,ystep;
extern int16_t	pixelangle[];
void HitVertWall (void), HitHorizWall (void), HitHorizDoor (void), HitVertDoor (void), HitHorizPWall (void),
	HitVertPWall (void);

#define DEG90        900
#define DEG180       1800
#define DEG270       2700
#define DEG360       3600

#define HIW(x)  ((int16_t)(uint16_t)((uint32_t)(x) >> 16))
#define LOW(x)  ((uint16_t)(uint32_t)(x))
#define MKL(hi, lo) ((int32_t)(((uint32_t)(uint16_t)(hi) << 16) | (uint16_t)(lo)))

/* 32-bit adds and the 8086's SAR, without signed overflow or implementation-defined shifts */
#define ADDL(a, b) ((int32_t)((uint32_t)(a) + (uint32_t)(b)))
#define SUBL(a, b) ((int32_t)((uint32_t)(a) - (uint32_t)(b)))
static int32_t sar(int32_t v, unsigned n)
{
    if (v < 0)
        return (int32_t)~(~(uint32_t)v >> n);
    return (int32_t)((uint32_t)v >> n);
}

/* xpartialbyystep and ypartialbyxstep: a signed 16.16 step times an unsigned 16-bit fraction of a tile. The 8086
 * multiplies the step's magnitude, hi*f + (lo*f >> 16) modulo 2^32, and negates the result: so a negative product
 * truncates toward zero. */
static int32_t MulPartial(int32_t step, uint16_t partial)
{
    uint32_t mag, r;
    if (step < 0)
        mag = (uint32_t)0 - (uint32_t)step;
    else
        mag = (uint32_t)step;
    r = (uint32_t)(uint16_t)(mag >> 16) * partial + (((uint32_t)(uint16_t)mag * partial) >> 16);
    if (step < 0)
        r = (uint32_t)0 - r;
    return (int32_t)r;
}

/* AsmRefresh. The 8086 code keeps xtile in BX, ytile in BP, the intercepts' high words (the tiles they are in) in
 * CX and DX, and the two map offsets in SI and DI; those are the locals here. It patches its two compares for the
 * quadrant (JLE or JGE); here they are tests of the step's sign. */
#ifdef __OOCC__
#define CastRays OO2_CastRaysC
/* The card's C reference counts the routes it takes, for -oocasttest's check that its views reach each (review F2 on
   #15); the host's cast and the reference's are as they were */
unsigned long oo2_castroutes[OO2_ROUTES];
#define ROUTE(r)    (oo2_castroutes[r]++)
#define QUAD        (((xtilestep > 0) << 1) | (ytilestep > 0))
#else
#define CastRays OO2_CastRays
#define ROUTE(r)    ((void)0)
#endif
void CastRays(uint16_t first, uint16_t end)
{
    uint16_t xpartial, ypartial;
    uint16_t xspot, yspot;          /* SI, DI: (tile << 6) + tile, 16 bits */
    int16_t xinttile, yinttile;     /* CX, DX */
    byte tile;
    uint16_t doornum;
    int32_t t;
    const byte *map = &tilemap[0][0];
    byte *vis = &spotvis[0][0];

    for (pixx = first; pixx < end; pixx++) {
        /* The angle of this column's ray, and its quadrant's steps */
        angle = (int16_t)(midangle + pixelangle[pixx]);   /* the 8086 keeps it in angle, too */
        if (angle < 0) {
            ROUTE (OO2_ROUTE_WRAPNEG);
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
            ROUTE (OO2_ROUTE_WRAP360);
            angle -= FINEANGLES;            /* 360..449 is 0..89 */
            goto entry90;
        }

        /* The first intercepts */
        yintercept = ADDL(MulPartial(ystep, xpartial), viewy);
        xtile = (int16_t)(focaltx + xtilestep);
        yinttile = HIW(yintercept);
        xspot = (uint16_t)(((uint16_t)xtile << 6) + (uint16_t)yinttile);
        xintercept = ADDL(MulPartial(xstep, ypartial), viewx);
        xinttile = HIW(xintercept);
        ytile = (int16_t)(focalty + ytilestep);
        yspot = (uint16_t)(((uint16_t)xinttile << 6) + (uint16_t)ytile);

        /* Trace until a wall is hit. vertcheck: is the next vertical (x) crossing nearer than the next horizontal? */
vertcheck:
        if (ytilestep == -1 ? yinttile <= ytile : yinttile >= ytile)
            goto horizentry;
vertentry:
        tile = map[xspot];
        if (tile)
            goto hitvert;
passvert:
        vis[xspot] = 1;
        xtile = (int16_t)(xtile + xtilestep);
        yintercept = ADDL(yintercept, ystep);
        yinttile = HIW(yintercept);
        xspot = (uint16_t)(((uint16_t)xtile << 6) + (uint16_t)yinttile);
        goto vertcheck;

horizcheck:
        if (xtilestep == -1 ? xinttile <= xtile : xinttile >= xtile)
            goto vertentry;
horizentry:
        tile = map[yspot];
        if (tile)
            goto hithoriz;
passhoriz:
        vis[yspot] = 1;
        ytile = (int16_t)(ytile + ytilestep);
        xintercept = ADDL(xintercept, xstep);
        xinttile = HIW(xintercept);
        yspot = (uint16_t)(((uint16_t)xinttile << 6) + (uint16_t)ytile);
        goto horizcheck;

hitvert:
        tilehit = tile;                     /* the 8086 writes only tilehit's low byte; its high byte stays 0 */
        if (tile & 0x80)
            goto vertdoor;
        xintercept = MKL(xtile, 0);
        ytile = yinttile;
        ROUTE (OO2_ROUTE_VWALL + QUAD);
        HitVertWall();
        continue;

hithoriz:
        tilehit = tile;
        if (tile & 0x80)
            goto horizdoor;
        xtile = xinttile;
        yintercept = MKL(ytile, 0);
        ROUTE (OO2_ROUTE_HWALL + QUAD);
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
        if (HIW(t) != xinttile) {
            ROUTE (OO2_ROUTE_HDOOROUT);
            goto passhoriz;
        }
        if (LOW(t) < doorposition[doornum]) {
            ROUTE (OO2_ROUTE_HDOOROPEN);
            goto passhoriz;
        }
        ROUTE (OO2_ROUTE_HDOOR + QUAD);
        xintercept = t;
        yintercept = MKL(ytile, 0x8000u);
        HitHorizDoor();
        continue;

horizpushwall:
        t = ADDL(xintercept, sar((int32_t)((uint32_t)xstep * pwallpos), 6));
        if (HIW(t) != xinttile) {
            ROUTE (OO2_ROUTE_HPWALLPASS);
            goto passhoriz;
        }
        ROUTE (OO2_ROUTE_HPWALL + QUAD);
        xintercept = t;
        yintercept = MKL(ytile, 0);
        HitHorizPWall();
        continue;

vertdoor:
        if (tile & 0x40)
            goto vertpushwall;
        doornum = tile & 0x7f;
        t = ADDL(yintercept, sar(ystep, 1));
        if (HIW(t) != yinttile) {
            ROUTE (OO2_ROUTE_VDOOROUT);
            goto passvert;
        }
        if (LOW(t) < doorposition[doornum]) {
            ROUTE (OO2_ROUTE_VDOOROPEN);
            goto passvert;
        }
        ROUTE (OO2_ROUTE_VDOOR + QUAD);
        yintercept = t;
        xintercept = MKL(xtile, 0x8000u);
        HitVertDoor();
        continue;

vertpushwall:
        t = ADDL(yintercept, sar((int32_t)((uint32_t)ystep * pwallpos), 6));
        if (HIW(t) != yinttile) {
            ROUTE (OO2_ROUTE_VPWALLPASS);
            goto passvert;
        }
        ROUTE (OO2_ROUTE_VPWALL + QUAD);
        yintercept = t;
        xintercept = MKL(xtile, 0);
        HitVertPWall();
        continue;
    }
}

void AsmRefresh (void)
{
    OO2_CastRays (0, viewwidth);
}
