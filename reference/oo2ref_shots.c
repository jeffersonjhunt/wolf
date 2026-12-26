/*
 * oo2ref_shots.c: the reference's screens (W5, issue 14: the owner's decision 9 on its plan, review V1). Built only
 * with -DOO2REF_SHOTS (make refshots), never into the goldens' WOLFREF.EXE.
 *
 * id's own VGA code draws each screen, and this keeps what DOSBox-X's VGA shows, so the port's screens (drawn by
 * src/port/id_vl.c on both builds) are held to id's. The command line takes the port's options:
 *
 *     WOLFREF -ooscreens N [-ookey I K] [-oohelp]
 *
 * A screen is shown when id's VL_FadeIn ends (the patch's hook there), as the port counts them. At each of the
 * first N this writes SHOTi.BIN, as the host's -ooshot does: the page the CRTC shows, its 200 rows of 320 palette
 * indexes read back from the VGA's four planes (pixel x of a row is plane x & 3, byte x >> 2, 80 bytes a row), then
 * the DAC's 768 bytes, 6 bits each, read by id's own VL_GetPalette. After screen N it ends, by id's Quit. Every
 * screen is kept, not only the shots: make hosttest compares each with the host's (tools/screencheck.py ref).
 *
 * The sign-on is screen 0, at FinishSignon's wait for a key (the patch's hook there), as the port counts it: its
 * SHOT0.BIN is written whatever N is.
 *
 * -ookey I K presses scan code K once screen I is shown: the first IN_CheckAck after it finds K in LastScan (the
 * patch's hook in ID_IN.C), as if the keyboard's interrupt had put it there. -oohelp runs id's HelpScreens at
 * DemoLoop's start, right after id's start-up, in place of the attract loop: its first page is screen 1.
 *
 * Files by DOS handles, as GOLDEN.TXT's: id's memory manager takes the heap at start-up, so stdio can't open one.
 * The buffers are far, and the near data is a few short strings: DGROUP is all but full (oo2ref_lib.c's coreleft).
 * Each screen also gets a line in the program's text (OUT.TXT): "oo2ref: screen I crtc C displayofs D".
 */
#include "WL_DEF.H"

#define CRTC_INDEX_PORT	0x3d4
#define GC_INDEX_PORT	0x3ce

static int		parsed, screens, keyscreen, keycode, keyed, help, shown;

static void say (const char *s)
{
	write (1, s, strlen (s));
}

static void sayu (unsigned v)
{
	char	b[8], *p = b + sizeof b;

	*--p = 0;
	do
		*--p = (char)('0' + v % 10);
	while (v /= 10);
	say (p);
}

static void parse (void)
{
	int		i;

	if (parsed)
		return;
	parsed = 1;
	for (i = 1; i < _argc; i++)
		if (!strcmp (_argv[i], "-ooscreens") && i + 1 < _argc)
			screens = atoi (_argv[++i]);
		else if (!strcmp (_argv[i], "-ookey") && i + 2 < _argc)
		{
			keyscreen = atoi (_argv[++i]);
			keycode = atoi (_argv[++i]);
		}
		else if (!strcmp (_argv[i], "-oohelp"))
			help = 1;
	if (screens < 1 || screens > 32 || (keyscreen && (keyscreen >= screens || keycode < 1 || keycode > 127))
	|| (help && screens != 1))
		Quit ("oo2ref: bad -ooscreens, -ookey or -oohelp");
}

/* DemoLoop's start (the patch): the help screens if asked for, else on into id's attract loop */
void oo2ref_shots_start (void)
{
	parse ();
	if (help)
	{
		HelpScreens ();
		Quit ("oo2ref: HelpScreens returned");
	}
}

/* IN_CheckAck's start (the patch): -ookey's key, once */
int oo2ref_shots_key (void)
{
	parse ();
	if (!keyscreen || keyed || shown < keyscreen)
		return 0;
	keyed = 1;
	return keycode;
}

/* n bytes of a far buffer to fd, by a small near one */
static void put (int fd, const byte far *b, unsigned n)
{
	byte		chunk[64];
	unsigned	k, i;

	for (; n; n -= k, b += k)
	{
		k = n < sizeof chunk ? n : sizeof chunk;
		for (i = 0; i < k; i++)
			chunk[i] = b[i];
		if (write (fd, chunk, k) != (int)k)
			Quit ("oo2ref: can't write SHOTi.BIN");
	}
}

/* Screen s, as the VGA shows it, to SHOTs.BIN */
static void keepscreen (unsigned s)
{
	static byte far	row[320];
	static byte far	pal[768];
	char			name[16], *p;
	unsigned		crtc, y, i, plane, gcindex, readmap, mode;
	byte far		*vga;
	int				fd;

	outportb (CRTC_INDEX_PORT, 0x0c);
	crtc = (unsigned)inportb (CRTC_INDEX_PORT + 1) << 8;
	outportb (CRTC_INDEX_PORT, 0x0d);
	crtc |= inportb (CRTC_INDEX_PORT + 1);
	say ("oo2ref: screen ");
	sayu (s);
	say (" crtc ");
	sayu (crtc);
	say (" displayofs ");
	sayu (displayofs);
	say ("\r\n");

	strcpy (name, "SHOT");
	p = name + 4;
	if (s >= 10)
		*p++ = (char)('0' + s / 10);
	*p++ = (char)('0' + s % 10);
	strcpy (p, ".BIN");
	fd = open (name, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	if (fd < 0)
		Quit ("oo2ref: can't write SHOTi.BIN");

	/* the page, plane by plane into each row; the graphics controller as it was found, after */
	gcindex = inportb (GC_INDEX_PORT);
	outportb (GC_INDEX_PORT, GC_READMAP);
	readmap = inportb (GC_INDEX_PORT + 1);
	outportb (GC_INDEX_PORT, GC_MODE);
	mode = inportb (GC_INDEX_PORT + 1);
	outportb (GC_INDEX_PORT + 1, mode & ~8);	/* read mode 0: a plane's byte as it is */
	for (y = 0; y < 200; y++)
	{
		vga = (byte far *)MK_FP (SCREENSEG, crtc + y * 80);
		for (plane = 0; plane < 4; plane++)
		{
			outportb (GC_INDEX_PORT, GC_READMAP);
			outportb (GC_INDEX_PORT + 1, plane);
			for (i = 0; i < 80; i++)
				row[4 * i + plane] = vga[i];
		}
		put (fd, row, 320);
	}
	outportb (GC_INDEX_PORT, GC_MODE);
	outportb (GC_INDEX_PORT + 1, mode);
	outportb (GC_INDEX_PORT, GC_READMAP);
	outportb (GC_INDEX_PORT + 1, readmap);
	outportb (GC_INDEX_PORT, gcindex);

	VL_GetPalette (pal);
	put (fd, pal, 768);
	if (close (fd))
		Quit ("oo2ref: can't write SHOTi.BIN");
}

/* FinishSignon's wait (the patch): the sign-on, screen 0 */
void oo2ref_shots_signon (void)
{
	parse ();
	keepscreen (0);
}

/* VL_FadeIn's end (the patch): a screen is shown */
void oo2ref_shots_shown (void)
{
	parse ();
	if (++shown > screens)
		return;
	keepscreen (shown);
	if (shown == screens)
		Quit ("");
}
