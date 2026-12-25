/*
 * crc.c: the CRC-32 both builds print their checks with (W2's data sums, src/port/sums.c; W3's level state,
 * src/port/level.c). The CRC is zlib's. Its table is in two halves of 16 bits, so that the 65816 does no 32-bit
 * arithmetic for each byte, and the halves are in a block, off the data bank, made at the first use and kept.
 *
 * On the card OO2_CrcOf is 65816 assembly (src/oo2/crc816.s: W4, #13, the owner's decision 3), and this one is its C
 * reference, OO2_CrcOfC, which the card's -oocrctest compares it with (src/oo2/crctest.c). The host runs this one.
 */
#include "WL_DEF.H"

#ifdef __OOCC__
#define OO2_CrcOf	OO2_CrcOfC
#endif

static uint16_t	*crclo, *crchi;		/* the table's low and high halves, 256 each */

static void crctable (void)
{
	uint16_t	i, k;
	uint32_t	c;

	crclo = malloc (256 * sizeof *crclo);
	crchi = malloc (256 * sizeof *crchi);
	if (!crclo || !crchi)
		Quit ("OO2_CrcStart: out of memory");
	for (i = 0; i < 256; i++)
	{
		c = i;
		for (k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xedb88320ul & (0 - (c & 1)));
		crclo[i] = (uint16_t)c;
		crchi[i] = (uint16_t)(c >> 16);
	}
}

void OO2_CrcStart (struct oo2_crc *c)
{
	if (!crclo)
		crctable ();
	c->lo = c->hi = 0xffff;
}

void OO2_CrcBytes (struct oo2_crc *c, const void *p, uint16_t n)
{
	const byte	*b = p;
	uint16_t	lo = c->lo, hi = c->hi;		/* the CRC so far, inverted */
	byte		i;

	while (n--)
	{
		i = (byte)(lo ^ *b++);
		lo = (uint16_t)((lo >> 8 | hi << 8) ^ crclo[i]);
		hi = (uint16_t)((hi >> 8) ^ crchi[i]);
	}
	c->lo = lo;
	c->hi = hi;
}

uint32_t OO2_CrcEnd (const struct oo2_crc *c)
{
	return ((uint32_t)c->hi << 16 | c->lo) ^ 0xfffffffful;
}

uint32_t OO2_CrcOf (const void *p, uint16_t n)
{
	struct oo2_crc	c;

	OO2_CrcStart (&c);
	OO2_CrcBytes (&c, p, n);
	return OO2_CrcEnd (&c);
}
