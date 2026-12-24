/*
 * mktabfile.c: WOLFTAB.BIN, the tables id's BuildTables and CalcProjection made with float and double (made by
 * tools/mktables.c) and the port's atan2's separators (made by tools/mkatan.py), as one file that both builds read
 * at start into a block, off the data bank (the owner's decision 2 on #11; src/port/tables.c reads it). Built on
 * the host with the generated C, build/host/gen/tables.c and atan.c, so the file holds exactly what the unit
 * tests test.
 *
 *   mktabfile OUT.BIN
 *
 * The file, every number little-endian, each 32-bit one at a multiple of 4 from the start:
 *
 *   0   "WOLFTAB1"
 *   8   u32  0x04030201, which a reader that uses the tables in place reads to check its byte order
 *   12  u16  900, finetangent's entries;  u16  451, sintable's
 *   16  u16  20, the projections;  u16  4, the atan2's quadrants
 *   20  u32  the file's length
 *   24  i32  finetangent[900], then i32 sintable[451]
 *       each projection: i32 scale, i32 heightnumerator, u16 viewwidth, i16 minheightdiv, i16 pixelangle[viewwidth]
 *       each quadrant: i16 base, u16 n, then n separators: u32 u, u32 w, i16 value, u16 0
 *       u32  a CRC-32 (zlib's) of every byte before it, which the reader checks: the length and the counts can't
 *            see a changed table entry
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "oo2port.h"

extern const int32_t oo2_finetangent[900];
extern const int32_t oo2_sintable[451];

static unsigned char *buf;
static size_t n, room;

static void put (uint32_t v, int bytes)
{
	int i;

	if (n + bytes > room)
	{
		room = room ? room * 2 : 65536;
		buf = realloc (buf, room);
		if (!buf)
		{
			fprintf (stderr, "mktabfile: out of memory\n");
			exit (1);
		}
	}
	for (i = 0; i < bytes; i++)
		buf[n++] = (unsigned char)(v >> (8 * i));
}

static uint32_t crc32 (const unsigned char *p, size_t len)
{
	uint32_t	crc = 0xfffffffful;
	int			k;

	while (len--)
		for (crc ^= *p++, k = 0; k < 8; k++)
			crc = (crc >> 1) ^ (0xedb88320ul & (0 - (crc & 1)));
	return crc ^ 0xfffffffful;
}

int main (int argc, char **argv)
{
	FILE *f;
	int i, q;

	if (argc != 2)
	{
		fprintf (stderr, "usage: mktabfile OUT.BIN\n");
		return 2;
	}
	for (i = 0; i < 8; i++)
		put ((unsigned char)"WOLFTAB1"[i], 1);
	put (0x04030201ul, 4);
	put (900, 2), put (451, 2), put (20, 2), put (4, 2);
	put (0, 4);					/* the length, below */
	for (i = 0; i < 900; i++)
		put ((uint32_t)oo2_finetangent[i], 4);
	for (i = 0; i < 451; i++)
		put ((uint32_t)oo2_sintable[i], 4);
	for (q = 0; q < 20; q++)
	{
		const struct oo2_projection *p = &oo2_projections[q];

		if (p->viewwidth != (q + 1) * 16)
		{
			fprintf (stderr, "mktabfile: projection %d is for %u columns, not %d\n", q, p->viewwidth, (q + 1) * 16);
			return 1;
		}
		put ((uint32_t)p->scale, 4), put ((uint32_t)p->heightnumerator, 4);
		put (p->viewwidth, 2), put ((uint16_t)p->minheightdiv, 2);
		for (i = 0; i < p->viewwidth; i++)
			put ((uint16_t)p->pixelangle[i], 2);
	}
	for (q = 0; q < 4; q++)
	{
		const struct oo2_atanquad *a = &oo2_atanquads[q];

		put ((uint16_t)a->base, 2), put ((uint16_t)a->n, 2);
		for (i = 0; i < a->n; i++)
		{
			put (a->sep[i].u, 4), put (a->sep[i].w, 4);
			put ((uint16_t)a->sep[i].value, 2), put (0, 2);
		}
	}
	for (i = 0; i < 4; i++)
		buf[20 + i] = (unsigned char)((n + 4) >> (8 * i));	/* the length, with the CRC */
	put (crc32 (buf, n), 4);
	f = fopen (argv[1], "wb");
	if (!f || fwrite (buf, 1, n, f) != n || fclose (f) != 0)
	{
		perror (argv[1]);
		return 1;
	}
	return 0;
}
