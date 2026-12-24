/*
 * tables.c: the tables id's BuildTables and CalcProjection made with float and double, and the atan2's
 * separators, read from WOLFTAB.BIN (tools/mktabfile.c gives its layout) into a block at start, on both builds,
 * so they are off the data bank (the owner's decision 2 on #11). finetangent, sintable and each view width's
 * pixelangle are used in place, in the block; the atan2's separators are copied out into a block of their own,
 * as the compiler lays the struct out. The file is in the current folder: the bundle, on the card. Its last four
 * bytes are a CRC-32 of the rest, checked before anything in it is used (review finding Q3 on #11).
 */
#include "WL_DEF.H"

#define TABFILE	"WOLFTAB.BIN"
#define HEAD	24

struct oo2_projection	oo2_projections[20];
struct oo2_atanquad		oo2_atanquads[4];

static memptr	tables, seps;

static void bad (char *why)
{
	static char	msg[80];

	sprintf (msg, "OO2_LoadTables: %s %s", TABFILE, why);
	Quit (msg);
}

static uint16_t get16 (const byte *p)
{
	return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t get32 (const byte *p)
{
	return get16 (p) | (uint32_t)get16 (p + 2) << 16;
}

/* zlib's CRC-32, as tools/mktabfile.c makes it */
static uint32_t crc32 (const byte *p, uint32_t len)
{
	uint32_t	crc = 0xfffffffful;
	int			k;

	while (len--)
		for (crc ^= *p++, k = 0; k < 8; k++)
			crc = (crc >> 1) ^ (0xedb88320ul & (0 - (crc & 1)));
	return crc ^ 0xfffffffful;
}

void OO2_LoadTables (int32_t **finetangent, int32_t **sintable)
{
	int			file;
	long		length;
	byte		*t, *p, *end;
	struct oo2_atansep	*s;
	uint16_t	q, i, nseps;

	file = open (TABFILE,O_RDONLY | O_BINARY);
	if (file == -1)
		bad ("is missing");
	length = filelength (file);
	if (length < HEAD + 4 || length > 0x8000l)
		bad ("is the wrong length");
	MM_GetPtr (&tables,length);
	t = tables;
	if (!CA_FarRead (file,t,length))	/* one read, at most 32 KB: never read's negative int */
		bad ("can't be read");
	close (file);
	if (memcmp (t,"WOLFTAB1",8) || get32 (t + 8) != 0x04030201ul || get16 (t + 12) != 900 || get16 (t + 14) != 451
	|| get16 (t + 16) != 20 || get16 (t + 18) != 4 || get32 (t + 20) != (uint32_t)length)
		bad ("isn't this port's");
	if (*(uint32_t *)(t + 8) != 0x04030201ul)		/* the tables are used in place */
		bad ("is in the other byte order");
	if (crc32 (t,(uint32_t)length - 4) != get32 (t + length - 4))
		bad ("is damaged: its CRC-32 doesn't match");

	*finetangent = (int32_t *)(t + HEAD);
	*sintable = (int32_t *)(t + HEAD + 900*4);
	p = t + HEAD + (900+451)*4;
	end = t + length - 4;			/* the CRC */
	for (q = 0; q < 20; q++)
	{
		if (end - p < 12 || get16 (p + 8) != (q + 1) * 16 || end - p < 12 + 2 * (long)get16 (p + 8))
			bad ("has a bad projection");
		oo2_projections[q].scale = (int32_t)get32 (p);
		oo2_projections[q].heightnumerator = (int32_t)get32 (p + 4);
		oo2_projections[q].viewwidth = get16 (p + 8);
		oo2_projections[q].minheightdiv = (int16_t)get16 (p + 10);
		oo2_projections[q].pixelangle = (const int16_t *)(p + 12);
		p += 12 + 2 * oo2_projections[q].viewwidth;
	}

	/* the separators: counted first, then copied out */
	for (q = 0, nseps = 0, t = p; q < 4; q++)
	{
		if (end - t < 4 || end - t < 4 + 12 * (long)get16 (t + 2))
			bad ("has a bad quadrant");
		nseps += get16 (t + 2);
		t += 4 + 12 * get16 (t + 2);
	}
	if (t != end || nseps != ANGLES)
		bad ("has the wrong length of separators");
	MM_GetPtr (&seps,nseps * (long)sizeof(struct oo2_atansep));
	s = seps;
	for (q = 0; q < 4; q++)
	{
		oo2_atanquads[q].base = (int16_t)get16 (p);
		oo2_atanquads[q].n = (int16_t)get16 (p + 2);
		oo2_atanquads[q].sep = s;
		for (i = 0, p += 4; i < (uint16_t)oo2_atanquads[q].n; i++, p += 12, s++)
		{
			s->u = get32 (p);
			s->w = get32 (p + 4);
			s->value = (int16_t)get16 (p + 8);
		}
	}
}
