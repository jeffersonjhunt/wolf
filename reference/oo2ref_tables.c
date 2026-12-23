/*
 * oo2ref_tables.c: the reference build's trig and projection tables, to TABLES.BIN (reference/README.md).
 *
 * Built with -DOO2REF_TABLES, InitGame calls this right after NewViewSize (viewsize), so the tables are the ones
 * BuildTables, SetViewSize and CalcProjection made at the view size the demos play at (15, from CONFIG.WL6). The
 * port's host build makes the same tables with its own compiler and is checked against these, entry by entry.
 *
 * The file, all little-endian:
 *
 *     "WOLFTABS"  u16 version (1)  u16 number of records
 *     each record: name (16 bytes, NUL-padded)  u16 size of an entry (2 or 4)  u16 entries  the entries
 *
 * Each entry is written as 16 or 32 bits, whatever the compiler's own sizes, as the golden checksums are
 * (oo2ref_golden.c). tools/ref/tables.py reads it.
 */
#include "WL_DEF.H"

#define OO2REF_TABLES_VERSION 1
#define OO2REF_TABLES_RECORDS 14

static int      tablesfd = -1;  /* a DOS handle: stdio can't open a file once id's memory manager has the heap */
static unsigned char buf[32];   /* the stack is small (oo2ref_lib.c, coreleft): far tables go out through this */
static unsigned bufn;

static void flush (void)
{
	if (bufn && write (tablesfd, buf, bufn) != (int)bufn)
		Quit ("oo2ref: can't write TABLES.BIN");
	bufn = 0;
}

static void put8 (unsigned b)
{
	if (bufn == sizeof buf)
		flush ();
	buf[bufn++] = b & 0xff;
}

static void put16 (unsigned v)
{
	put8 (v & 0xff);
	put8 (v >> 8);
}

static void put32 (unsigned long v)
{
	put16 ((unsigned)(v & 0xffff));
	put16 ((unsigned)(v >> 16));
}

static void record (const char *name, unsigned size, unsigned count)
{
	unsigned i;

	for (i = 0; i < 16; i++)
	{
		put8 (*name);
		if (*name)
			name++;
	}
	put16 (size);
	put16 (count);
}

static void one16 (const char *name, unsigned v)
{
	record (name, 2, 1);
	put16 (v);
}

static void one32 (const char *name, unsigned long v)
{
	record (name, 4, 1);
	put32 (v);
}

void oo2ref_tables_dump (void)
{
	unsigned i;

	tablesfd = open ("TABLES.BIN", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	if (tablesfd < 0)
		Quit ("oo2ref: can't write TABLES.BIN");
	bufn = 0;

	for (i = 0; i < 8; i++)
		put8 ("WOLFTABS"[i]);
	put16 (OO2REF_TABLES_VERSION);
	put16 (OO2REF_TABLES_RECORDS);

	/* SetViewSize's */
	one16 ("viewsize", viewsize);
	one16 ("viewwidth", viewwidth);
	one16 ("viewheight", viewheight);
	one16 ("centerx", centerx);
	one16 ("shootdelta", shootdelta);

	/* CalcProjection's */
	one32 ("focallength", focallength);
	one32 ("scale", scale);
	one32 ("heightnumerator", heightnumerator);
	one16 ("minheightdiv", minheightdiv);
	one32 ("maxslope", maxslope);
	one32 ("mindist", mindist);
	record ("pixelangle", 2, viewwidth);
	for (i = 0; i < (unsigned)viewwidth; i++)
		put16 (pixelangle[i]);

	/* BuildTables's. sintable has the one entry more that BuildTables writes (oo2ref.patch, WL_DRAW.C). */
	record ("finetangent", 4, FINEANGLES/4);
	for (i = 0; i < FINEANGLES/4; i++)
		put32 (finetangent[i]);
	record ("sintable", 4, ANGLES+ANGLES/4+1);
	for (i = 0; i < ANGLES+ANGLES/4+1; i++)
		put32 (sintable[i]);

	flush ();
	close (tablesfd);
	tablesfd = -1;
}
