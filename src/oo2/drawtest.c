/*
 * drawtest.c: DrawScaleds's steps and ThreeDRefresh's clear in 65816 assembly (src/oo2/cast816.s) against their C
 * references (WL_DRAW.C's OO2_TransformC, OO2_SeenNearC, OO2_NextStaticC and OO2_FarthestC, and id's memset), on the
 * card, as sections of -oocasttest (src/oo2/casttest.c), in the same run (W6, #15: the owner's decisions on the plan
 * in comment 9959, "as recommended on all four"). The cast test calls OO2_DrawTestArith before its views, then
 * OO2_DrawTestView after the C's cast of each view, then OO2_DrawTestCheck, which says what failed, and at a pass
 * OO2_DrawTestReport:
 *
 *     wolf: casttest draw: transforms T close K negative N zero Z scale32 B Cdivide D seen S -1 P1 ... +63 P8
 *           walled W unseen U statics F deleted E unseen V end L searches O least M none X clears Y; C compared;
 *           A ms before the views, B in them
 *
 * that is: T transforms, K of them too close, N with a negative product, Z with a quotient of 0, B with scale past
 * 16 bits and D with the height by the C's divide; the nine-tile answers, by the tile itself, by each neighbour in
 * id's order, unseen though a neighbour is seen (a wall), and unseen with none of the nine seen; the statics found,
 * the deleted and the unseen passed, and the end; the farthest searches, the new leasts in them and the searches
 * that find none; the clears: the assembly's own counts. The counts and the times are a record.
 *
 * By its own xorshift from the cast test's seed (the views' sequence stays S1's):
 * - OO2_Transform: at each of the four widths (its scale, centerx and heightnumerator), points whose nx is mindist -
 *   1, mindist and mindist + 1, and 64 tiles away, against ny of each sign and at the edges of 32 bits, at both
 *   objects' sizes; again with a heightnumerator too big for the assembly's divide; then 10,000 random points, views
 *   and sizes, one in eight with a random scale (past 16 bits too), centerx or heightnumerator. Then in the timed
 *   views, every tile the view's spotvis marks, from the view (TransformTile's point, its centre; every other tile at
 *   TransformActor's size).
 * - OO2_SeenNear: every tile from 65 to 4,030 (whose neighbours are all in the map) over random spotvis and tilemap
 *   patterns, sparse and dense; then the same over the view's spotvis and the cast test's map, in one group of four
 *   views in sixteen (the timed views').
 * - OO2_NextStatic: the steps through a list of 0 to 400 statics (MAXSTATS) in a block off the data bank, at random
 *   cells of spotvis, one in four deleted, the last one seen in half the lists, as id's loop takes them: in random
 *   patterns, then in the timed views.
 * - OO2_Farthest: id's whole sort of vislist, the farthest of the rest drawn each time (its height then 32000), over
 *   lists of 0 to 50 objects: many equal heights, all equal, wide, and heights past 32000 and negative (so that
 *   some searches find none, and farthest stays).
 * - OO2_ClearSpotvis: spotvis filled, cleared, then every byte must be 0 and the bytes on either side unchanged.
 * Before each call, what the routine writes is set to a pattern, the same for the C and the assembly. The assembly
 * counts its own paths (cast816.s's oo2_dpaths); each path must be taken, and a transform must be both too close and
 * not (#66: the counts were equal to the test's own reckoning of the inputs until the owner's decision 1 on the audit,
 * comment 10425). It fails too if nothing is compared or a routine's results never vary.
 * In the views, the transforms of the tiles spotvis marks, the statics and the nine-tile test run in one group of
 * four views in sixteen (the timed views', #66); the sections before the views run in full.
 */
#include <stdio.h>
#include <string.h>
#include <os.h>
#include "WL_DEF.H"

#define SEED	0x5317A11Dul
#define NSHOW	5
#define NWIDTHS	4
#define MAXVIS	50		/* WL_DRAW.C's MAXVISABLE */
#define ACTORSIZE	0x4000	/* WL_DRAW.C's */
#define FIRST	65		/* the first and the last tile whose eight neighbours are all in the map */
#define LAST	(MAPSIZE * MAPSIZE - 66)

/* WL_DRAW.C's */
typedef struct
{
	int	viewx,
		viewheight,
		shapenum;
} visobj_t;
extern visobj_t	vislist[MAXVIS], *visptr, *visstep, *farthest;
extern fixed	viewx, viewy, viewcos, viewsin, mindist;
extern long		heightnumerator;

/* What the assembly counts, of its own paths, in this order (src/oo2/cast816.s's oo2_dpaths): OO2_Transform's calls,
   too close, a negative product, a quotient of 0, scale past 16 bits and a height by the C's divide; OO2_SeenNear's
   answers (seen by the tile, by each neighbour in id's order, unseen by a wall, none seen); OO2_NextStatic's statics found, deleted and
   unseen ones passed, and laststatobj returned; OO2_Farthest's calls, new leasts and none found; the clears */
#define NPATHS	25
extern unsigned long	oo2_dpaths[NPATHS];
static const char		pathnames[] = "transforms close negative zero scale32 Cdivide seen -1 +1 -65 -64 -63 +65 +64 +63 "
							"walled unseen statics deleted unseen end searches least none clears";

static const uint16_t	widths[NWIDTHS] = {320, 256, 240, 160};
static const int16_t	noff[8] = {-1, 1, -65, -64, -63, 65, 64, 63};	/* id's order */

static uint32_t			dr;
static unsigned long	compared, differ;
static unsigned long	xedge[3];	/* the transforms at mindist - 1, mindist and mindist + 1: the inputs reach the edge */
static boolean			vxvary, vhvary, nearvary, statvary, farvary;
static int16_t			vxfirst, vhfirst, nearfirst;
static uint16_t			statfirst, farfirst;
static boolean			anyvx, anyvh, anynear, anystat, anyfar;
static unsigned long	tarith, tviews;		/* the card's time, before the views and in them: a record */
static statobj_t		*stats;
static uint16_t			*cseq;

static uint32_t drnd (void)
{
	dr ^= dr << 13;
	dr ^= dr >> 17;
	dr ^= dr << 5;
	return dr;
}

static void ddiff (const char *what, unsigned long p, unsigned long q, unsigned long a, unsigned long c)
{
	if (differ++ < NSHOW)
		printf ("wolf: casttest: %s (%08lx, %08lx): %08lx, the C %08lx\n", what, p, q, a, c);
}

static void vary16 (boolean *any, boolean *vary, int16_t *first, int16_t v)
{
	if (!*any)
		*any = true, *first = v;
	else if (v != *first)
		*vary = true;
}

/* OO2_Transform against OO2_TransformC, from what is set now */
static void xform (fixed gx, fixed gy, fixed size)
{
	int16_t		ra, rc, cvx, cvh;
	fixed		cnx, cny;

	oo2_nx = oo2_ny = (fixed)0xa5a5a5a5ul;
	oo2_vx = oo2_vh = 0x5a5a;
	rc = (int16_t)OO2_TransformC (gx, gy, size);
	cnx = oo2_nx, cny = oo2_ny, cvx = (int16_t)oo2_vx, cvh = (int16_t)oo2_vh;
	oo2_nx = oo2_ny = (fixed)0xa5a5a5a5ul;
	oo2_vx = oo2_vh = 0x5a5a;
	ra = (int16_t)OO2_Transform (gx, gy, size);
	compared++;
	if (ra != rc)
		ddiff ("Transform", (uint32_t)gx, (uint32_t)gy, (uint16_t)ra, (uint16_t)rc);
	else if (oo2_nx != cnx)
		ddiff ("Transform nx", (uint32_t)gx, (uint32_t)gy, (uint32_t)oo2_nx, (uint32_t)cnx);
	else if (oo2_ny != cny)
		ddiff ("Transform ny", (uint32_t)gx, (uint32_t)gy, (uint32_t)oo2_ny, (uint32_t)cny);
	else if ((int16_t)oo2_vx != cvx)
		ddiff ("Transform x", (uint32_t)gx, (uint32_t)gy, (uint16_t)oo2_vx, (uint16_t)cvx);
	else if ((int16_t)oo2_vh != cvh)
		ddiff ("Transform height", (uint32_t)gx, (uint32_t)gy, (uint16_t)oo2_vh, (uint16_t)cvh);

	if (cnx >= mindist - 1 && cnx <= mindist + 1)
		xedge[(uint16_t)(cnx - (mindist - 1))]++;
	if (cnx < mindist)
		return;					/* too close: x and height aren't set */
	vary16 (&anyvx, &vxvary, &vxfirst, cvx);
	vary16 (&anyvh, &vhvary, &vhfirst, cvh);
}

/* A sine or cosine: sintable's sign and magnitude, a fraction, or (one in eight) any 32 bits */
static fixed dfrac (void)
{
	uint32_t	r = drnd ();

	return (fixed)((r & 7) ? (r & 0x8000ffffu) : drnd ());
}

static void transforms (void)
{
	static const int32_t	gys[] = {0, 1, -1, 0x8000l, -0x8000l, 0x10000l, -0x10000l, 0x400000l, -0x400000l,
								0x7fffffffl, (int32_t)0x80000000ul};
	static const int32_t	sizes[2] = {0x2000, ACTORSIZE};
	uint16_t	w, i, j, k, s;
	long		hn0, hn;
	fixed		scale0;
	int16_t		cx0;
	int32_t		t;

	for (w = 0; w < NWIDTHS; w++)
	{
		viewwidth = widths[w];
		CalcProjection (focallength);
		hn0 = heightnumerator;
		viewcos = 0xffffl, viewsin = 0;	/* nx is FixedByFrac (gx, 0xffff) less the size: gx - 1 or gx */
		for (hn = hn0; ; hn = 0x7fffffl)
		{
			heightnumerator = hn;
			for (s = 0; s < 2; s++)
				for (k = 0; k < 4; k++)
				{
					t = k < 3 ? mindist - 1 + k : 0x400000l;	/* nx at mindist's edge, and 64 tiles away */
					for (i = 0; i < 6; i++)
						for (j = 0; j < sizeof gys / sizeof gys[0]; j++)
							xform (t + sizes[s] - 2 + i, gys[j], sizes[s]);
				}
			if (hn != hn0)
				break;
		}
		heightnumerator = hn0;
		scale0 = scale, cx0 = centerx;
		for (i = 0; i < 2500; i++)
		{
			viewcos = dfrac (), viewsin = dfrac ();
			if (!(drnd () & 7))
				scale = (fixed)(drnd () & 1 ? drnd () : drnd () & 0xffff);
			if (!(drnd () & 7))
				centerx = (int)drnd ();
			if (!(drnd () & 7))
				heightnumerator = (long)drnd ();
			xform (drnd () & 7 ? (fixed)(drnd () & 0x7fffffl) - 0x400000l : (fixed)drnd (),
				   drnd () & 7 ? (fixed)(drnd () & 0x7fffffl) - 0x400000l : (fixed)drnd (),
				   drnd () & 1 ? 0x2000 : (drnd () & 3 ? ACTORSIZE : (fixed)drnd ()));
			scale = scale0, centerx = cx0, heightnumerator = hn0;
		}
	}
}

/* OO2_SeenNear against OO2_SeenNearC at tile s */
static void seenat (uint16_t s)
{
	int16_t		a, c;
	uint16_t	k, i;
	byte		*vis = &spotvis[0][0], *tile = &tilemap[0][0];

	c = (int16_t)OO2_SeenNearC (s);
	a = (int16_t)OO2_SeenNear (s);
	compared++;
	if (a != c)
		ddiff ("SeenNear", s, vis[s], (uint16_t)a, (uint16_t)c);
	k = 10;					/* none of the nine seen */
	for (i = 0; i < 8; i++)
		if (vis[s + noff[i]])
			k = 9;				/* one seen, but if no answer below, a wall */
	if (vis[s])
		k = 0;
	else
		for (i = 0; i < 8; i++)
			if (vis[s + noff[i]] && !tile[s + noff[i]])
			{
				k = i + 1;
				break;
			}
	if ((k < 9) != (c != 0))
		ddiff ("SeenNearC reckoned", s, k, (uint16_t)a, (uint16_t)c);
	vary16 (&anynear, &nearvary, &nearfirst, c);
}

static void nears (void)
{
	uint16_t	s;

	for (s = FIRST; s <= LAST; s++)
		seenat (s);
}

/* The statics' steps: n statics at random cells of spotvis, one in four deleted, the last seen if lastseen */
static void statics (uint16_t n, boolean lastseen)
{
	statobj_t	*save = laststatobj, *pa, *pc, *p;
	uint16_t	i, cell, steps = 0;
	uint32_t	r;

	for (i = 0; i < n; i++)
	{
		r = drnd ();
		cell = (uint16_t)(r % (MAPSIZE * MAPSIZE));
		stats[i].tilex = (byte)(cell >> 6);
		stats[i].tiley = (byte)(cell & 63);
		stats[i].visspot = &spotvis[0][0] + cell;
		stats[i].shapenum = (r >> 12 & 3) ? (int)(r >> 16 & 511) : -1;
		stats[i].flags = (byte)(r >> 24);
		stats[i].itemnumber = 0;
	}
	if (lastseen && n)
		for (cell = 0; cell < MAPSIZE * MAPSIZE; cell++)
			if ((&spotvis[0][0])[cell])
			{
				stats[n - 1].visspot = &spotvis[0][0] + cell;
				stats[n - 1].shapenum = 1;
				break;
			}
	laststatobj = &stats[n];
	pc = pa = stats;
	for (;;)
	{
		for (p = pc; p != laststatobj; p++)	/* the test's own reckoning of the next seen */
			if (p->shapenum != -1 && *p->visspot)
				break;
		pc = OO2_NextStaticC (pc);
		pa = OO2_NextStatic (pa);
		compared++;
		if (pa != pc || p != pc)
		{
			ddiff ("NextStatic", n, steps, (uint16_t)(pa - stats), (uint16_t)(pc - stats));
			break;
		}
		steps++;
		if (pc == laststatobj)
			break;
		if (!anystat)
			anystat = true, statfirst = (uint16_t)(pc - stats);
		else if ((uint16_t)(pc - stats) != statfirst)
			statvary = true;
		pa = pc = pc + 1;
	}
	laststatobj = save;
}

/* A list of n objects for the sort, from the xorshift: heights by kind; and farthest set to one of them */
static void makelist (uint16_t n, uint16_t kind)
{
	uint16_t	i;
	int16_t		h;
	uint32_t	r;

	for (i = 0; i < n; i++)
	{
		r = drnd ();
		switch (kind)
		{
		case 0:
			h = (int16_t)(r & 15);					/* many ties */
			break;
		case 1:
			h = (int16_t)(r % 2000);
			break;
		case 2:
			h = 77;									/* all equal */
			break;
		default:									/* past 32000, and negative */
			h = (int16_t)(r & 1 ? 31997 + (uint16_t)((r >> 8) % 7) : (int16_t)((r >> 8) % 7) - 3);
			break;
		}
		vislist[i].viewheight = h;
		vislist[i].viewx = (int)(r >> 16);
		vislist[i].shapenum = (int)i;
	}
	visptr = &vislist[n];
	farthest = &vislist[(uint16_t)(drnd () % MAXVIS)];
}

/* id's sort of n objects, the farthest of the rest drawn each time: by OO2_FarthestC, then from the same list by
   OO2_Farthest, the order compared. With none, one search, which finds none */
static void sortcase (uint16_t n, uint16_t kind)
{
	uint32_t	seed = dr;
	uint16_t	i, m = n ? n : 1, a;

	makelist (n, kind);
	for (i = 0; i < m; i++)
	{
		visstep = NULL;
		OO2_FarthestC ();
		cseq[i] = (uint16_t)(farthest - vislist);
		farthest->viewheight = 32000;
	}
	dr = seed;
	makelist (n, kind);
	for (i = 0; i < m; i++)
	{
		visstep = NULL;
		OO2_Farthest ();
		a = (uint16_t)(farthest - vislist);
		compared++;
		if (a != cseq[i])
		{
			ddiff ("Farthest", n, i, a, cseq[i]);
			break;
		}
		if (visstep != visptr)
		{
			ddiff ("Farthest visstep", n, i, (uint16_t)(visstep - vislist), n);
			break;
		}
		if (!anyfar)
			anyfar = true, farfirst = a;
		else if (a != farfirst)
			farvary = true;
		farthest->viewheight = 32000;
	}
}

static void sorts (void)
{
	uint16_t	i;

	for (i = 0; i < 4; i++)
	{
		sortcase (0, i);
		sortcase (1, i);
		sortcase (MAXVIS, i);
	}
	for (i = 0; i < 400; i++)
		sortcase ((uint16_t)(drnd () % (MAXVIS + 1)), i & 3);
}

static void clear (void)
{
	byte		*vis = &spotvis[0][0];
	byte		before[2], after[2];
	uint16_t	i, k, left;

	for (k = 0; k < 4; k++)
	{
		for (i = 0; i < MAPSIZE * MAPSIZE; i++)
			vis[i] = (byte)(drnd () | 1);
		memcpy (before, vis - 2, 2);
		memcpy (after, vis + MAPSIZE * MAPSIZE, 2);
		OO2_ClearSpotvis ();
		compared++;
		for (i = 0, left = 0; i < MAPSIZE * MAPSIZE; i++)
			left += vis[i] != 0;
		if (left)
			ddiff ("ClearSpotvis left", left, MAPSIZE * MAPSIZE, left, 0);
		if (memcmp (before, vis - 2, 2) || memcmp (after, vis + MAPSIZE * MAPSIZE, 2))
			ddiff ("ClearSpotvis beside", 0, 0, 1, 0);
	}
}

/* A random pattern in spotvis and tilemap: one cell in 2^v seen, one in 2^t a wall */
static void pattern (uint16_t v, uint16_t t)
{
	uint16_t	i;

	for (i = 0; i < MAPSIZE * MAPSIZE; i++)
	{
		(&spotvis[0][0])[i] = (byte)!(drnd () & (uint32_t)((1u << v) - 1));
		(&tilemap[0][0])[i] = (drnd () & (uint32_t)((1u << t) - 1)) ? 0 : (byte)(1 + (drnd () & 63));
	}
}

/* Before the views: the arithmetic and the patterns. It uses tilemap and spotvis, which the views set again */
void OO2_DrawTestArith (void)
{
	static const uint16_t	vs[4][2] = {{1, 1}, {4, 1}, {4, 2}, {6, 1}};
	uint16_t		i;
	unsigned long	t = tm_ms ();

	dr = SEED ^ 0x0d7au;
	stats = malloc ((MAXSTATS + 1) * sizeof *stats);
	cseq = malloc (MAXVIS * sizeof *cseq);
	if (!stats || !cseq)
	{
		ddiff ("draw memory", 0, 0, 0, 0);
		return;
	}
	memset (oo2_dpaths, 0, sizeof oo2_dpaths);
	transforms ();
	for (i = 0; i < 4; i++)
	{
		pattern (vs[i][0], vs[i][1]);
		nears ();
		statics (0, false);
		statics (1, true);
		statics (MAXSTATS, true);
		statics ((uint16_t)(drnd () % (MAXSTATS + 1)), false);
	}
	sorts ();
	clear ();
	tarith = tm_ms () - t;
}

/* In a view, after the C's cast: the view's spotvis, the cast test's map and the view's set-up */
void OO2_DrawTestView (uint16_t view)
{
	uint16_t		x, y;
	unsigned long	t = tm_ms ();

	if (!stats || view / NWIDTHS % 16)
		return;					/* one group of four views in sixteen (#66) */
	for (x = 0; x < MAPSIZE; x++)
		for (y = 0; y < MAPSIZE; y++)
			if (spotvis[x][y])
				xform (((long)x << TILESHIFT) + 0x8000 - viewx, ((long)y << TILESHIFT) + 0x8000 - viewy,
					   (x + y) & 1 ? ACTORSIZE : 0x2000);
	statics ((uint16_t)(drnd () % (MAXSTATS + 1)), view & 1);
	nears ();
	tviews += tm_ms () - t;
}

/* The next of pathnames's names, from *p, printed if show */
static void pathname (const char **p, boolean show)
{
	static char	name[12];
	const char	*q = *p;
	uint16_t	n = 0;

	for (; *q && *q != ' '; q++)
		if (n < sizeof name - 1)
			name[n++] = *q;
	name[n] = 0;
	if (show)
		printf ("%s", name);
	*p = *q ? q + 1 : q;
}

/* 0 if the assembly gave the C's results and took each of its paths */
int OO2_DrawTestCheck (void)
{
	boolean		ok = true;
	uint16_t	k;

	const char	*p = pathnames;

	for (k = 0; k < NPATHS; k++)
		if (!oo2_dpaths[k])
		{
			printf ("wolf: casttest: draw path %u ", k);
			pathname (&p, true);
			printf (": never taken\n");
			ok = false;
		}
		else
			pathname (&p, false);
	if (!compared || oo2_dpaths[1] == oo2_dpaths[0] || !xedge[0] || !xedge[1] || !xedge[2] || !vxvary || !vhvary || !nearvary
			|| !statvary || !farvary || differ)
	{
		printf ("wolf: casttest: draw: %lu compared, %lu differ; mindist's edge %lu %lu %lu; vary %d%d%d%d%d\n", compared,
				differ, xedge[0], xedge[1], xedge[2], vxvary, vhvary, nearvary, statvary, farvary);
		ok = false;
	}
	return !ok;
}

/* The record: each path's count */
void OO2_DrawTestReport (void)
{
	uint16_t	k;
	const char	*p = pathnames;

	printf ("wolf: casttest draw:");
	for (k = 0; k < NPATHS; k++)
	{
		printf (" ");
		pathname (&p, true);
		printf (" %lu", oo2_dpaths[k]);
	}
	printf ("; %lu compared; %lu ms before the views, %lu in them\n", compared, tarith,
			tviews);
}
