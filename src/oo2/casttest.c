/*
 * casttest.c: the card's ray cast in 65816 assembly (src/oo2/cast816.s) against its C reference
 * (src/port/raycast.c's, named OO2_CastRaysC on the card), on the card (W6, #15: the owner's decision 2 on its plan,
 * comment 9432). -oocasttest N runs it once id's start-up is done (the page manager and the walls are id's, as in
 * play; the map, the doors and the view are the test's), then the program ends:
 *
 *     wolf: casttest N views, C columns, P posts, S cells, 0 differ: pass
 *     wolf: casttest time: width W: the assembly A ms a frame, the C B ms a frame, ...      a record, never compared
 *
 * or, on any difference (the first few named, by the view and the column), on a compare of nothing, or on values
 * that never vary, a reason, then "wolf: FAIL", which fails test/cast.test.
 *
 * The views are S1's (spikes/raycast/main.c), from its seed: its map, a 4 x 4 grid of rooms with 40 wall types,
 * pillars, a push wall, and an opening in each wall between rooms, a gap or one of id's doors (every lock type),
 * with id's door-side flag beside each; then N of its 1,000 random views (N is 1 to 1,000: make test's
 * test/cast.test gives 64, and all 1,000 are run by hand at milestones: the owner's decision 1 on the test audit,
 * #66, comment 10425, which took make test's from 250, the decision on review F3 on #15),
 * each with every door closed, open or part open at random,
 * the push wall at a random pwallpos, and the player in a random empty tile at a random angle (one in eight
 * anywhere in a tile, often on its edge or centre). The views take turns at widths 320, 256, 240 (id's default) and
 * 160. After them come 8 fixed views of the push wall, made here (fixedview): the player 3 tiles south, north, west
 * and east of it, facing it 10 degrees to either side of square, at pwallpos 16 and 48, every door shut, so that its
 * two faces are hit in all four quadrants and some rays pass it, which make test's random views don't reach; then 2
 * of shut doors, a vertical one from the east facing 170 degrees and a horizontal one from the south facing 100, so
 * that each kind of door is hit at angles 90 to 180, which make test's 64 random views don't reach (#66). id's
 * WallRefresh's set-up comes first, as in play; then for each view:
 * - the C, then the assembly, column by column (first to first + 1), from the same state: after each column,
 *   everything the cast and id's Hit routines leave is compared: pixx, angle, the tile steps, the steps, the tiles,
 *   the intercepts, tilehit, the column's wallheight, the post being built (postx, postwidth, postsource) and the
 *   state carried to the next column and frame (lastside, lastintercept, lasttilehit);
 * - then, after WallRefresh's last ScalePost, the posts (each as OO2_DrawPost is given it: its column, width,
 *   height and texture column), spotvis, and wallheight across the view;
 * - and for the views of one group of four in sixteen (the timed views: 8 of make test's 74 views, 64 of 1,010), the
 *   whole view in one call, the C's and the assembly's, each timed and each compared with the columns' results as
 *   above; and in them, after each of the assembly's columns, CalcHeight against CalcHeightC (below), and the draw
 *   sections' in-view compares (src/oo2/drawtest.c). Only in these views since the audit (#66, decision 1).
 * Before each cast, the globals the cast writes are set to a pattern, so a store the assembly misses can't pass by
 * holding what the column before left. The state carried from frame to frame goes on from view to view, as in play:
 * each view starts from the C's.
 * The compare fails if nothing is compared, or if the C's results don't reach every route (review F2 on #15): the
 * C reference counts them (raycast.c's oo2_castroutes): each kind of hit (a vertical or horizontal wall, door or
 * push wall) in each quadrant, a door passed because its half step leaves the tile and because it is open past the
 * point (each way), a push wall passed (each way), and the angle's wraps below 0 and from 3600. It fails too if no
 * wide post is drawn, spotvis is never marked, or fewer than half the views' results change.
 *
 * CalcHeight, FixedByFrac and the 8086's divide (OO2_IDiv) are cast816.s's too (W6's CalcHeight pull request, #15:
 * the owner's decisions on its plan, comment 9752), and both casts call them through id's Hit routines, so the
 * casts' compare can't see a fault in them. They are compared with their C references (WL_DRAW.C's CalcHeightC,
 * src/port/fixed.c's FixedByFracC and OO2_IDivC) first, before the views, by their own xorshift from the same seed
 * (the views' sequence stays S1's): FixedByFrac over every pair of a set of edge values (0, 1, 0xffff, 0x10000,
 * 2^22, each sign, INT32_MIN and INT32_MAX, against fractions with each sign, 1.0, and bits 16 to 30 set) and
 * 10,000 random pairs; the divide over every pair of edge numerators and divisors, every power of 2, the largest
 * numerator whose quotient fits 16 bits and the first that doesn't, and 10,000 random pairs; CalcHeight at each
 * width over edge views (mindist - 1, mindist and mindist + 1, negative nx, 64 tiles away, and nx >> 8 negative as
 * an int), each with the width's heightnumerator and again with one too big for the assembly's own divide, and
 * 2,500 random views with the width's heightnumerator, one in eight with a random one. On the card CalcHeightC
 * calls the assembly's FixedByFrac and OO2_IDiv, each compared on its own here, so its compare checks CalcHeight's
 * own steps around them: the intercepts less the view, the difference, the mindist clamp, nx >> 8 and the divide's
 * hand-over. Then in the timed views, after each of the assembly's columns, CalcHeight against CalcHeightC from
 * what the column left.
 * The assembly counts its own paths (cast816.s's oo2_divfast and the others): OO2_IDiv's own divide and its
 * hand-over to the C, and CalcHeight's calls, its clamp and its divides handed to the C. In the arithmetic each
 * path must be taken and, where both sides must occur, not always (until the audit, #66, each count had to equal
 * the test's own reckoning of the inputs too). In the views the counts are a record: S1's views never bring the player within
 * mindist of a wall, nor a divide the assembly hands to the C, so only the arithmetic's edges take those. It fails
 * too if a kind's results never vary:
 *
 *     wolf: casttest arithmetic: F FixedByFrac, D divides (A by the assembly's, C by the C's), H CalcHeight (K
 *           clamped, L by the C's divide), and N columns' CalcHeight, against the C's; in the views CalcHeight V,
 *           clamped W, by the C's divide X
 *
 * where A, C, K and L are the assembly's own counts, and the rest the compares
 *
 * DrawScaleds's steps and ThreeDRefresh's clear are cast816.s's too (OO2_Transform, OO2_SeenNear, OO2_NextStatic,
 * OO2_Farthest and OO2_ClearSpotvis: the owner's decisions on the plan in comment 9959 on #15). Their sections are
 * src/oo2/drawtest.c's, in this run: before the map is made, then after the C's cast of each timed view, from its
 * spotvis;
 * their check fails this test too, and their record is the "wolf: casttest draw: ..." line.
 */
#include <stdio.h>
#include <string.h>
#include <os.h>
#include "WL_DEF.H"

/* What WL_DRAW.C declares for the cast, as raycast.c does */
extern int16_t	midangle,angle,focaltx,focalty,viewtx,viewty,lastside,lasttilehit;
extern int32_t	lastintercept;
extern uint16_t	xpartialup,xpartialdown,ypartialup,ypartialdown;
extern uint16_t	tilehit,pixx;
extern int16_t	xtile,ytile,xtilestep,ytilestep;
extern int32_t	xintercept,yintercept,xstep,ystep;
fixed FixedByFrac (fixed a, fixed b);
extern fixed	viewx, viewy, viewcos, viewsin, mindist;
extern long		heightnumerator;

#define MAXVIEWS	1000u	/* S1's random views: make test runs the first CASTVIEWS of them (test/cast.test) */
#define NFIXED	10		/* the push wall's 8 views, then 2 of doors, after them */
#define SEED	0x5317A11Dul
#define NWIDTHS	4
#define PWALLX	40
#define PWALLY	24
#define KHZ		10230ul			/* the machine's cycles a millisecond */
#define NSHOW	5				/* the differences named */

static const uint16_t	widths[NWIDTHS] = {320, 256, 240, 160};

/* What one column leaves */
struct col
{
	int32_t		xintercept, yintercept, xstep, ystep, postsource, lastintercept;
	uint16_t	pixx, tilehit, wallheight, postx, postwidth;
	int16_t		angle, xtile, ytile, xtilestep, ytilestep, lastside, lasttilehit;
};

/* A post, as OO2_DrawPost is given it */
struct post
{
	int16_t			x;
	uint16_t		w, h;
	const uint8_t	*column;
};

/* What is carried from frame to frame */
struct carried
{
	int32_t		lastintercept, postsource;
	int16_t		lasttilehit;
	uint16_t	postx, postwidth;
	uint16_t	wallheight[MAXVIEWWIDTH];
};

#define MAXPOSTS	(MAXVIEWWIDTH + 2)

static struct col		*colc;				/* the C's columns, then the whole view's end */
static struct post		*postc, *posta, *posts;	/* the C's posts, the assembly's, and where the hook puts them */
static uint16_t			npostc, nposta, *nposts, overflow;
static byte				*visc;				/* the C's spotvis */
static struct carried	*start, *endc;		/* the view's start, and the C's end */
static uint16_t			ndoors;
static uint32_t			rs;
static fixed			vpx, vpy;
static int16_t			pangle;
static unsigned long	differ, compared, ncols, nposted, ncells;
static unsigned long	wide;
static unsigned long	ms[2][NWIDTHS], frames[NWIDTHS];
static uint32_t			last;
static uint16_t			changed;
static uint16_t			view, nviews;
static uint32_t			ar;					/* the arithmetic's own xorshift: the views' stay S1's */
static unsigned long	nfbf, ndiv, nheight, ncolheights;
static unsigned long	adivfast, adivc, ahcalls, ahclamp, ahcdiv;	/* the assembly's own counts, in the arithmetic */
/* What the assembly counts, of its own paths (src/oo2/cast816.s) */
extern unsigned long	oo2_divfast, oo2_divc, oo2_hcalls, oo2_hclamp, oo2_hcdiv;
static boolean			fbfvary, divvary, heightvary, colvary;
static uint32_t			fbffirst, divfirst;
static int16_t			heightfirst, colfirst;

/* xorshift32: S1's, the same sequence */
static uint32_t rnd (void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

/* S1's map (spikes/raycast/main.c), with id's doors' locks in doorobjlist */
static void wall (int16_t x, int16_t y)
{
	tilemap[x][y] = (byte)(1 + (x * 7 + y * 13) % 40);
}

static void spawndoor (int16_t x, int16_t y, boolean vertical)
{
	doorposition[ndoors] = 0;
	doorobjlist[ndoors].lock = (byte)(ndoors % 6);
	tilemap[x][y] = (byte)(ndoors | 0x80);
	if (vertical)
	{
		tilemap[x][y - 1] |= 0x40;
		tilemap[x][y + 1] |= 0x40;
	}
	else
	{
		tilemap[x - 1][y] |= 0x40;
		tilemap[x + 1][y] |= 0x40;
	}
	ndoors++;
}

static void makemap (void)
{
	int16_t	x, y, k, r;

	memset (tilemap, 0, sizeof tilemap);
	for (x = 0; x < MAPSIZE; x++)
		for (y = 0; y < MAPSIZE; y++)
			if (x == 0 || y == 0 || x == MAPSIZE - 1 || y == MAPSIZE - 1 || x % 16 == 0 || y % 16 == 0)
				wall (x, y);
	for (k = 1; k <= 3; k++)
		for (r = 0; r < 4; r++)
		{
			if ((k + r) % 3 == 0)
				tilemap[16 * k][16 * r + 8] = 0;
			else
				spawndoor (16 * k, 16 * r + 8, true);
			if ((k + r) % 3 == 1)
				tilemap[16 * r + 8][16 * k] = 0;
			else
				spawndoor (16 * r + 8, 16 * k, false);
		}
	for (x = 0; x < 4; x++)
		for (y = 0; y < 4; y++)
		{
			wall (16 * x + 5, 16 * y + 5);
			wall (16 * x + 11, 16 * y + 10);
		}
	tilemap[PWALLX][PWALLY] = 0xc0 | 5;
}

static boolean open8 (int16_t x, int16_t y)
{
	int16_t	dx, dy;

	for (dx = -1; dx <= 1; dx++)
		for (dy = -1; dy <= 1; dy++)
			if (tilemap[x + dx][y + dy])
				return false;
	return true;
}

static uint16_t frac16 (boolean any)
{
	uint32_t	r = rnd ();

	if (!any)
		return (uint16_t)(0x5800u + (uint16_t)(r % 0x5001u));
	switch ((uint16_t)(r & 3))
	{
	case 0:
		return 0;
	case 1:
		return 0x8000u;
	default:
		return (uint16_t)(r >> 8);
	}
}

/* S1's PickView */
static void pickview (void)
{
	int16_t		x, y;
	uint16_t	d;
	boolean		any = (rnd () & 7) == 0;

	for (d = 0; d < ndoors; d++)
		switch ((uint16_t)(rnd () & 3))
		{
		case 0:
			doorposition[d] = 0;
			break;
		case 1:
			doorposition[d] = 0xffffu;
			break;
		default:
			doorposition[d] = (uint16_t)(rnd () >> 8);
			break;
		}
	pwallpos = (uint16_t)(rnd () & 63);
	do
	{
		x = (int16_t)(1 + rnd () % (MAPSIZE - 2));
		y = (int16_t)(1 + rnd () % (MAPSIZE - 2));
	} while (tilemap[x][y] || (any && !open8 (x, y)));
	vpx = (fixed)((uint32_t)(uint16_t)x << 16 | frac16 (any));
	vpy = (fixed)((uint32_t)(uint16_t)y << 16 | frac16 (any));
	if (any && (rnd () & 1))
		pangle = (int16_t)((rnd () % 8) * 45);
	else
		pangle = (int16_t)(rnd () % ANGLES);
}

/* The push wall's views (the owner's decision on review F3, #15): the player 3 tiles from S1's push wall, south of it,
   north, west and east, facing it 10 degrees to either side of square, so that its rays meet each face in both of
   that face's quadrants, at pwallpos 16 and 48, so that some rays pass the moving wall; every door shut. At random
   views alone, the horizontal faces' hits in three quadrants come only after 984 views. */
static void fixedview (uint16_t k)
{
	static const int16_t	fx[4] = {PWALLX, PWALLX, PWALLX - 4, PWALLX + 4};
	static const int16_t	fy[4] = {PWALLY + 3, PWALLY - 4, PWALLY, PWALLY};
	static const int16_t	fa[4] = {90, 270, 0, 180};
	uint16_t				f = k / 2, d;

	for (d = 0; d < ndoors; d++)
		doorposition[d] = 0;
	if (k >= 8)		/* a shut door ahead, to the west of north: the vertical door at (16, 8), the horizontal at (24, 16) */
	{
		pwallpos = 16;
		vpx = (fixed)((k == 8 ? 19ul : 24ul) << 16 | 0x8000u);
		vpy = (fixed)((k == 8 ? 8ul : 19ul) << 16 | 0x8000u);
		pangle = k == 8 ? 170 : 100;
		return;
	}
	pwallpos = k & 1 ? 48 : 16;
	vpx = (fixed)((uint32_t)(uint16_t)fx[f] << 16 | 0x8000u);
	vpy = (fixed)((uint32_t)(uint16_t)fy[f] << 16 | 0x8000u);
	pangle = (int16_t)((fa[f] + (k & 1 ? 10 : 350)) % ANGLES);
}

/* id's WallRefresh's set-up, from the view's player (WL_DRAW.C) */
static void setup (void)
{
	viewangle = pangle;
	midangle = viewangle * (FINEANGLES / ANGLES);
	viewsin = sintable[viewangle];
	viewcos = costable[viewangle];
	viewx = vpx - FixedByFrac (focallength, viewcos);
	viewy = vpy + FixedByFrac (focallength, viewsin);
	focaltx = (int16_t)(viewx >> TILESHIFT);
	focalty = (int16_t)(viewy >> TILESHIFT);
	viewtx = (int16_t)(vpx >> TILESHIFT);
	viewty = (int16_t)(vpy >> TILESHIFT);
	xpartialdown = (uint16_t)(viewx & (TILEGLOBAL - 1));
	xpartialup = (uint16_t)(TILEGLOBAL - xpartialdown);
	ypartialdown = (uint16_t)(viewy & (TILEGLOBAL - 1));
	ypartialup = (uint16_t)(TILEGLOBAL - ypartialdown);
}

static void keep (struct carried *c)
{
	c->lastintercept = lastintercept;
	c->postsource = postsource;
	c->lasttilehit = lasttilehit;
	c->postx = postx;
	c->postwidth = postwidth;
	memcpy (c->wallheight, wallheight, sizeof c->wallheight);
}

static void restore (const struct carried *c)
{
	lastintercept = c->lastintercept;
	postsource = c->postsource;
	lasttilehit = c->lasttilehit;
	postx = c->postx;
	postwidth = c->postwidth;
	memcpy (wallheight, c->wallheight, sizeof c->wallheight);
}

static void record (struct col *c, uint16_t x)
{
	memset (c, 0, sizeof *c);
	c->xintercept = xintercept;
	c->yintercept = yintercept;
	c->xstep = xstep;
	c->ystep = ystep;
	c->postsource = postsource;
	c->lastintercept = lastintercept;
	c->pixx = pixx;
	c->tilehit = tilehit;
	c->wallheight = wallheight[x];
	c->postx = postx;
	c->postwidth = postwidth;
	c->angle = angle;
	c->xtile = xtile;
	c->ytile = ytile;
	c->xtilestep = xtilestep;
	c->ytilestep = ytilestep;
	c->lastside = lastside;
	c->lasttilehit = lasttilehit;
}

static void posthook (int16_t x, uint16_t w, uint16_t h, const uint8_t *column)
{
	struct post	*p;

	if (*nposts >= MAXPOSTS)
	{
		overflow++;
		return;
	}
	p = &posts[(*nposts)++];
	p->x = x;
	p->w = w;
	p->h = h;
	p->column = column;
}

static void diff (const char *what, uint16_t x, unsigned long a, unsigned long c)
{
	if (differ++ < NSHOW)
		printf ("wolf: casttest: view %u width %u %s %u: the assembly's %08lx, the C's %08lx\n", view, viewwidth,
				what, x, a, c);
}

/* A column's results against the C's */
static void comparecol (const struct col *a, const struct col *c, uint16_t x)
{
	compared++;
	if (!memcmp (a, c, sizeof *a))
		return;
	if (a->tilehit != c->tilehit)
		diff ("tilehit, column", x, a->tilehit, c->tilehit);
	else if (a->xintercept != c->xintercept)
		diff ("xintercept, column", x, (unsigned long)a->xintercept, (unsigned long)c->xintercept);
	else if (a->yintercept != c->yintercept)
		diff ("yintercept, column", x, (unsigned long)a->yintercept, (unsigned long)c->yintercept);
	else if (a->wallheight != c->wallheight)
		diff ("wallheight, column", x, a->wallheight, c->wallheight);
	else if (a->postsource != c->postsource)
		diff ("postsource, column", x, (unsigned long)a->postsource, (unsigned long)c->postsource);
	else if ((uint16_t)a->xtile != (uint16_t)c->xtile || (uint16_t)a->ytile != (uint16_t)c->ytile)
		diff ("xtile and ytile, column", x, (unsigned long)(uint16_t)a->xtile << 16 | (uint16_t)a->ytile,
			  (unsigned long)(uint16_t)c->xtile << 16 | (uint16_t)c->ytile);
	else if (a->xstep != c->xstep || a->ystep != c->ystep)
		diff ("xstep (or ystep), column", x, (unsigned long)a->xstep, (unsigned long)c->xstep);
	else
		diff ("state (pixx, angle, the tile steps, the post or the last), column", x,
			  (unsigned long)a->pixx << 16 | (uint16_t)a->angle, (unsigned long)c->pixx << 16 | (uint16_t)c->angle);
}

/* After the view's last ScalePost: the posts, spotvis and wallheight against the C's; last the columns' end */
static void compareview (const char *how)
{
	uint16_t	i;
	struct col	a;

	compared++;
	if (nposta != npostc)
		diff (how, nposta, nposta, npostc);
	else
		for (i = 0; i < npostc; i++)
			if (posta[i].x != postc[i].x || posta[i].w != postc[i].w || posta[i].h != postc[i].h ||
				posta[i].column != postc[i].column)
			{
				diff ("post", i, (unsigned long)(uint16_t)posta[i].x << 16 | posta[i].w,
					  (unsigned long)(uint16_t)postc[i].x << 16 | postc[i].w);
				break;
			}
	for (i = 0; i < MAPSIZE * MAPSIZE; i++)
		if ((&spotvis[0][0])[i] != visc[i])
		{
			diff ("spotvis, cell", i, (&spotvis[0][0])[i], visc[i]);
			break;
		}
	for (i = 0; i < viewwidth; i++)
		if (wallheight[i] != endc->wallheight[i])
		{
			diff ("wallheight across the view, column", i, wallheight[i], endc->wallheight[i]);
			break;
		}
	record (&a, viewwidth - 1);
	comparecol (&a, &colc[MAXVIEWWIDTH], viewwidth);
}

/* The C's results, which must vary */
static void count (void)
{
	uint16_t		i, cells = 0;
	struct oo2_crc	crc;
	uint32_t		v;

	for (i = 0; i < npostc; i++)
		if (postc[i].w > 1)
			wide++;
	for (i = 0; i < MAPSIZE * MAPSIZE; i++)
		cells += visc[i] != 0;
	ncols += viewwidth;
	nposted += npostc;
	ncells += cells;
	OO2_CrcStart (&crc);
	OO2_CrcBytes (&crc, colc, viewwidth * sizeof *colc);
	OO2_CrcBytes (&crc, postc, npostc * sizeof *postc);
	OO2_CrcBytes (&crc, visc, MAPSIZE * MAPSIZE);
	v = OO2_CrcEnd (&crc);
	if (view && v != last)
		changed++;
	last = v;
}

/* Before each cast: every global the cast writes set to a pattern no cast leaves, so a store the assembly misses
   differs from the C's whatever the column before left (review F1 on #15) */
static void poison (void)
{
	pixx = 0x5a5au;
	angle = xtile = ytile = xtilestep = ytilestep = (int16_t)0x5a5a;
	tilehit = 0x5a5au;
	xintercept = yintercept = xstep = ystep = (int32_t)0xa5a5a5a5ul;
}

/* CalcHeight against CalcHeightC, from what the column left: the intercepts its Hit routine gave CalcHeight */
static void colheight (uint16_t x)
{
	int16_t	a = (int16_t)CalcHeight (), c = (int16_t)CalcHeightC ();

	compared++;
	if (a != c)
		diff ("CalcHeight, column", x, (uint16_t)a, (uint16_t)c);
	if (!ncolheights++)
		colfirst = c;
	else if (c != colfirst)
		colvary = true;
}

/* The view column by column, by the C or the assembly, from the view's start; in the timed views (heights), with
   CalcHeight against CalcHeightC after each of the assembly's columns */
static void bycolumn (boolean byasm, boolean heights)
{
	uint16_t	x;
	struct col	a;

	restore (start);
	memset (spotvis, 0, sizeof spotvis);	/* ThreeDRefresh clears it each frame */
	lastside = -1;
	for (x = 0; x < viewwidth; x++)
		if (byasm)
		{
			poison ();
			OO2_CastRays (x, x + 1);
			record (&a, x);
			comparecol (&a, &colc[x], x);
			if (heights)
				colheight (x);
		}
		else
		{
			poison ();
			OO2_CastRaysC (x, x + 1);
			record (&colc[x], x);
		}
	FarScalePost ();	/* WallRefresh's: the last post */
}

/* The whole view in one call, timed */
static unsigned long whole (boolean byasm)
{
	unsigned long	t;

	restore (start);
	memset (spotvis, 0, sizeof spotvis);
	lastside = -1;
	poison ();
	t = tm_ms ();
	if (byasm)
		OO2_CastRays (0, viewwidth);
	else
		OO2_CastRaysC (0, viewwidth);
	FarScalePost ();
	return tm_ms () - t;
}

/* Tenths of a unit */
static void tenths (const char *what, unsigned long n, unsigned long d)
{
	unsigned long	v = d ? (n * 10 + d / 2) / d : 0;

	printf ("%s%lu.%lu", what, v / 10, v % 10);
}

/* A route's name (oo2port.h's OO2_ROUTE_...): a hit's in its quadrant, by the angles the quadrant's rays have */
static const char *routename (uint16_t k)
{
	static const char	*const hits[6] = {"a vertical wall", "a horizontal wall", "a vertical door",
							"a horizontal door", "a vertical push wall", "a horizontal push wall"};
	static const char	*const quads[4] = {"90 to 180", "180 to 270", "0 to 90", "270 to 360"};
	static const char	*const others[OO2_ROUTES - OO2_ROUTE_VDOOROUT] = {
							"a vertical door passed, its half step out of the tile",
							"a vertical door passed, open past the point",
							"a horizontal door passed, its half step out of the tile",
							"a horizontal door passed, open past the point", "a vertical push wall passed",
							"a horizontal push wall passed", "an angle below 0", "an angle of 3600 or more"};
	static char			name[64];

	if (k >= OO2_ROUTE_VDOOROUT)
		return others[k - OO2_ROUTE_VDOOROUT];
	sprintf (name, "%s hit, at angles %s", hits[k / 4], quads[k % 4]);
	return name;
}

/* The arithmetic: CalcHeight, FixedByFrac and OO2_IDiv, the assembly's against the C's (src/oo2/cast816.s against
   WL_DRAW.C's CalcHeightC and src/port/fixed.c's FixedByFracC and OO2_IDivC), at their edges and at random */
static uint32_t arnd (void)
{
	ar ^= ar << 13;
	ar ^= ar >> 17;
	ar ^= ar << 5;
	return ar;
}

static void adiff (const char *what, unsigned long p, unsigned long q, unsigned long a, unsigned long c)
{
	if (differ++ < NSHOW)
		printf ("wolf: casttest: %s (%08lx, %08lx): the assembly's %08lx, the C's %08lx\n", what, p, q, a, c);
}

static void afbf (int32_t a, int32_t b)
{
	uint32_t	x = (uint32_t)FixedByFrac (a, b), c = (uint32_t)FixedByFracC (a, b);

	compared++;
	if (x != c)
		adiff ("FixedByFrac", (uint32_t)a, (uint32_t)b, x, c);
	if (!nfbf++)
		fbffirst = c;
	else if (c != fbffirst)
		fbfvary = true;
}

static void adiv (int32_t n, int16_t d)
{
	uint32_t	x, c;

	if (!d)
		return;					/* the C's Quit, as the 8086's fault */
	x = OO2_IDiv (n, d);
	c = OO2_IDivC (n, d);
	compared++;
	if (x != c)
		adiff ("OO2_IDiv", (uint32_t)n, (uint16_t)d, x, c);
	if (!ndiv++)
		divfirst = c;
	else if (c != divfirst)
		divvary = true;
}

/* CalcHeight from these, every global it reads set */
static void aheight (fixed vx, fixed vy, fixed vc, fixed vs, fixed gx, fixed gy, long hn)
{
	int16_t	a, c;
	fixed	nx = FixedByFracC (gx, vc) - FixedByFracC (gy, vs);
	boolean	clamp = nx < mindist;
	int16_t	d;

	if (clamp)
		nx = mindist;
	d = (int16_t)(nx >> 8);
	if (!d)
		return;					/* a divide by 0: never in the game, a Quit in the C */
	viewx = vx, viewy = vy, viewcos = vc, viewsin = vs, heightnumerator = hn;
	xintercept = vx + gx, yintercept = vy + gy;
	a = (int16_t)CalcHeight ();
	c = (int16_t)CalcHeightC ();
	compared++;
	if (a != c)
		adiff ("CalcHeight, gx and gy", (uint32_t)gx, (uint32_t)gy, (uint16_t)a, (uint16_t)c);
	if (!nheight++)
		heightfirst = c;
	else if (c != heightfirst)
		heightvary = true;
}

/* A sine or cosine: sintable's sign and magnitude, a fraction, or (one in eight) any 32 bits */
static fixed afrac (void)
{
	uint32_t	r = arnd ();

	return (fixed)((r & 7) ? (r & 0x8000ffffu) : arnd ());
}

static void arith (void)
{
	static const int32_t	as[] = {0, 1, -1, 0xffff, -0xffffl, 0x10000l, -0x10000l, 0x3fffffl, -0x400000l,
								0x12345678l, -0x12345678l, 0x7fffffffl, (int32_t)0x80000000ul};
	static const uint32_t	bs[] = {0, 1, 0x8000, 0xffff, 0x80000001ul, 0x80008000ul, 0x8000fffful, 0x10000ul,
								0x80010000ul, 0x7fff1234ul, 0xffff0001ul, 0x80000000ul};
	static const int32_t	ns[] = {0, 1, 0x7fff, 0x8000, 0xffff, 0x10000l, 0x29000l, 0x57ffffl, 0x7fffffffl, -1,
								-0x10000l, (int32_t)0x80000000ul};
	static const int16_t	ds[] = {1, 2, 3, 88, 89, 0x1234, 0x7fff, -1, -2, -88, (int16_t)0x8000};
	static const uint32_t	cs[] = {0xffffu, 0x80008000ul, 0x10000ul, 0x80000000ul, 1, 0x8000b505ul};
	static const uint32_t	ss[] = {0, 0xffffu, 0x8000fffful, 0x4000u};
	static const int32_t	gxs[] = {0, 0x5800, 0x5801, 0x5802, -0x5800, 0x10000l, 0x400000l, -0x400000l, 0x7fffffl,
								0x810000l};	/* the last: nx >> 8 negative as an int, so the C's divide */
	static const int32_t	gys[] = {0, 0x5800, -0x400000l, 0x12345l};
	uint16_t	i, j, k, w;
	int16_t		d;
	int32_t		n;
	fixed		vx = 0x208000l, vy = 0x184000l;
	long		hn0, hn;

	ar = SEED;
	for (i = 0; i < sizeof as / sizeof as[0]; i++)
		for (j = 0; j < sizeof bs / sizeof bs[0]; j++)
			afbf (as[i], (int32_t)bs[j]);
	for (i = 0; i < 10000; i++)
	{
		n = (int32_t)arnd ();
		afbf (i & 1 ? n : n % 0x400000l, afrac ());
	}

	oo2_divfast = oo2_divc = 0;
	for (i = 0; i < sizeof ns / sizeof ns[0]; i++)
		for (j = 0; j < sizeof ds / sizeof ds[0]; j++)
			adiv (ns[i], ds[j]);
	for (d = 1; d > 0 && d <= 0x4000; d <<= 1)
		for (j = 0; j < sizeof ns / sizeof ns[0]; j++)
			adiv (ns[j], d);
	for (j = 0; j < sizeof ds / sizeof ds[0]; j++)
		if (ds[j] > 0)
		{
			adiv ((int32_t)((uint32_t)(uint16_t)ds[j] << 16) - 1, ds[j]);	/* the largest the quotient fits */
			adiv ((int32_t)((uint32_t)(uint16_t)ds[j] << 16), ds[j]);		/* and the first it doesn't */
			adiv ((int32_t)((uint32_t)(uint16_t)(ds[j] - 1) << 16), ds[j]);
		}
	for (i = 0; i < 10000; i++)
	{
		d = (int16_t)arnd ();
		if (i & 1)
		{
			d &= 0x7fff;
			n = (int32_t)(arnd () % ((uint32_t)(uint16_t)(d ? d : 1) << 16));
		}
		else
			n = (int32_t)arnd ();
		adiv (n, d);
	}
	adivfast = oo2_divfast, adivc = oo2_divc;

	/* CalcHeightC calls the assembly's FixedByFrac and OO2_IDiv, so from here only CalcHeight's own counts are read */
	oo2_hcalls = oo2_hclamp = oo2_hcdiv = 0;
	for (w = 0; w < NWIDTHS; w++)
	{
		viewwidth = widths[w];
		CalcProjection (focallength);
		hn0 = heightnumerator;	/* the width's own; aheight sets the global to what it is given */
		for (hn = hn0; ; hn = 0x7fffffl)	/* and one too big for the assembly's divide: the C's, on purpose */
		{
			for (i = 0; i < sizeof cs / sizeof cs[0]; i++)
				for (j = 0; j < sizeof ss / sizeof ss[0]; j++)
					for (k = 0; k < sizeof gxs / sizeof gxs[0]; k++)
					{
						aheight (vx, vy, (fixed)cs[i], (fixed)ss[j], gxs[k], gys[k % 4], hn);
						aheight (vx, vy, (fixed)cs[i], (fixed)ss[j], gxs[k], 0, hn);
					}
			if (hn != hn0)
				break;
		}
		for (i = 0; i < 2500; i++)
		{
			vx = (fixed)(arnd () & 0x3fffffl), vy = (fixed)(arnd () & 0x3fffffl);
			aheight (vx, vy, afrac (), afrac (), (fixed)(arnd () & 0x3fffffl) - vx, (fixed)(arnd () & 0x3fffffl) - vy,
					i & 7 ? hn0 : (long)(arnd () & 0xffffffl));
		}
		heightnumerator = hn0;
	}
	ahcalls = oo2_hcalls, ahclamp = oo2_hclamp, ahcdiv = oo2_hcdiv;
}

/* 0 if every view gave the same results from both */
int OO2_CastTest (uint16_t nrandom)
{
	uint16_t		w, k;
	boolean			ok = true;
	unsigned long	t = tm_ms ();

	colc = malloc ((MAXVIEWWIDTH + 1) * sizeof *colc);
	postc = malloc (MAXPOSTS * sizeof *postc);
	posta = malloc (MAXPOSTS * sizeof *posta);
	visc = malloc (MAPSIZE * MAPSIZE);
	start = malloc (sizeof *start);
	endc = malloc (sizeof *endc);
	if (!colc || !postc || !posta || !visc || !start || !endc)
	{
		printf ("wolf: casttest: no memory for its records\nwolf: FAIL\n");
		return 1;
	}
	arith ();
	OO2_DrawTestArith ();	/* DrawScaleds's steps and the clear (src/oo2/drawtest.c), before the map */
	makemap ();
	memset (oo2_castroutes, 0, sizeof oo2_castroutes);
	oo2_hcalls = oo2_hclamp = oo2_hcdiv = 0;	/* now the views': the Hit routines' and colheight's */
	rs = SEED;
	oo2_posthook = posthook;
	nviews = nrandom + NFIXED;
	for (view = 0; view < nviews; view++)
	{
		w = view % NWIDTHS;
		viewwidth = widths[w];
		CalcProjection (focallength);
		if (view < nrandom)
			pickview ();
		else
			fixedview (view - nrandom);
		setup ();
		keep (start);

		posts = postc, nposts = &npostc, npostc = 0;
		bycolumn (false, false);
		record (&colc[MAXVIEWWIDTH], viewwidth - 1);
		memcpy (visc, spotvis, MAPSIZE * MAPSIZE);
		keep (endc);
		count ();
		OO2_DrawTestView (view);

		posts = posta, nposts = &nposta, nposta = 0;
		bycolumn (true, view / NWIDTHS % 16 == 0);
		compareview ("posts, the assembly's columns'");

		if (view / NWIDTHS % 16 == 0)
		{
			posts = posta, nposts = &nposta, nposta = 0;
			ms[0][w] += whole (true);
			compareview ("posts, the assembly's whole view's");
			posts = posta, nposts = &nposta, nposta = 0;
			ms[1][w] += whole (false);
			compareview ("posts, the C's whole view's");
			frames[w]++;
		}
		restore (endc);
	}
	oo2_posthook = NULL;

	if (!compared || !ncols || !nposted || !ncells)
	{
		printf ("wolf: casttest: nothing compared\n");
		ok = false;
	}
	else
	{
		for (k = 0; k < OO2_ROUTES; k++)
			if (!oo2_castroutes[k])
			{
				printf ("wolf: casttest: the C never took the route of %s\n", routename (k));
				ok = false;
			}
		if (!adivfast || !adivc || !ahcalls || !ahclamp || ahclamp == ahcalls || !ahcdiv || ahcdiv == ahcalls
				|| !oo2_hcalls || !nfbf || !ncolheights)
		{
			printf ("wolf: casttest: the assembly took too few of its paths: OO2_IDiv's divide %lu and hand-over %lu; "
					"CalcHeight %lu, clamped %lu, by the C's divide %lu; in the views CalcHeight %lu, clamped %lu\n",
					adivfast, adivc, ahcalls, ahclamp, ahcdiv, oo2_hcalls, oo2_hclamp);
			ok = false;
		}
		if (!nfbf || !ndiv || !nheight || !ncolheights)
		{
			printf ("wolf: casttest: the arithmetic compared too little: %lu FixedByFrac, %lu divides, %lu CalcHeight,"
					" %lu by column\n", nfbf, ndiv, nheight, ncolheights);
			ok = false;
		}
		if (!fbfvary || !divvary || !heightvary || !colvary)
		{
			printf ("wolf: casttest: the arithmetic's results don't vary: FixedByFrac %d, the divide %d, CalcHeight %d,"
					" by column %d\n", fbfvary, divvary, heightvary, colvary);
			ok = false;
		}
		if (OO2_DrawTestCheck ())
			ok = false;
		if (!wide || changed < nviews / 2)
		{
			printf ("wolf: casttest: the C's results don't vary enough to compare: %lu wide posts, %u views of %u "
					"changed\n", wide, changed, nviews);
			ok = false;
		}
	}
	if (overflow)
	{
		printf ("wolf: casttest: %u posts past the record's %u\n", overflow, MAXPOSTS);
		ok = false;
	}
	if (differ)
	{
		printf ("wolf: casttest: %lu compares, %lu differ\n", compared, differ);
		ok = false;
	}
	if (!ok)
	{
		printf ("wolf: FAIL\n");
		return 1;
	}
	printf ("wolf: casttest arithmetic: %lu FixedByFrac, %lu divides (%lu by the assembly's, %lu by the C's), "
			"%lu CalcHeight (%lu clamped, %lu by the C's divide), and %lu columns' CalcHeight, against the C's; "
			"in the views CalcHeight %lu, clamped %lu, by the C's divide %lu\n",
			nfbf, ndiv, adivfast, adivc, nheight, ahclamp, ahcdiv, ncolheights, oo2_hcalls, oo2_hclamp, oo2_hcdiv);
	OO2_DrawTestReport ();
	printf ("wolf: casttest routes:");
	for (k = 0; k < OO2_ROUTES; k++)
		printf (" %lu", oo2_castroutes[k]);
	printf ("; %lu wide posts; %u views of %u changed; the last view's C %08lx\n", wide, changed, nviews,
			(unsigned long)last);
	for (k = 0; k < NWIDTHS; k++)
	{
		printf ("wolf: casttest time: width %u: the assembly ", widths[k]);
		tenths ("", ms[0][k], frames[k]);
		tenths (" ms a frame, the C ", ms[1][k], frames[k]);
		tenths (" ms; cycles a ray: the assembly ", ms[0][k] * KHZ, frames[k] * widths[k]);
		tenths (", the C ", ms[1][k] * KHZ, frames[k] * widths[k]);
		printf (", over %lu frames\n", frames[k]);
	}
	printf ("wolf: casttest time: the whole test %lu ms\n", tm_ms () - t);
	printf ("wolf: casttest %u views, %lu columns, %lu posts, %lu cells, 0 differ: pass\n", nviews, ncols, nposted,
			ncells);
	return 0;
}
