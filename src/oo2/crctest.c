/*
 * crctest.c: the card's CRC in 65816 assembly (src/oo2/crc816.s) against its C reference (src/port/crc.c's, named
 * OO2_CrcOfC on the card), on the card (W4, #13, the owner's decision 3). -oocrctest runs it after OOGS starts, in
 * place of id's start-up, then the program ends:
 *
 *     wolf: crctest N cases, B bytes, 0 differ: pass
 *     wolf: crctest time: the assembly U us a byte, the C V us a byte      a record, never compared
 *
 * or, on any difference (the first few named, by the buffer's address, its length and both CRCs), on a compare of
 * nothing, or on CRCs that never vary, a reason, then "wolf: FAIL", which fails test/crc.test.
 *
 * The cases, each a buffer and a length given to both:
 * - zlib's check value, the CRC of "123456789", cbf43926, from both, so the two can't agree on a wrong CRC;
 * - every length from 0 to SHORT, at each of the first four offsets into a buffer from the heap, so that the
 *   assembly's pairs of bytes and its last byte alone are both taken at odd and even lengths and places;
 * - each byte value alone (the last byte's way, every table entry), and each first of two (the pairs' way);
 * - NRANDOM random lengths up to LONG at random places in the buffer, which take in page crossings, LONG past the
 *   largest record the demos sum (reference/oo2ref_golden.c's GOLDBUFSIZE, 5,228 bytes), and the whole buffer;
 * - in a bank of its own from OODOS, buffers at the bank's start and ending at its second-last byte, the last a C
 *   object may hold (the ABI's 9.3: no object crosses a bank or holds its last byte), and the 65,535 bytes from the
 *   bank's start, the most a length can say.
 * The buffers' contents are random, from a fixed seed: the same every run.
 */
#include <stdio.h>
#include <os.h>
#include "WL_DEF.H"

#define BUFN	8192u		/* the heap buffer */
#define SHORT	300u		/* every length up to this, at offsets 0 to 3 */
#define LONG	5400u		/* random lengths up to this */
#define NRANDOM	100u
#define NTIME	20u			/* the timing's passes over a record's worth */
#define TIMEN	5228u

static unsigned long	cases, bytes, differ;
static uint32_t			first;
static boolean			varied;
static uint16_t			x = 0xace1;

/* A 16-bit xorshift: cheap enough to fill a bank */
static uint16_t rnd (void)
{
	x ^= x << 7;
	x ^= x >> 9;
	x ^= x << 8;
	return x;
}

static void fill (byte *p, uint16_t n)
{
	while (n--)
		*p++ = (byte)rnd ();
}

static void check (const byte *p, uint16_t n)
{
	uint32_t	got = OO2_CrcOf (p, n), want = OO2_CrcOfC (p, n);

	if (!cases)
		first = want;
	else if (want != first)
		varied = true;
	cases++;
	bytes += n;
	if (got == want)
		return;
	if (differ++ < 5)
		printf ("wolf: crctest: %u bytes at %06lx: the assembly's %08lx, the C's %08lx\n", n,
				(unsigned long)(uintptr_t)p, (unsigned long)got, (unsigned long)want);
}

/* Tenths of a microsecond a byte */
static unsigned long us10 (unsigned long ms, unsigned long n)
{
	return n ? ms * 10000ul / n : 0;
}

/* 0 if every case gave the same CRC from both */
int OO2_CrcTest (void)
{
	static const char	nine[] = "123456789";
	static const uint16_t edge[] = {1, 2, 3, 4, 255, 256, 257, TIMEN};
	byte				*buf, *bank, two[2];
	uint32_t			a, c;
	uint16_t			n, i, k;
	unsigned long		t, ta, tc;
	boolean				ok = true;

	buf = malloc (BUFN);
	if (!buf || mem_alloc (MEM_BANK, MAF_BANK, 0, (void **)&bank))
	{
		printf ("wolf: crctest: no memory for its buffers\nwolf: FAIL\n");
		return 1;
	}
	fill (buf, BUFN);
	fill (bank, 0xffff);		/* all but the bank's last byte */

	a = OO2_CrcOf (nine, 9);
	c = OO2_CrcOfC (nine, 9);
	if (a != 0xcbf43926ul || c != 0xcbf43926ul)
	{
		printf ("wolf: crctest: the CRC of \"123456789\" is %08lx by the assembly and %08lx by the C, not cbf43926\n",
				(unsigned long)a, (unsigned long)c);
		ok = false;
	}
	for (k = 0; k < 4; k++)
		for (n = 0; n <= SHORT; n++)
			check (buf + k, n);
	for (i = 0; i < 256; i++)
	{
		two[0] = (byte)i;
		two[1] = (byte)rnd ();
		check (two, 1);
		check (two, 2);
	}
	for (i = 0; i < NRANDOM; i++)
	{
		n = rnd () % (LONG + 1);
		check (buf + rnd () % (BUFN - n + 1), n);
	}
	check (buf, BUFN);
	for (i = 0; i < sizeof edge / sizeof edge[0]; i++)
	{
		check (bank, edge[i]);							/* at the bank's start */
		check (bank + (0xffffu - edge[i]), edge[i]);	/* to its second-last byte */
	}
	check (bank, 0xffff);

	t = tm_ms ();
	for (i = 0; i < NTIME; i++)
		OO2_CrcOf (buf, TIMEN);
	ta = tm_ms () - t;
	t = tm_ms ();
	for (i = 0; i < NTIME; i++)
		OO2_CrcOfC (buf, TIMEN);
	tc = tm_ms () - t;
	mem_free (bank);
	free (buf);

	if (!cases || !bytes)
	{
		printf ("wolf: crctest: nothing compared\n");
		ok = false;
	}
	else if (!varied)
	{
		printf ("wolf: crctest: every case's CRC is %08lx: the cases compare nothing\n", (unsigned long)first);
		ok = false;
	}
	if (differ)
	{
		printf ("wolf: crctest: %lu cases, %lu bytes, %lu differ\n", cases, bytes, differ);
		ok = false;
	}
	if (!ok)
	{
		printf ("wolf: FAIL\n");
		return 1;
	}
	printf ("wolf: crctest %lu cases, %lu bytes, 0 differ: pass\n", cases, bytes);
	a = us10 (ta, (unsigned long)NTIME * TIMEN);
	c = us10 (tc, (unsigned long)NTIME * TIMEN);
	printf ("wolf: crctest time: the assembly %lu.%lu us a byte, the C %lu.%lu us a byte, over %u passes of %u "
			"bytes\n", (unsigned long)a / 10, (unsigned long)a % 10, (unsigned long)c / 10, (unsigned long)c % 10,
			NTIME, TIMEN);
	return 0;
}
