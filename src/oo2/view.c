/*
 * view.c: the card's 3D view (W6, #15: the owner's decisions on its plan, comments 9432 and 11130), drawn by OOGS's
 * G5 (gs/gsr.h), whose rule is id's compiled scalers' (oo2port.h, "The 3D view"):
 *
 * - The texture is one gsr_tex over the machine's memory from $010000, 16 MB less 64 KB (the owner's decision 1 on
 *   the update, comment 11130): the page manager cuts its pages from banks it is given on demand, in any order, so
 *   a column, a wall's or a sprite's, is named by its address less $010000. No column leaves its bank: a page
 *   starts OO2_PAGEPAD bytes or more into one (src/port/id_pm.c), and a sprite's corrected top is at most 63 bytes
 *   before its page.
 * - A set a page, three at most, each bound to its page's surface (src/oo2/screen.c) and the view's place in it,
 *   size and tallest height. A set is opened the first time its page is drawn with that view (so at NewViewSize's
 *   first frame), and closed and opened again when any of them changes; its scalers are made the first time a
 *   height is drawn (the owner's decision on comment 7213). hmax is the tallest height id's directory gives, the
 *   largest fullscalefarcall up to maxscale (review F4 on the first pull request), so G5 never draws a post shorter
 *   than the host does.
 * - A frame's posts go into a list on the heap, drawn in one gsr_cols before the first run, the weapon or the
 *   frame's end; the runs into a list of NRUNS, drawn in gsr_runs when it is full, before the weapon (the sprites')
 *   and at the frame's end (the weapon's). So everything is drawn in id's order: the walls, then the sprites back
 *   to front, then the weapon over them. The page is locked for the CPU (OO2_Pixels) across G5's calls, which keeps
 *   OODOS's VID_MAP out of each call.
 * - The clear is id's two halves by two fills (OO2_Fill: the card's FILL).
 * - Every gsr_ call's error stops the program (OO2_Stop: "wolf: FAIL"), naming the call and OOGS's code.
 * - -oocasttest (src/oo2/casttest.c) sets oo2_posthook: its posts are given to it, and nothing is drawn.
 *
 * In a golden demo (-oodemos), at each frame's end: "wolf: frame D F S CRC", the fields of the host's FRAMES.TXT
 * (reference/oo2ref_frames.c): the demo, the frame from 0, the step the golden line after it will have, and zlib's
 * CRC-32 of the view's viewwidth x viewheight indexes, row by row (OO2_CrcOf, src/oo2/crc816.s, over a copy of the
 * rows in a block of its own); tools/democheck.py compares them with the host's. Then, at each demo's end, a record
 * never compared (OO2_ViewReport), by the machine's clock (tm_ms), each G5 call timed alone:
 *
 *     wolf: view D frames N: clear C ms, walls W ms (P posts, X columns: Y cycles a column), sprites S ms (R runs:
 *           Z cycles a run), weapon E ms (Q runs: V cycles a frame), crc K ms; T cycles a frame drawn
 *
 * at 10,230 cycles a ms; "drawn" is the clear, the walls, the sprites and the weapon: G5's and the fills' time.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>
#include <gs.h>
#include "WL_DEF.H"

#define TEXRAM		0x010000ul		/* the texture's start: the first bank past bank 0 */
#define TEXBYTES	0xff0000ul		/* to the 24-bit address space's end */
#define NPOSTS		MAXVIEWWIDTH	/* a post is one column or more */
#define NRUNS		256
#define KHZ			10230ul			/* the machine's cycles a millisecond */

gss_surface *OO2_Surface (unsigned s);	/* src/oo2/screen.c */

void (*oo2_posthook) (int16_t x, uint16_t w, uint16_t h, const uint8_t *column);

struct oo2_set
{
	gsr_set		*set;
	unsigned	x0, y0, width, height, hmax;
};

static gsr_tex			*tex;
static struct oo2_set	sets[3];
static struct gsr_col	*posts;
static struct gsr_run	*runs;
static unsigned			nposts, nruns, weapon;
static uint8_t			*crcrows;
static unsigned long	clearms, wallms, spritems, weaponms, crcms, nframes, npostsall, ncolumns, nsprite, nweapon;

static void die (const char *what, unsigned e)
{
	static char	why[80];

	sprintf (why, "the 3D view: %s: OOGS error %u", what, e);
	OO2_Stop (why);
}

/* The tallest height id's directory draws (SetupScaling's fullscalefarcall, to maxscale), as G5 takes it */
static unsigned tallest (void)
{
	unsigned	h = 2, i;

	for (i = 0; i <= (unsigned)maxscale; i++)
		if ((unsigned long)fullscalefarcall[i] > h)
			h = (unsigned)fullscalefarcall[i];
	h &= ~1u;
	return h > 512 ? 512 : h;
}

/* The set for the page bufferofs names, opened (again) for this view if it isn't; its surface locked */
static gsr_set *setnow (void)
{
	struct oo2_set	*s;
	struct gsr_view	v;
	unsigned		x, y, p = OO2_ScreenPlace (bufferofs, &x, &y), h = tallest (), e;

	if (!tex && (e = gsr_tex_open ((const void *)(uintptr_t)TEXRAM, TEXBYTES, &tex)) != 0)
		die ("gsr_tex_open", e);
	s = &sets[p];
	if (s->set && (s->x0 != x || s->y0 != y || s->width != (unsigned)viewwidth || s->height != (unsigned)viewheight
				   || s->hmax != h))
	{
		if ((e = gsr_close (s->set)) != 0)
			die ("gsr_close", e);
		s->set = NULL;
	}
	if (!s->set)
	{
		memset (&v, 0, sizeof v);
		v.len = sizeof v;
		v.surf = OO2_Surface (p);
		v.x0 = x, v.y0 = y;
		v.width = (uint16_t)viewwidth, v.height = (uint16_t)viewheight;
		v.hmax = (uint16_t)h;
		v.texh = 64;
		if ((e = gsr_open (&v, &s->set)) != 0)
			die ("gsr_open", e);
		s->x0 = x, s->y0 = y, s->width = (unsigned)viewwidth, s->height = (unsigned)viewheight, s->hmax = h;
	}
	OO2_Pixels (p);
	return s->set;
}

/* A column's address, page + top, as the texture's offset */
static uint32_t texofs (const uint8_t *page, int16_t top)
{
	return (uint32_t)(uintptr_t)page + (uint32_t)(int32_t)top - TEXRAM;
}

static void *listblock (unsigned long bytes)
{
	void	*p = malloc ((size_t)bytes);

	if (!p)
		OO2_Stop ("the 3D view: no memory for its lists");
	return p;
}

static void drawposts (void)
{
	unsigned long	t;
	unsigned		e, i;
	gsr_set			*s;

	if (!nposts)
		return;
	s = setnow ();
	t = tm_ms ();
	if ((e = gsr_cols (s, tex, posts, nposts)) != 0)
		die ("gsr_cols", e);
	wallms += tm_ms () - t;
	npostsall += nposts;
	for (i = 0; i < nposts; i++)
		ncolumns += posts[i].w;
	nposts = 0;
}

static void drawruns (void)
{
	unsigned long	t;
	unsigned		e;
	gsr_set			*s;

	if (!nruns)
		return;
	s = setnow ();
	t = tm_ms ();
	if ((e = gsr_runs (s, tex, runs, nruns)) != 0)
		die ("gsr_runs", e);
	t = tm_ms () - t;
	if (weapon)
		weaponms += t, nweapon += nruns;
	else
		spritems += t, nsprite += nruns;
	nruns = 0;
}

void OO2_ClearView (unsigned ceiling)
{
	unsigned		x, y, p = OO2_ScreenPlace (bufferofs, &x, &y), half = (viewheight & 0xff) >> 1, r, c;
	unsigned long	t;
	uint8_t			*row;

	drawposts ();
	drawruns ();
	weapon = 0;
	t = tm_ms ();
	if ((ceiling >> 8) == (ceiling & 0xff))
		OO2_Fill (p, x, y, (unsigned)viewwidth, half, ceiling & 0xff);
	else	/* id's two bytes a word, four pixels each (src/host/view.c), by the CPU: no ceiling of id's has them */
		for (r = 0; r < half; r++)
			for (row = OO2_ScreenPixel (bufferofs, 0, (uint16_t)r), c = 0; c < (unsigned)viewwidth; c++)
				row[c] = (uint8_t)(c & 4 ? ceiling >> 8 : ceiling);
	OO2_Fill (p, x, y + half, (unsigned)viewwidth, half, 0x19);
	clearms += tm_ms () - t;
}

void OO2_DrawPost (int16_t x, uint16_t w, uint16_t h, const uint8_t *column)
{
	struct gsr_col	*c;

	if (oo2_posthook)
	{
		oo2_posthook (x, w, h, column);
		return;
	}
	if (!posts)
		posts = listblock ((unsigned long)NPOSTS * sizeof *posts);
	if (nposts == NPOSTS)
		drawposts ();
	c = &posts[nposts++];
	c->x = x, c->w = w, c->h = h;
	c->tex = texofs (column, 0);
}

void OO2_DrawRun (int16_t x, uint16_t w, uint16_t h, const uint8_t *page, int16_t top, uint16_t t0, uint16_t t1)
{
	struct gsr_run	*r;

	drawposts ();
	if (!runs)
		runs = listblock ((unsigned long)NRUNS * sizeof *runs);
	if (nruns == NRUNS)
		drawruns ();
	r = &runs[nruns++];
	r->x = x, r->w = w, r->h = h;
	r->tex = texofs (page, top);
	r->t0 = t0, r->t1 = t1;
	r->top = GSR_TOP_SET;
	r->y0 = 0, r->y1 = (int16_t)viewheight;
}

void OO2_Weapon (void)
{
	drawposts ();
	drawruns ();
	weapon = 1;
}

/* The frame's line, in a golden demo */
static void frameline (void)
{
	static int		lastdemo = -1;
	static unsigned	frame;
	unsigned long	t;
	unsigned		y, n = (unsigned)viewwidth * (unsigned)viewheight, step;
	int				demo;
	uint32_t		crc;

	if (!OO2_DemoFrame (&demo, &step))
		return;
	t = tm_ms ();
	if (demo != lastdemo)
		lastdemo = demo, frame = 0;
	if (!crcrows && mem_alloc (MAXVIEWWIDTH * (MAXVIEWWIDTH / 2u) / 256u, MAF_BANK, 0, (void **)&crcrows))
		OO2_Stop ("the 3D view: no memory for the frame's CRC");	/* the largest view, 320 x 160, in one bank */
	for (y = 0; y < (unsigned)viewheight; y++)
		memcpy (crcrows + y * (unsigned)viewwidth, OO2_ScreenPixel (bufferofs, 0, (uint16_t)y), (unsigned)viewwidth);
	crc = OO2_CrcOf (crcrows, (uint16_t)n);
	printf ("wolf: frame %d %u %u %08lx\n", demo, frame++, step, (unsigned long)crc);
	crcms += tm_ms () - t;
	nframes++;
}

void OO2_Frame (void)
{
	unsigned long	t;

	drawposts ();
	drawruns ();
	weapon = 0;
	frameline ();
	t = tm_ms ();
	OO2_FrameShot ();
	OO2_DemoHeld (tm_ms () - t);
}

/* Tenths of the cycles an item, ms over n */
static void cycles (unsigned long ms, unsigned long n, unsigned long *whole, unsigned long *tenth)
{
	unsigned long	c = ms * KHZ;	/* to 400,000 ms */

	*whole = n ? c / n : 0, *tenth = n ? c % n * 10 / n : 0;
}

void OO2_ViewTimes (void)
{
	clearms = wallms = spritems = weaponms = crcms = nframes = npostsall = ncolumns = nsprite = nweapon = 0;
}

void OO2_ViewReport (int demo)
{
	unsigned long	a, b, c, d, e, f, g, h;

	cycles (wallms, ncolumns, &a, &b);
	cycles (spritems, nsprite, &c, &d);
	cycles (weaponms, nframes, &e, &f);
	cycles (clearms + wallms + spritems + weaponms, nframes, &g, &h);
	printf ("wolf: view %d frames %lu: clear %lu ms, walls %lu ms (%lu posts, %lu columns: %lu.%lu cycles a column), "
			"sprites %lu ms (%lu runs: %lu.%lu cycles a run), weapon %lu ms (%lu runs: %lu.%lu cycles a frame), crc %lu "
			"ms; %lu.%lu cycles a frame drawn\n", demo, nframes, clearms, wallms, npostsall, ncolumns, a, b, spritems,
			nsprite, c, d, weaponms, nweapon, e, f, crcms, g, h);
}
