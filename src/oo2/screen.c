/*
 * screen.c: the card's screen (W5, #14; the owner's decisions 1 to 4 on its plan, 2026-12-25), oo2port.h's four
 * surfaces on OOGS (G1 and G2, and G3's DMA uploads from SDK 0.7.0, #53):
 *
 * - The mode is 640 x 480. id's three pages are surfaces of the program's own, each 320 x 240 I8 at pitch 320 held
 *   at a bank's start (GSS_BANK), so id's 200 rows, the first 64,000 bytes, are in one bank and a C pointer reaches
 *   them all; the latches are a fourth, 320 x 200. No gsd_buffers: gsd_flip's rotation can't name the page id
 *   names. The page shown is layer 0's surface, bitmap 256 WIDE (doubled to 640 across), scrolled down 220 rows so
 *   that id's 200 rows are centred, with 20 of the page's own rows (entry 0) above and below, as DOOM's D5 screen;
 *   gsd_layer takes it at the next vertical blank, and gsd_vsync waits for that, as id's VL_SetScreen waited.
 * - A surface stays locked while the CPU draws into it (a lock and an unlock cost 0.42 ms), and is unlocked only
 *   before a card command, an upload or a show, which want it unlocked.
 * - The card's commands where they measure faster (spec.md, "The screen"): a fill of OO2_FILLMIN pixels or more is
 *   the card's FILL (about 1 ms, whatever its size), a smaller one the CPU's (about 0.8 us a pixel); every copy
 *   (page to page, latch to page) is the card's COPY. An upload is gst_upload under GST_AUTO, by DMA from SDK 0.7.0
 *   (OOGS's G3: VID_WRITE, for a rectangle of GST_DMA_MIN bytes or more; through the aperture on 0.4.0, 95 ms for
 *   320 x 200): the surface is unlocked first and the memory is below the aperture, as G3 wants, so the switch was a
 *   relink (the owner's decision 1; #53). A DMA upload leaves the surface out of the aperture: OO2_Pixels maps it
 *   again.
 * - The palette is gsd_palette, a fade's step gsd_fade (53.6 ms for 256 entries), the border gsd_border.
 * - -ooshot's screen: "wolf: shot I" on COM1, then the screen held for SHOTMS of the machine's time, for oo2-test's
 *   screen step (test/screens.test).
 */
#include <stdio.h>
#include <string.h>
#include <os.h>
#include <gs.h>
#include "WL_DEF.H"

#define OO2_FILLMIN	1200		/* pixels: the CPU below, the card's FILL from here (the plan's measurements) */
#define SHOTMS		2000

static gss_surface	*surface[4];
static boolean		locked[4], started;
static struct gsd_layer	layer;

static void die (const char *what, unsigned e)
{
	static char	why[80];

	sprintf (why, "the screen: %s: OOGS error %u", what, e);
	OO2_Stop (why);
}

/* Starts a list of card commands on surface s (gsl_begin) */
static void begin (unsigned s)
{
	unsigned	e;

	if ((e = gsl_begin (surface[s])) != 0)
		die ("gsl_begin", e);
}

static void unlock (unsigned s)
{
	if (locked[s])
	{
		gss_unlock (surface[s]);
		locked[s] = false;
	}
}

void OO2_ScreenStart (void)
{
	unsigned	e, s;

	if (started)
	{
		for (s = 0; s < 4; s++)
			OO2_Fill (s, 0, 0, OO2_PITCH, s == OO2_LATCH ? OO2_LATCHROWS : OO2_PAGEROWS, 0);
		OO2_Show (0, 0);
		return;
	}
	if (!(gs_caps ()->flags & GSC_WIDE256))
		OO2_Stop ("the screen: the video card has no 320-wide bitmap layer (GSC_WIDE256)");
	if ((e = gsd_mode (640, 480)) != 0)
		die ("gsd_mode 640 x 480", e);
	for (s = 0; s < 4; s++)
		if ((e = gss_alloc (OO2_PITCH, s == OO2_LATCH ? OO2_LATCHROWS : OO2_PAGEROWS, GS_I8, GSS_CLEAR | GSS_BANK,
				&surface[s])) != 0)
			die ("gss_alloc", e);
	memset (&layer, 0, sizeof layer);
	layer.len = sizeof layer;
	layer.which = GSD_W_ON | GSD_W_CONFIG | GSD_W_MAP | GSD_W_SCROLL;
	layer.on = 1;
	layer.config = GSD_BITMAP256 | GSD_CF_WIDE;
	layer.map = surface[0]->handle;
	layer.vscroll = OO2_PAGEROWS - (OO2_PAGEROWS - 200) / 2;
	if ((e = gsd_layer (0, &layer)) != 0)
		die ("gsd_layer 0", e);
	gsd_show (1, 0);
	started = true;
}

uint8_t *OO2_Pixels (unsigned s)
{
	unsigned	e;
	void		*a;

	if (!locked[s])
	{
		if ((e = gss_lock (surface[s], &a)) != 0)
			die ("gss_lock", e);
		locked[s] = true;
	}
	return surface[s]->addr;
}

/* Surface s, for the 3D view's G5 sets (src/oo2/view.c) */
gss_surface *OO2_Surface (unsigned s)
{
	return surface[s];
}

void OO2_Upload (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *src)
{
	struct gs_rect	r;
	unsigned		e;

	r.x = x, r.y = y, r.w = w, r.h = h;
	unlock (s);
	if ((e = gst_upload (surface[s], &r, src, 0)) != 0)
		die ("gst_upload", e);
}

void OO2_Fill (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, unsigned colour)
{
	unsigned	e;
	uint8_t		*p;

	if ((unsigned long)w * h < OO2_FILLMIN)
	{
		/* the CPU's pointer reaches one bank, row 204 and 256 pixels of it (review V4) */
		if (h && (unsigned long)(y + h - 1) * OO2_PITCH + x + w > 0x10000ul)
			OO2_Stop ("the screen: a fill past the CPU's bank");
		for (p = OO2_Pixels (s) + y * OO2_PITCH + x; h; h--, p += OO2_PITCH)
			memset (p, colour, w);
		return;
	}
	unlock (s);
	begin (s);
	gsl_fill (x, y, w, h, colour);
	if ((e = gsl_submit (GSL_WAIT)) != 0)
		die ("gsl_fill", e);
}

void OO2_Copy (unsigned from, unsigned sx, unsigned sy, unsigned to, unsigned dx, unsigned dy, unsigned w, unsigned h)
{
	struct gs_rect	r;
	unsigned		e;

	r.x = sx, r.y = sy, r.w = w, r.h = h;
	unlock (from);
	unlock (to);
	begin (to);
	gsl_copy (surface[from], &r, dx, dy);
	if ((e = gsl_submit (GSL_WAIT)) != 0)
		die ("gsl_copy", e);
}

void OO2_Show (unsigned s, unsigned row)
{
	unsigned		e;
	unsigned long	t0 = tm_ms (), t1;

	unlock (s);
	layer.which = GSD_W_MAP | GSD_W_SCROLL;
	layer.map = surface[s]->handle;
	layer.vscroll = (OO2_PAGEROWS - (OO2_PAGEROWS - 200) / 2 + row) % OO2_PAGEROWS;
	if ((e = gsd_layer (0, &layer)) != 0)
		die ("gsd_layer", e);
	t1 = tm_ms ();
	gsd_vsync ();
	OO2_ViewShown (t0, t1, tm_ms ());	/* the flip's times, for the demo's speed line (src/oo2/view.c) */
}

void OO2_Palette (const uint16_t *rgb)
{
	unsigned	e;

	if ((e = gsd_palette (0, 256, rgb)) != 0)
		die ("gsd_palette", e);
}

void OO2_Fade (const uint16_t *from, const uint16_t *to, unsigned level)
{
	unsigned	e;

	if ((e = gsd_fade (0, 256, from, to, level)) != 0)
		die ("gsd_fade", e);
}

void OO2_Border (unsigned entry)
{
	gsd_border (entry);
}

void OO2_Shot (unsigned i, const uint8_t *page, const uint8_t *palette)
{
	(void)page, (void)palette;
	printf ("wolf: shot %u\n", i);
	gsi_sleep (SHOTMS);
}
