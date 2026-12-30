/*
 * view.c: the host's 3D view (W6, #15), drawn in C by id's compiled scalers' rule (oo2port.h, "The 3D view"),
 * into the page bufferofs names, where the card's is drawn by OOGS's G5. id's BuildCompScale wrote, for a height h,
 * one store a row of the view each texel fills, texel s filling rows (s * h) >> 6 to ((s + 1) * h >> 6) - 1 below
 * the top row (viewheight - h) / 2, the rows outside the view left out; this is that loop, storing as it goes.
 * make hosttest holds the host's frames to id's own (make refframes, reference/oo2ref_frames.c).
 */
#include "WL_DEF.H"

void oo2ref_frames_frame (void);

/* Texels t0 to t1 - 1 of the column whose texel 0 is tex, scaled to h, into view column x, as G5 takes h: odd as
   the even below, 0 as 2 */
static void drawcolumn (int x, const uint8_t *tex, unsigned h, unsigned t0, unsigned t1)
{
	uint8_t		*dest;
	int32_t		fix = 0, step;
	int			toppix, startpix, endpix;
	unsigned	src;

	if (x < 0 || x >= viewwidth)
		return;
	h &= ~1u;
	if (!h)
		h = 2;
	step = ((int32_t)h << 16) / 64;
	toppix = (viewheight - (int)h) / 2;
	dest = OO2_ScreenPixel (bufferofs, (uint16_t)x, 0);
	for (src = 0; src < 64; src++)
	{
		startpix = (int)(fix >> 16) + toppix;
		fix += step;
		endpix = (int)(fix >> 16) + toppix;
		if (src < t0 || src >= t1)
			continue;
		for (; startpix < endpix && startpix < viewheight; startpix++)
			if (startpix >= 0)
				dest[startpix * OO2_PITCH] = tex[src];
	}
}

void OO2_DrawPost (int16_t x, uint16_t w, uint16_t h, const uint8_t *column)
{
	for (; w; w--, x++)
		drawcolumn (x, column, h, 0, 64);
}

void OO2_DrawRun (int16_t x, uint16_t w, uint16_t h, const uint8_t *page, int16_t top, uint16_t t0, uint16_t t1)
{
	if (t1 > 64 || t0 > t1)
		OO2_Stop ("ScaleLine: a segment outside its column");
	/* G5's condition on the card (W6, #15: review F1 on its first pull request): a column lies in one bank. There a
	   page is at OO2_PAGEPAD + k * 4 KB in its bank, k 0 to OO2_BANKSLOTS - 1, so the column at page + top does for
	   every k only if top is at least -OO2_PAGEPAD and the column ends by the bank's end from the last slot. */
	if (top < -OO2_PAGEPAD || (long)top + 64 > 0x10000L - OO2_PAGEPAD - (OO2_BANKSLOTS - 1) * 4096L)
		OO2_Stop ("ScaleLine: a run's column would leave its bank on the card");
	for (; w; w--, x++)
		drawcolumn (x, page + top, h, t0, t1);
}

/* id's VGAClearScreen: viewheight / 2 rows of the ceiling's word, then as many of $1919, viewwidth / 8 words a
   row, each byte of a word four pixels across (the planes), the low byte first */
void OO2_ClearView (unsigned ceiling)
{
	unsigned	half = (viewheight & 0xff) >> 1, y, x;
	uint16_t	c;
	uint8_t		*row;

	for (y = 0; y < 2 * half; y++)
	{
		c = y < half ? (uint16_t)ceiling : 0x1919;
		row = OO2_ScreenPixel (bufferofs, 0, (uint16_t)y);
		for (x = 0; x < (unsigned)(viewwidth >> 3) * 8; x++)
			row[x] = (uint8_t)(x & 4 ? c >> 8 : c);
	}
}

void OO2_Walls (void) {}
void OO2_Weapon (void) {}

void OO2_Frame (void)
{
	oo2ref_frames_frame ();
	OO2_FrameShot ();
}
