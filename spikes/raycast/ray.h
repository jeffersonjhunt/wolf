/* S1: id's ray cast in C (WL_DR_A.ASM's AsmRefresh and WL_DRAW.C's helpers), for oocc and a host build.
 *
 * id's code was 16-bit DOS C: int 16 bits, long 32. These types say so, so the host build (gcc, 32-bit int) gives
 * the same truncations and wraparounds as the card. Every value id kept in a 16-bit register or variable is stored
 * in a w16/wu16 here before it is used again. */
#ifndef RAY_H
#define RAY_H

#include <stdint.h>

typedef int16_t  w16;   /* id's int */
typedef uint16_t wu16;  /* id's unsigned */
typedef int32_t  w32;   /* id's long */
typedef uint32_t wu32;  /* id's unsigned long */
typedef unsigned char byte;
typedef w32 fixed;      /* 16.16 */

/* WL_DEF.H's and WL_MAIN.C's constants */
#define MAPSIZE      64
#define GLOBAL1      0x10000L
#define TILEGLOBAL   GLOBAL1
#define TILESHIFT    16
#define MINDIST      0x5800L
#define FOCALLENGTH  0x5700L
#define ANGLES       360
#define FINEANGLES   3600
#define DEG90        900
#define DEG180       1800
#define DEG270       2700
#define DEG360       3600
#define MAXVIEWWIDTH 320
#define MAXDOORS     64
#define MAXWALLTILES 64

/* The page numbers stand in for PM_GetPage's segments: the spike records which page a post would draw from. */
#define PMSPRITESTART 106               /* the WL6 VSWAP's first sprite page; any value does for the spike */
#define DOORWALL      (PMSPRITESTART-8)

enum { dr_normal, dr_lock1, dr_lock2, dr_lock3, dr_lock4, dr_elevator };

/* The words of a long, as the 8086 code reads them. Unsigned shifts, so nothing depends on how >> treats a
 * negative number. */
#define HIW(x)  ((w16)(wu16)((wu32)(x) >> 16))
#define LOW(x)  ((wu16)(wu32)(x))
#define MKL(hi, lo) ((w32)(((wu32)(wu16)(hi) << 16) | (wu16)(lo)))

/* The tables (made on the host by mktables.c, from id's BuildTables and CalcProjection) */
extern const w32 finetangent[FINEANGLES/4];
extern const fixed sintable[ANGLES+ANGLES/4];
#define costable (sintable+(ANGLES/4))
struct projection {
    wu16 viewwidth;
    w32 heightnumerator;
    const w16 *pixelangle;
};
#define NPROJ 4
extern const struct projection projections[NPROJ];  /* viewwidth 320, 256, 240 (id's default), 160 */

/* The map and the moving things the cast reads */
extern byte tilemap[MAPSIZE][MAPSIZE];
extern byte spotvis[MAPSIZE][MAPSIZE];
extern wu16 doorposition[MAXDOORS];
extern byte doorlock[MAXDOORS];          /* doorobjlist[].lock */
extern wu16 pwallpos;

/* The view: what SetViewSize sets */
extern wu16 viewwidth;
extern w32 heightnumerator;
extern const w16 *pixelangle;
extern fixed mindist;
extern fixed focallength;

/* What the cast leaves */
extern wu16 *wallheight;                 /* [MAXVIEWWIDTH], wallheight[-1] readable: see ray.c */
extern w16 horizwall[MAXWALLTILES], vertwall[MAXWALLTILES];
extern w16 lastside;
extern w32 lastintercept;
extern w16 lasttilehit;
extern fixed viewx, viewy, viewsin, viewcos;
extern w16 viewangle, midangle, focaltx, focalty, viewtx, viewty;
extern wu16 xpartialup, xpartialdown, ypartialup, ypartialdown;

/* The spike's record of each column and each post (not id's: id draws them) */
struct post { wu16 x, width, source, page, height; };
extern struct post posts[MAXVIEWWIDTH+2];
extern wu16 nposts;
extern wu16 coltex[MAXVIEWWIDTH];        /* the texture offset each column computed */
extern byte coltile[MAXVIEWWIDTH];       /* tilehit */
extern w32 colxi[MAXVIEWWIDTH], colyi[MAXVIEWWIDTH]; /* the intercepts after the Hit routine */

fixed FixedByFrac(fixed a, fixed b);
w16 CalcHeight(void);
void SetupWalls(void);
void SetProjection(const struct projection *p);
void CastRays(wu16 first, wu16 end);     /* AsmRefresh over columns first..end-1 */
void AsmRefresh(void);                   /* = CastRays(0, viewwidth) */
void WallRefresh(fixed playerx, fixed playery, w16 angle);
w16 CalcHeightAt(w32 xi, w32 yi);        /* for the timings */
w32 MulPartialOf(w32 step, wu16 partial);
w16 HeightDiv(w16 div);                 /* CalcHeight's divide alone */
w32 Nop(w32 a, w32 b);                  /* the timings' baseline */
#ifdef COUNTSTEPS
extern wu32 raysteps;                    /* tiles passed, host build only */
#endif

#endif
