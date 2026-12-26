/*
 * oo2ref_frames.c: the frames of the demos (W6, #15: the owner's decision 4 on its plan, comment 9432). Built into
 * the reference only with -DOO2REF_FRAMES (make refframes), never into the goldens' WOLFREF.EXE, and into the
 * host build, which writes the same file, so make hosttest holds the host's 3D view to id's own.
 *
 * At each ThreeDRefresh of a demo, once the view is drawn (the weapon too) and before the fizzle and the flip, this
 * writes a line to FRAMES.TXT:
 *
 *     <demo> <frame> <step> <crc32>
 *
 * the frame counted from 0 in each demo, the step the golden checksum line after it will have (oo2ref_golden.c),
 * and zlib's CRC-32 of the view's viewwidth x viewheight palette indexes, row by row, in the page being drawn
 * (bufferofs, with screenofs added). The reference reads them back from the VGA's four planes, as oo2ref_shots.c
 * reads a screen (pixel x of a row is plane x & 3, byte x >> 2, 80 bytes a row); the host from its page.
 *
 * FRAME0.BIN is demo 0's first frame, and -ooframe D F (on the command line, as WOLFREF's or the host's) also
 * writes demo D's frame F to FRAMEd_f.BIN, to see where two runs differ: viewwidth and viewheight as 16-bit words,
 * then the indexes. In the reference, -oodemos N plays the first N of the four demos (oo2ref.patch's DemoLoop):
 * make refframes plays demo 0.
 *
 * Files by DOS handles, as GOLDEN.TXT's; the buffers far, as DGROUP is all but full (oo2ref_shots.c).
 */
#include "WL_DEF.H"

#ifndef OO2_HOST
#define CRTC_INDEX_PORT	0x3d4
#define GC_INDEX_PORT	0x3ce
#endif

void oo2ref_golden_where (int *demo, unsigned *step);

static int				parsed, frames = -1, dumpdemo = -1, dumpframe = -1, lastdemo = -1, demos = 4;
static unsigned			frame;
static unsigned long far	table[256];
static byte far			row[MAXVIEWWIDTH];

static void parse (void)
{
	int		i;

	if (parsed)
		return;
	parsed = 1;
	for (i = 1; i < _argc; i++)
		if (!strcmp (_argv[i], "-ooframe") && i + 2 < _argc)
		{
			dumpdemo = atoi (_argv[++i]);
			dumpframe = atoi (_argv[++i]);
		}
		else if (!strcmp (_argv[i], "-oodemos") && i + 1 < _argc)
			demos = atoi (_argv[++i]);
	if (demos < 1 || demos > 4)
		Quit ("oo2ref: -oodemos takes N, 1 to 4");
}

/* The reference's headless DemoLoop (oo2ref.patch): how many of the four demos to play */
int oo2ref_frames_demos (void)
{
	parse ();
	return demos;
}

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
			Quit ("oo2ref: can't write a frame's file");
	}
}

/* Row y of the view, into row */
static void getrow (unsigned y)
{
#ifdef OO2_HOST
	_fmemcpy (row, OO2_ScreenPixel (bufferofs, 0, y), viewwidth);
#else
	byte far	*vga = (byte far *)MK_FP (SCREENSEG, bufferofs + y * SCREENBWIDE);
	unsigned	plane, i;

	for (plane = 0; plane < 4; plane++)
	{
		outportb (GC_INDEX_PORT, GC_READMAP);
		outportb (GC_INDEX_PORT + 1, plane);
		for (i = 0; i < (unsigned)viewwidth / 4; i++)
			row[4 * i + plane] = vga[i];
	}
#endif
}

static void putnum (char **p, unsigned long v, int base, int width)
{
	char	d[12];
	int		n = 0;

	do
	{
		d[n++] = "0123456789abcdef"[v % base];
		v /= base;
	} while (v);
	while (n < width)
		d[n++] = '0';
	while (n)
		*(*p)++ = d[--n];
}

/* ThreeDRefresh, the view drawn (the patch's hook, and the host's OO2_Frame) */
void oo2ref_frames_frame (void)
{
	unsigned long	crc;
	unsigned		y, x, k, step;
	int				demo, dump, fd;
	char			line[48], *p = line, name[24];
#ifndef OO2_HOST
	unsigned		gcindex, readmap, mode;
#endif

#ifdef OO2_HOST
	if (!oo2_demos || !demoplayback)	/* the golden demos only, as GOLDEN.TXT */
		return;
#endif
	parse ();
	if (frames < 0)
	{
		frames = open ("FRAMES.TXT", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
		if (frames < 0)
			Quit ("oo2ref: can't write FRAMES.TXT");
		for (k = 0; k < 256; k++)
		{
			crc = k;
			for (y = 0; y < 8; y++)
				crc = (crc & 1) ? 0xedb88320ul ^ (crc >> 1) : crc >> 1;
			table[k] = crc;
		}
	}
	oo2ref_golden_where (&demo, &step);
	if (demo != lastdemo)
	{
		lastdemo = demo;
		frame = 0;
	}

	dump = -1;
	if ((demo == 0 && frame == 0) || (demo == dumpdemo && (int)frame == dumpframe))
	{
		strcpy (name, "FRAME");
		p = name + 5;
		if (demo || frame)
		{
			putnum (&p, demo, 10, 1);
			*p++ = '_';
			putnum (&p, frame, 10, 1);
		}
		else
			*p++ = '0';
		strcpy (p, ".BIN");
		dump = open (name, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
		if (dump < 0)
			Quit ("oo2ref: can't write a frame's file");
		row[0] = (byte)viewwidth, row[1] = (byte)(viewwidth >> 8);
		row[2] = (byte)viewheight, row[3] = (byte)(viewheight >> 8);
		put (dump, row, 4);
	}

#ifndef OO2_HOST
	gcindex = inportb (GC_INDEX_PORT);
	outportb (GC_INDEX_PORT, GC_READMAP);
	readmap = inportb (GC_INDEX_PORT + 1);
	outportb (GC_INDEX_PORT, GC_MODE);
	mode = inportb (GC_INDEX_PORT + 1);
	outportb (GC_INDEX_PORT + 1, mode & ~8);	/* read mode 0: a plane's byte as it is */
#endif
	crc = 0xfffffffful;
	for (y = 0; y < (unsigned)viewheight; y++)
	{
		getrow (y);
		for (x = 0; x < (unsigned)viewwidth; x++)
			crc = table[(crc ^ row[x]) & 0xff] ^ (crc >> 8);
		if (dump >= 0)
			put (dump, row, viewwidth);
	}
	crc ^= 0xfffffffful;
#ifndef OO2_HOST
	outportb (GC_INDEX_PORT, GC_MODE);
	outportb (GC_INDEX_PORT + 1, mode);
	outportb (GC_INDEX_PORT, GC_READMAP);
	outportb (GC_INDEX_PORT + 1, readmap);
	outportb (GC_INDEX_PORT, gcindex);
#endif
	if (dump >= 0 && close (dump))
		Quit ("oo2ref: can't write a frame's file");

	p = line;
	putnum (&p, demo, 10, 1);
	*p++ = ' ';
	putnum (&p, frame, 10, 1);
	*p++ = ' ';
	putnum (&p, step, 10, 1);
	*p++ = ' ';
	putnum (&p, crc, 16, 8);
	*p++ = '\r';
	*p++ = '\n';
	if (write (frames, line, p - line) != p - line)
		Quit ("oo2ref: can't write FRAMES.TXT");
	frame++;
}
