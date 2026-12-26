/*
 * screen.c: the host's screen (W5, #14): oo2port.h's four surfaces in memory, id's three pages and the latches, which
 * src/port/id_vl.c and ID_VH.C draw into as the card's do, so the host's pictures come from the same C. The palette
 * is id_vl.c's, as id set it. -ooshot writes the page shown and that palette to SHOTi.BIN in the current folder
 * (64,000 indexes, then 768 bytes, 6 bits each), which tools/screencheck.py compares with the card's screen.
 *
 * And the host's deplaning (the owner's decision 5): VGAGRAPH's pictures and tile8s are stored by plane, and the
 * host decodes them with id's Huffman, so after it each is put in rows, as tools/mkvgaexp.py stores them for the
 * card. make test's sums compare the two builds chunk for chunk.
 */
#include "WL_DEF.H"

static uint8_t	surfaces[4][OO2_PITCH * OO2_PAGEROWS];
static const unsigned rows[4] = {OO2_PAGEROWS, OO2_PAGEROWS, OO2_PAGEROWS, OO2_LATCHROWS};

static uint8_t *at (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h)
{
	if (s > 3 || x + w > OO2_PITCH || y + h > rows[s])
	{
		fprintf (stderr, "oo2: a rectangle %ux%u at %u,%u outside surface %u\n", w, h, x, y, s);
		abort ();
	}
	return &surfaces[s][y * OO2_PITCH + x];
}

void OO2_ScreenStart (void)
{
	memset (surfaces, 0, sizeof surfaces);
}

uint8_t *OO2_Pixels (unsigned s)
{
	return at (s, 0, 0, 0, 0);
}

void OO2_Upload (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *src)
{
	uint8_t	*d = at (s, x, y, w, h);

	for (; h; h--, d += OO2_PITCH, src += w)
		memcpy (d, src, w);
}

void OO2_Fill (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, unsigned colour)
{
	uint8_t	*d = at (s, x, y, w, h);

	for (; h; h--, d += OO2_PITCH)
		memset (d, colour, w);
}

void OO2_Copy (unsigned from, unsigned sx, unsigned sy, unsigned to, unsigned dx, unsigned dy, unsigned w, unsigned h)
{
	uint8_t	*s = at (from, sx, sy, w, h), *d = at (to, dx, dy, w, h);

	for (; h; h--, s += OO2_PITCH, d += OO2_PITCH)
		memmove (d, s, w);
}

void OO2_Show (unsigned s, unsigned row) { (void)s, (void)row; }
void OO2_Palette (const uint16_t *rgb) { (void)rgb; }
void OO2_Fade (const uint16_t *from, const uint16_t *to, unsigned level) { (void)from, (void)to, (void)level; }
void OO2_Border (unsigned entry) { (void)entry; }

void OO2_Shot (unsigned i, const uint8_t *page, const uint8_t *palette)
{
	char	name[32];
	FILE	*f;

	sprintf (name, "SHOT%u.BIN", i);
	f = fopen (name, "wb");
	if (!f || fwrite (page, 1, 64000, f) != 64000 || fwrite (palette, 1, 768, f) != 768 || fclose (f))
	{
		fprintf (stderr, "oo2: can't write %s\n", name);
		exit (1);
	}
}

/* id's planar picture, its four planes of w/4 x h one after another, in rows of w: VL_MungePic undone */
static void deplane (uint8_t *p, unsigned w, unsigned h)
{
	static uint8_t	t[64000];
	unsigned		q = w / 4, pl, y, i;
	const uint8_t	*s = p;

	for (pl = 0; pl < 4; pl++)
		for (y = 0; y < h; y++)
			for (i = 0; i < q; i++)
				t[y * w + 4 * i + pl] = *s++;
	memcpy (p, t, w * h);
}

/* CAL_ExpandGrChunk's, on the host, once the chunk is decoded: a picture (its size from id's picture table) or the
   tile8 chunk, each 8x8 tile (all NUMTILE8 of them: past the 35 the chunk holds they are zero, and stay so) */
void OO2_DeplaneChunk (int chunk)
{
	uint8_t	*p = grsegs[chunk];
	int		i;

	if (chunk >= STARTPICS && chunk < STARTPICM)
	{
		if (pictable[chunk - STARTPICS].width & 3
		|| (uint32_t)pictable[chunk - STARTPICS].width * pictable[chunk - STARTPICS].height > 64000)
			Quit ("OO2_DeplaneChunk: a picture of no size in four planes");
		deplane (p, pictable[chunk - STARTPICS].width, pictable[chunk - STARTPICS].height);
	}
	else if (chunk >= STARTTILE8 && chunk < STARTTILE8M)
		for (i = 0; i < NUMTILE8; i++)
			deplane (p + i * 64, 8, 8);
}
