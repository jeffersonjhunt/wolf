/*
 * borland.c: the Borland library calls id's code makes that are not standard C (borland.h), for the port.
 * The machine's (the mouse, the BIOS, the ports) answer as a machine without them: no mouse, nothing to read.
 */
#include "borland.h"

int    _argc;
char **_argv;

uint16_t _AX, _BX, _CX, _DX, _DI;

/* The mouse driver (int 33h): none is present (reset gives AX 0); the BIOS video calls do nothing. */
void geninterrupt (int n)
{
	if (n == 0x33)
		_AX = _BX = _CX = _DX = 0;
}

unsigned OO2_DisableInts (void)
{
	return 0;
}

void OO2_RestoreInts (unsigned flags)
{
	(void)flags;
}

void *farmalloc (unsigned long size)
{
	if (size > (size_t)-1)		/* under oocc, over 64 KB: malloc can't */
		return NULL;
	return malloc (size ? (size_t)size : 1);
}

void farfree (void *block)
{
	free (block);
}

/* id's memory manager asks how much there is before it takes it: the port's (src/port/id_mm.c) doesn't. */
unsigned long farcoreleft (void)
{
	return 0x80000ul;
}

unsigned long coreleft (void)
{
	return 0x8000ul;
}

/* By seeking to the end and back: the SDK has no fstat */
long filelength (int handle)
{
	long at = lseek (handle, 0, SEEK_CUR), end;

	if (at < 0 || (end = lseek (handle, 0, SEEK_END)) < 0 || lseek (handle, at, SEEK_SET) < 0)
		return -1;
	return end;
}

static char *utoa_ (unsigned long v, char *s, int radix, int neg)
{
	char d[34];
	int n = 0;
	char *p = s;

	do
	{
		d[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[v % radix];
		v /= radix;
	} while (v);
	if (neg)
		*p++ = '-';
	while (n)
		*p++ = d[--n];
	*p = 0;
	return s;
}

/* Borland's itoa takes a 16-bit int: its value is printed as id's code had it */
char *itoa (int value, char *string, int radix)
{
	value = (int16_t)value;
	if (radix == 10 && value < 0)
		return utoa_ ((unsigned long)-(long)value, string, radix, 1);
	return utoa_ ((uint16_t)value, string, radix, 0);
}

char *ltoa (long value, char *string, int radix)
{
	value = (int32_t)value;
	if (radix == 10 && value < 0)
		return utoa_ ((unsigned long)-value, string, radix, 1);
	return utoa_ ((uint32_t)value, string, radix, 0);
}

char *ultoa (unsigned long value, char *string, int radix)
{
	return utoa_ ((uint32_t)value, string, radix, 0);
}

char *strlwr (char *s)
{
	char *p;

	for (p = s; *p; p++)
		*p = tolower ((unsigned char)*p);
	return s;
}

/* findfirst and findnext: src/port/findfile.c */

unsigned _dos_write (int handle, const void *buf, unsigned n, uint16_t *written)
{
	long w = OO2_FileWrite (handle, buf, n);	/* not write: its int answer is negative past 32 KB (P1 on #11) */

	if (w < 0)
		return errno;
	*written = (uint16_t)w;
	return 0;
}

unsigned _dos_getdiskfree (unsigned drive, struct diskfree_t *d)
{
	(void)drive;
	d->avail_clusters = d->total_clusters = 0x4000;
	d->bytes_per_sector = 512;
	d->sectors_per_cluster = 8;
	return 0;
}

/* No wall-clock time: the jukebox always starts at its first page. */
void _dos_gettime (struct dostime_t *t)
{
	memset (t, 0, sizeof *t);
}

/* The VGA's memory reads as the screen (src/port/id_vl.c: FinishSignon's bar colour); the BIOS's data reads 0 */
unsigned char peekb (unsigned seg, unsigned off)
{
	if (seg == 0xa000)
		return OO2_VGAPeek ((uint16_t)off);
	return 0;
}

unsigned peek (unsigned seg, unsigned off)
{
	(void)seg, (void)off;
	return 0;
}

void harderr (int (*handler) ())
{
	(void)handler;
}

int bioskey (int cmd)
{
	(void)cmd;
	return 0;
}

void outportb (unsigned port, unsigned char value)
{
	(void)port, (void)value;
}

void clrscr (void)
{
}

void gotoxy (int x, int y)
{
	(void)x, (void)y;
}

void *OO2_VGAMemory (unsigned offset)
{
	fprintf (stderr, "oo2: the VGA's memory at %04x: there is none, headless\n", offset);
	abort ();
	return NULL;
}
