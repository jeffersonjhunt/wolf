/*
 * id_vl.c: id's ID_VL.C, ID_VL_A.ASM and ID_VH_A.ASM, replaced, on both builds (W5, #14; the owner's decision 4 on
 * its plan, 2026-12-25). ID_VL.H's interface is kept, so id's callers don't change; ID_VH.C is id's own, compiled
 * with its inline assembly turned into C.
 *
 * The screen is linear (the owner's decision 2): id's three pages and its latches are four surfaces of the
 * platform's (oo2port.h, "The screen"), each a byte a pixel in rows of OO2_PITCH. id addresses a page by a planar
 * offset in the VGA's 64 KB: bufferofs, displayofs, screenloc[], PAGE1START to PAGE3START, each SCREENSIZE (80 bytes
 * by 208 lines) apart, a byte four pixels, one in each plane, at linewidth 80 a line. Offset ofs of page p
 * (p = ofs / SCREENSIZE, below FREESTART) is pixel 4 * (ofs - p * SCREENSIZE) of surface p, so id's
 * bufferofs + ylookup[y] + (x >> 2), plane x & 3, is pixel y * 320 + x: id's x and y are kept, and the offset is
 * turned into a page and a pixel once. The latches (VL_MemToLatch, from FREESTART up) are rectangles of the
 * latches' surface, packed in rows as LoadLatchMem asks for them; each is found again by its offset.
 *
 * Pictures are in rows already (tools/mkvgaexp.py on the card, OO2_DeplaneChunk on the host), so VL_MungePic (id's,
 * in ID_VH.C) does nothing and VL_MemToScreen is one upload.
 *
 * The palette: id's 6-bit VGA palette is kept as id set it (VL_GetPalette's), and each set is rounded to the card's
 * 12 bits by one table, (v * 15 + 31) / 63, nearest (the owner's decision 7); id's own palette and its 6 red and 3
 * white shifts are rounded once, at InitRedShifts' end (OO2_KeepPalettes: W6, #15, the owner's decision 7 on its
 * plan), and a set of one of them sends the words kept. In a golden demo each set has its line (paletteline). The fades are the platform's step
 * (OOGS's gsd_fade on the card: the owner's decision 6) at id's step counts, each after id's VL_WaitVBL (1), and end
 * on id's own last palette.
 *
 * The screens (the owner's decision 9): a screen is shown when VL_FadeIn ends, as every 2D screen comes up, so id's
 * code needs no hook. With -ooscreens N each of the first N prints
 *
 *     wolf: screen I CHUNK PAGE PALETTE
 *
 * I from 0 (0 the sign-on, below), CHUNK the last picture chunk VL_MemToScreen drew before it (TITLEPIC is 87:
 * GFXV_WL6.H), PAGE a CRC-32 of the page shown (its 200 rows, 64,000 palette indexes) and PALETTE one of the
 * palette as set (768 bytes), and the program ends after screen N. The sign-on, which is never faded in, is
 * screen 0, label 0, shown at FinishSignon's wait for a key (OO2_SignonShown), with its bar and "Press a key", so
 * peekb's colour is in it. With -ooshot I... (0 to 32) the platform keeps screen I too (OO2_Shot): the host as
 * SHOTi.BIN in its folder, the card on its screen for oo2-test to capture. With -ookey I K, scan code K is pressed
 * once screen I is shown (src/port/input.c: the next IN_CheckAck finds it), as id's own way into the menu is a key
 * at the title; with -oohelp the program shows id's help screens after its start-up, in place of the attract loop,
 * and their first page is screen 1 (the owner's decision 10). The card also prints how long each screen took to
 * draw and to fade in, a record never compared:
 *
 *     wolf: screen I time: drawn D ms, faded F ms         D from the last fade-out's end to the fade-in's start
 *
 * reference/oo2ref_shots.c keeps the same screens from id's own VGA code (make refshots), and make hosttest holds
 * the host's to them (tools/screencheck.py ref).
 */
#ifndef OO2_HOST
#include <os.h>			/* tm_ms: the machine's clock, for the records */
#endif
#include "WL_DEF.H"

/* ID_VL.C's */
uint16_t	bufferofs, displayofs, pelpan, screenseg = SCREENSEG, linewidth, ylookup[MAXSCANLINES], bordercolor;
boolean		screenfaded;

/* The screens' options (both builds' main), and what the screens count */
int			oo2_screens;			/* -ooscreens N, or 0 */
static uint32_t	shots;				/* -ooshot I...: bit I - 1, I 1 to 32 (0, below) */
static int		shotsignon;			/* -ooshot 0: the sign-on */
static unsigned	screen, label;		/* the screens shown so far, the last picture chunk drawn */
static unsigned	shown, shownrow;	/* the page shown and its first row */
int			oo2_help;				/* -oohelp */
static unsigned	keyscreen, keycode;	/* -ookey I K (I 1 to 32: never the sign-on, screen 0), or 0: no key */
static int		readmap;			/* the plane peekb reads (VL_VGAReadMap), 0 as the BIOS's mode 13h leaves it */
static byte		*signonblock;		/* SIGNON.BIN, until MML_UseSpace */

/* The palette as id set it, 6 bits a channel, and the card's 12-bit words for a set and a fade's ends: on the
   heap, off the data bank */
static byte		*palette;
static uint16_t	*from12, *to12;
static byte		to4[64];			/* (v * 15 + 31) / 63 */

#ifndef OO2_HOST
static unsigned long	fadedout, fadein, fadedin;
#endif

/* The latches: each rectangle LoadLatchMem asked for, by its offset, in the order asked */
#define MAXLATCHES	(NUMTILE8 + LATCHPICS_LUMP_END - LATCHPICS_LUMP_START + 1)
struct latch
{
	uint16_t	ofs, x, y, w, h;
};
static struct latch	*latches;
static unsigned		nlatches, latchx, latchy, latchrow;

/* id's offset ofs as a page and its first pixel there */
static unsigned page (uint16_t ofs, uint32_t *pixel)
{
	unsigned	p = ofs / SCREENSIZE;
	uint16_t	in;				/* the offset within the page */

	if (p > 2)
		Quit ("id_vl: an offset past id's three pages");
	in = (uint16_t)(ofs - p * SCREENSIZE);
	*pixel = 4ul * in;
	return p;
}

/* The CPU's pointer to pixel (x, y) from offset ofs, valid until the next platform call but OO2_Pixels (ID_VH.C's
   text and fizzle draw through it too) */
byte *OO2_ScreenPixel (uint16_t ofs, uint16_t x, uint16_t y)
{
	uint32_t	pixel;
	unsigned	p = page (ofs, &pixel);

	pixel += (uint32_t)y * OO2_PITCH + x;
	if (pixel > 0xffffu)	/* past the card's bank, row 204 and 256 pixels of it, where it would wrap (review V4) */
		OO2_Stop ("id_vl: a pixel past the CPU's bank");
	return OO2_Pixels (p) + (uint16_t)pixel;
}

unsigned OO2_ScreenPlace (uint16_t ofs, unsigned *x, unsigned *y)
{
	uint32_t	pixel;
	unsigned	p = page (ofs, &pixel);

	*x = (unsigned)(pixel % OO2_PITCH);
	*y = (unsigned)(pixel / OO2_PITCH);
	return p;
}

/* The same as a surface's x and y */
static unsigned place (uint16_t ofs, unsigned x, unsigned y, unsigned *sx, unsigned *sy)
{
	uint32_t	pixel;
	unsigned	p = page (ofs, &pixel);

	*sx = (unsigned)(pixel % OO2_PITCH) + x;
	*sy = (unsigned)(pixel / OO2_PITCH) + y;
	return p;
}

/*
=============================================================================

							THE MODE

=============================================================================
*/

void VL_Startup (void) {}
void VL_Shutdown (void) {}
void VL_TestPaletteSet (void) {}
void VL_VGAWriteMode (int16_t x) { (void)x; }
void VL_VGAMapMask (int16_t x) { (void)x; }
void VL_VGAReadMap (int16_t x) { readmap = x & 3; }

/* Mode 13h unchained, at linewidth 80 (VL_SetLineWidth (40)): the platform's four surfaces, cleared, page 0 shown */
void VL_SetVGAPlaneMode (void)
{
	unsigned	i;

	if (!palette)
	{
		palette = malloc (768);
		from12 = malloc (256 * sizeof *from12);
		to12 = malloc (256 * sizeof *to12);
		latches = malloc (MAXLATCHES * sizeof *latches);
		if (!palette || !from12 || !to12 || !latches)
			Quit ("VL_SetVGAPlaneMode: no memory for the palettes");
		for (i = 0; i < 64; i++)
			to4[i] = (byte)((i * 15 + 31) / 63);
	}
	memset (palette, 0, 768);
	linewidth = 80;
	for (i = 0; i < MAXSCANLINES; i++)
		ylookup[i] = i * linewidth;
	OO2_ScreenStart ();
	shown = shownrow = 0;
}

/* SIGNON.OBJ's picture, which id linked into its program (introscn): 64,000 bytes in rows, too many for the card's
   data bank, so a file of the bundle, SIGNON.BIN (tools/omfdata.py), read into a block for SignonScreen to draw
   (W5, #14: the owner's decision 11). MML_UseSpace lets it go, where id gave the picture's memory back. */
byte *OO2_Signon (void)
{
	int		file = open ("SIGNON.BIN", O_RDONLY | O_BINARY);

	if (file == -1 || filelength (file) != 64000l)
		OO2_Stop ("SignonScreen: SIGNON.BIN is missing or isn't 64,000 bytes");
	signonblock = malloc (64000u);
	if (!signonblock || OO2_FileRead (file, signonblock, 64000u) != 64000l)
		OO2_Stop ("SignonScreen: SIGNON.BIN can't be read");
	close (file);
	return signonblock;
}

void OO2_SignonFree (void)
{
	free (signonblock);
	signonblock = NULL;
}

/* peekb (0xa000, ofs): the byte the VGA would give at id's offset ofs, the pixel of the plane VL_VGAReadMap chose
   (FinishSignon's bar takes its colour so, from the sign-on's top left) */
byte OO2_VGAPeek (uint16_t ofs)
{
	return *OO2_ScreenPixel (ofs, (uint16_t)readmap, 0);
}

/*
=============================================================================

						THE PALETTE AND FADES

=============================================================================
*/

/* id's 6-bit palette as the card's 12-bit words */
static void round12 (const byte *p, uint16_t *rgb)
{
	unsigned	i;

	for (i = 0; i < 256; i++, p += 3)
		rgb[i] = (uint16_t)to4[p[0] & 63] << 8 | (uint16_t)to4[p[1] & 63] << 4 | to4[p[2] & 63];
}

/* The palettes InitRedShifts gives (OO2_KeepPalettes, oo2port.h): id's own and its shifts, each with its 12-bit
   words, found again by the address id sets it from. That is sound because the port's memory manager never moves
   or purges a block (src/port/id_mm.c), and id never frees these or writes them again. */
#define KEPT	10
static byte		*keptpal[KEPT];
static uint16_t	*kept12;
static unsigned	nkept;
#ifdef __OOCC__
static unsigned long	palsets, palms, pallinems;

void OO2_PaletteTimes (unsigned long *sets, unsigned long *ms, unsigned long *linems)
{
	*sets = palsets, *ms = palms, *linems = pallinems;
}

void OO2_PaletteClear (void)
{
	palsets = palms = pallinems = 0;
}
#endif

static void keep (byte *pal)
{
	if (nkept < KEPT)
	{
		keptpal[nkept] = pal;
		round12 (pal, kept12 + nkept++ * 256);
	}
}

void OO2_KeepPalettes (uint8_t *red, int reds, uint8_t *white, int whites, uint8_t *normal)
{
	int		i;

	if (!kept12 && (kept12 = malloc (KEPT * 256 * sizeof *kept12)) == NULL)
		Quit ("OO2_KeepPalettes: no memory for the palettes");
	nkept = 0;
	keep (normal);
	for (i = 0; i < reds; i++)
		keep (red + i * 768);
	for (i = 0; i < whites; i++)
		keep (white + i * 768);
#ifdef __OOCC__
	if (oo2_demos)	/* a record for the speed report, never compared: each part of a set, 64 times */
	{
		unsigned long	t0, t1, t2, t3;
		byte			*copy = malloc (768);

		if (!copy)
			Quit ("OO2_KeepPalettes: no memory");
		t0 = tm_ms ();
		for (i = 0; i < 64; i++)
			memcpy (copy, palette, 768);
		t1 = tm_ms ();
		free (copy);
		for (i = 0; i < 64; i++)
			round12 (palette, from12);
		t2 = tm_ms ();
		for (i = 0; i < 64; i++)
			OO2_Palette (from12);		/* the palette as it is: nothing on the screen changes */
		t3 = tm_ms ();
		printf ("wolf: palettes kept %u; a set's parts, 64 of each: copy %lu ms, rounding %lu ms, to the card %lu ms\n",
				nkept, t1 - t0, t2 - t1, t3 - t2);
	}
#endif
}

static const uint16_t *kept (const byte *pal)
{
	unsigned	i;

	for (i = 0; i < nkept; i++)
		if (keptpal[i] == pal)
			return kept12 + i * 256;
	return NULL;
}

/* In a golden demo, each set's line (W6's fourth pull request): the demo, the step its next golden line will have,
   and a CRC-32 of the 256 words: on the card those it sent, on the host VL_SetPalette's rounding of the palette,
   made again here, so tools/democheck.py holds the card's kept words to the rounding. The host writes PALETTE.TXT,
   the card "wolf: palette D S CRC". */
static void paletteline (const uint16_t *rgb)
{
	int			demo;
	unsigned	step;
#ifdef OO2_HOST
	static FILE	*f;
	static uint16_t	words[256];

	(void)rgb;
	if (!OO2_DemoFrame (&demo, &step))
		return;
	if (!f && (f = fopen ("PALETTE.TXT", "w")) == NULL)
		Quit ("VL_SetPalette: can't write PALETTE.TXT");
	round12 (palette, words);
	fprintf (f, "%d %u %08lx\n", demo, step, (unsigned long)OO2_CrcOf (words, sizeof words));
	fflush (f);
#else
	unsigned long	t;

	if (!OO2_DemoFrame (&demo, &step))
		return;
	t = tm_ms ();
	printf ("wolf: palette %d %u %08lx\n", demo, step, (unsigned long)OO2_CrcOf (rgb, 256 * sizeof *rgb));
	pallinems += tm_ms () - t;
#endif
}

void VL_SetPalette (byte far *pal)
{
	const uint16_t	*rgb = kept (pal);
#ifdef __OOCC__
	unsigned long	t = tm_ms ();
#endif

	if (pal != palette)
		memcpy (palette, pal, 768);
	if (!rgb)
	{
		round12 (palette, from12);
		rgb = from12;
	}
	OO2_Palette (rgb);
#ifdef __OOCC__
	if (OO2_DemoFrame (NULL, NULL))
		palsets++, palms += tm_ms () - t;
#endif
	paletteline (rgb);
}

void VL_GetPalette (byte far *pal)
{
	memcpy (pal, palette, 768);
}

void VL_FillPalette (int16_t red, int16_t green, int16_t blue)
{
	unsigned	i;

	for (i = 0; i < 768; i += 3)
	{
		palette[i] = (byte)red;
		palette[i + 1] = (byte)green;
		palette[i + 2] = (byte)blue;
	}
	VL_SetPalette (palette);
}

void VL_SetColor (int16_t color, int16_t red, int16_t green, int16_t blue)
{
	palette[color * 3] = (byte)red;
	palette[color * 3 + 1] = (byte)green;
	palette[color * 3 + 2] = (byte)blue;
	VL_SetPalette (palette);
}

void VL_GetColor (int16_t color, int16_t *red, int16_t *green, int16_t *blue)
{
	*red = palette[color * 3];
	*green = palette[color * 3 + 1];
	*blue = palette[color * 3 + 2];
}

/* id's fade to a colour: entries start to end, in steps, each after a vertical blank; then every entry that colour,
   as id's VL_FillPalette leaves it */
void VL_FadeOut (int16_t start, int16_t end, int16_t red, int16_t green, int16_t blue, int16_t steps)
{
	int16_t		i, j;
	uint16_t	c;

	VL_WaitVBL (1);
	round12 (palette, from12);
	memcpy (to12, from12, 256 * sizeof *to12);
	c = (uint16_t)to4[red & 63] << 8 | (uint16_t)to4[green & 63] << 4 | to4[blue & 63];
	for (j = start; j <= end; j++)
		to12[j] = c;
	for (i = 0; i < steps; i++)
	{
		VL_WaitVBL (1);
		OO2_Fade (from12, to12, (unsigned)((long)i * 256 / steps));
	}
	VL_FillPalette (red, green, blue);
	screenfaded = true;
#ifndef OO2_HOST
	fadedout = tm_ms ();
#endif
}

/* id's fade in to pal: the same, ending on pal; and a screen is shown */
void VL_FadeIn (int16_t start, int16_t end, byte far *pal, int16_t steps)
{
	int16_t		i;

	VL_WaitVBL (1);
#ifndef OO2_HOST
	fadein = tm_ms ();
#endif
	round12 (palette, from12);
	round12 (pal, to12);	/* the entries asked for from pal, the rest as they are */
	for (i = 0; i < start; i++)
		to12[i] = from12[i];
	for (i = end + 1; i < 256; i++)
		to12[i] = from12[i];
	for (i = 0; i < steps; i++)
	{
		VL_WaitVBL (1);
		OO2_Fade (from12, to12, (unsigned)((long)i * 256 / steps));
	}
	VL_SetPalette (pal);
	screenfaded = false;
#ifndef OO2_HOST
	fadedin = tm_ms ();
#endif
	OO2_ScreenShown ();
}

void VL_ColorBorder (int16_t color)
{
	OO2_Border ((unsigned)color);
	bordercolor = color;
}

/*
=============================================================================

						THE CLOCK AND THE PAGE SHOWN

=============================================================================
*/

/* The vertical blank, 70 a second as the reference's VGA: a tic of the virtual clock for each, on both builds
   (real-time pacing is W7's) */
void VL_WaitVBL (int16_t vbls)
{
	int16_t i;

	for (i = 0; i < vbls * 10; i++)
		pl_idle ();
}

/* The CRTC's start: the page shown from the next blank, waited for (id's VL_SetScreen waits for the retrace).
   pelpan isn't used by id's Wolfenstein. */
void VL_SetScreen (int16_t crtc, int16_t pel)
{
	uint32_t	pixel;

	(void)pel;
	shown = page ((uint16_t)crtc, &pixel);
	shownrow = (unsigned)(pixel / OO2_PITCH);
	OO2_Show (shown, shownrow);
}

/* ThreeDRefresh's flip (WL_DRAW.C) */
void OO2_ShowPage (unsigned ofs)
{
	VL_SetScreen ((int16_t)ofs, 0);
}

int oo2_frameshot;

/* ThreeDRefresh's first frame of a golden demo, its view drawn (oo2port.h): its page shown, as the flip after the
   fizzle will show it, and kept as shot 0 (W6, #15). The fizzle after it draws the same page's pixels onto the page
   shown before, and the flip shows this one again, so nothing of the game's changes. */
void OO2_FrameShot (void)
{
	unsigned	ofs = bufferofs - screenofs;

	if (!oo2_frameshot || !oo2_demos || !demoplayback)
		return;
	oo2_frameshot = 0;
	OO2_ShowPage (ofs);
	OO2_Shot (0, OO2_ScreenPixel ((uint16_t)ofs, 0, 0), palette);
}

/*
=============================================================================

							PIXEL OPS

=============================================================================
*/

void VL_Plot (int16_t x, int16_t y, int16_t color)
{
	*OO2_ScreenPixel (bufferofs, x, y) = (byte)color;
}

void VL_Hlin (uint16_t x, uint16_t y, uint16_t width, uint16_t color)
{
	memset (OO2_ScreenPixel (bufferofs, x, y), color, width);
}

void VL_Vlin (int16_t x, int16_t y, int16_t height, int16_t color)
{
	byte	*dest = OO2_ScreenPixel (bufferofs, x, y);

	while (height-- > 0)
	{
		*dest = (byte)color;
		dest += OO2_PITCH;
	}
}

/* A bar: the platform's fill (the card's FILL for a large one, the CPU for a small one) */
void VL_Bar (int16_t x, int16_t y, int16_t width, int16_t height, int16_t color)
{
	unsigned	sx, sy, p;

	if (width <= 0 || height <= 0)
		return;
	p = place (bufferofs, x, y, &sx, &sy);
	OO2_Fill (p, sx, sy, width, height, (unsigned)color & 0xff);
}

/*
=============================================================================

							MEMORY OPS

=============================================================================
*/

/* A picture in rows, width x height, to (x, y) of the page bufferofs names. Its chunk, if it is one, is the next
   screen's label. */
void VL_MemToScreen (byte far *source, int16_t width, int16_t height, int16_t x, int16_t y)
{
	unsigned	sx, sy, p, c;

	for (c = STARTPICS; c < STARTPICM; c++)
		if (grsegs[c] == source)
		{
			label = c;
			break;
		}
	p = place (bufferofs, x, y, &sx, &sy);
	OO2_Upload (p, sx, sy, width, height, source);
}

/* A picture into the latches, at id's offset dest: the next place in the latches' surface, in rows from its top
   left, a row as tall as its tallest */
void VL_MemToLatch (byte far *source, int16_t width, int16_t height, uint16_t dest)
{
	struct latch	*l;

	if (nlatches && dest <= latches[nlatches - 1].ofs)
	{
		nlatches = 0;		/* LoadLatchMem again: the latches from the start */
		latchx = latchy = latchrow = 0;
	}
	if (latchx + width > OO2_PITCH)
	{
		latchx = 0;
		latchy += latchrow;
		latchrow = 0;
	}
	if (nlatches == MAXLATCHES || latchy + height > OO2_LATCHROWS)
		Quit ("VL_MemToLatch: the latches are full");
	l = &latches[nlatches++];
	l->ofs = dest;
	l->x = latchx;
	l->y = latchy;
	l->w = width;
	l->h = height;
	OO2_Upload (OO2_LATCH, latchx, latchy, width, height, source);
	latchx += width;
	if (height > latchrow)
		latchrow = height;
}

/* A latch to (x, y) of the page bufferofs names, width bytes (4 pixels each) by height, as id's did: x to its
   byte, x & ~3. A card copy, as id's latches were the VGA's own memory. */
void VL_LatchToScreen (uint16_t source, int16_t width, int16_t height, int16_t x, int16_t y)
{
	unsigned		lo = 0, hi = nlatches, mid, sx, sy, p;

	while (lo < hi)			/* the latches in the order asked, by offset */
	{
		mid = (lo + hi) / 2;
		if (latches[mid].ofs < source)
			lo = mid + 1;
		else
			hi = mid;
	}
	if (lo == nlatches || latches[lo].ofs != source || width * 4 > latches[lo].w || height > latches[lo].h)
		Quit ("VL_LatchToScreen: no latch there");
	p = place (bufferofs, x & ~3, y, &sx, &sy);
	OO2_Copy (OO2_LATCH, latches[lo].x, latches[lo].y, p, sx, sy, width * 4, height);
}

/* A block of one page to another (or the same), by offsets, wide bytes (4 pixels each) by height lines: a card copy */
void VL_ScreenToScreen (uint16_t source, uint16_t dest, int16_t wide, int16_t height)
{
	unsigned	sx, sy, dx, dy, s, d;

	s = place (source, 0, 0, &sx, &sy);
	d = place (dest, 0, 0, &dx, &dy);
	if (wide <= 0 || height <= 0 || (s == d && sx == dx && sy == dy))
		return;
	OO2_Copy (s, sx, sy, d, dx, dy, wide * 4, height);
}

/* ID_VH_A.ASM's: each update block marked (bit 0) copied from bufferofs's page to displayofs's, and unmarked. The
   blocks are 16 x 16; the marked ones along each block row are copied as runs, a card copy a run. */
void VH_UpdateScreen (void)
{
	unsigned	bx, by, x, n, s, d, sx, sy, dx, dy;
	byte		*mark;

	s = place (bufferofs, 0, 0, &sx, &sy);
	d = place (displayofs, 0, 0, &dx, &dy);
	for (by = 0; by < UPDATEHIGH; by++)
	{
		mark = &update[by * UPDATEWIDE];
		for (bx = 0; bx < UPDATEWIDE; )
		{
			if (!(mark[bx] & 1))
			{
				bx++;
				continue;
			}
			for (x = bx; x < UPDATEWIDE && (mark[x] & 1); x++)
				mark[x] = 0;
			n = x - bx;
			if (s != d || sx != dx || sy != dy)
				OO2_Copy (s, sx + bx * 16, sy + by * 16, d, dx + bx * 16, dy + by * 16, n * 16, 16);
			bx = x;
		}
	}
}

/*
=============================================================================

							THE SCREENS

=============================================================================
*/

/* -ooscreens N and -ooshot I...: argv[0] the option. The arguments taken, or 0 if neither (or not well formed). */
int OO2_ScreenOption (int argc, char **argv)
{
	int		i, n;

	if (argc >= 2 && !strcmp (argv[0], "-ooscreens"))
	{
		n = atoi (argv[1]);
		if (n < 1 || n > 32)
			return 0;
		oo2_screens = n;
		return 2;
	}
	if (argc >= 3 && !strcmp (argv[0], "-ookey"))
	{
		i = atoi (argv[1]);
		n = atoi (argv[2]);
		if (i < 1 || i > 32 || n < 1 || n > 127)
			return 0;
		keyscreen = (unsigned)i;
		keycode = (unsigned)n;
		return 3;
	}
	if (!strcmp (argv[0], "-oohelp"))
	{
		oo2_help = 1;
		return 1;
	}
	if (argc >= 2 && !strcmp (argv[0], "-ooshot"))
	{
		for (i = 1; i < argc && isdigit ((unsigned char)argv[i][0]); i++)
		{
			n = atoi (argv[i]);
			if (n < 0 || n > 32)
				return 0;
			if (n)
				shots |= 1ul << (n - 1);
			else
				shotsignon = 1;
		}
		return i > 1 ? i : 0;
	}
	return 0;
}

/* A shot or a key asked for past the screens counted would never come, and the help's first page is its only
   screen: id's ShowArticle then waits on LastScan itself */
int OO2_ScreenOptionsBad (void)
{
	return ((shots || shotsignon) && !oo2_screens) || (oo2_screens < 32 && (shots >> oo2_screens))
		|| (keyscreen && keyscreen >= (unsigned)oo2_screens) || (oo2_help && oo2_screens != 1);
}

/* The card's record of a screen's draw starts here when no fade-out comes before it (-oohelp) */
void OO2_ScreenTimeFrom (void)
{
#ifndef OO2_HOST
	fadedout = tm_ms ();
#endif
}

/* A screen's line: its page's and palette's CRCs */
static const byte *ScreenLine (unsigned i, unsigned chunk)
{
	const byte	*p;

	if (shownrow)	/* a page shown from a later row would reach past the card's bank (review V4) */
		OO2_Stop ("id_vl: a screen shown from a row other than its page's first");
	p = OO2_Pixels (shown);
	printf ("wolf: screen %u %u %08lx %08lx\n", i, chunk, (unsigned long)OO2_CrcOf (p, 64000u),
			(unsigned long)OO2_CrcOf (palette, 768));
	return p;
}

/* FinishSignon's wait for a key (WL_MAIN.C): the sign-on, its bar and "Press a key" drawn, is screen 0, label 0
   (screencheck's SIGNON): it is never faded in, so VL_FadeIn doesn't count it (W5, #14: the owner's decision on
   the sign-on's check) */
void OO2_SignonShown (void)
{
	const byte	*p;

	if (!oo2_screens)
		return;
	p = ScreenLine (0, 0);
	if (shotsignon)
		OO2_Shot (0, p, palette);
}

/* VL_FadeIn's end: a screen is shown */
void OO2_ScreenShown (void)
{
	const byte	*p;

	screen++;
	if (!oo2_screens || screen > (unsigned)oo2_screens)
		return;
	p = ScreenLine (screen, label);
#ifndef OO2_HOST
	printf ("wolf: screen %u time: drawn %lu ms, faded %lu ms\n", screen, fadein - fadedout, fadedin - fadein);
#endif
	if (shots >> (screen - 1) & 1)
		OO2_Shot (screen, p, palette);
	if (screen == keyscreen)
		OO2_PressKey (keycode);
	if (screen == (unsigned)oo2_screens)
		OO2_Finish ();
}
