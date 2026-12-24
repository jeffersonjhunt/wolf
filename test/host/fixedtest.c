/*
 * fixedtest.c: the port's FixedByFrac and OO2_IDiv (src/port/fixed.c) against the reference's C for id's asm
 * (reference/oo2ref.patch, WL_DRAW.C: FixedByFrac, and TransformActor's idiv), here with the reference's widths
 * spelled out (unsigned 16 bits, long 32).
 *
 *   fixedtest     exit 0 if they agree at every input tried, 1 if not
 *
 * Tried: every pair from a list of edge values (0, 1, the signs' edges, the fractions' edges and their
 * neighbours), sintable's every entry against a sweep of positions, and 2**25 pairs from a fixed random sequence.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef int32_t fixed;
fixed FixedByFrac (fixed a, fixed b);
uint32_t OO2_IDiv (int32_t num, int16_t div);
extern const int32_t oo2_sintable[451];

void Quit (char *error)
{
	fprintf (stderr, "fixedtest: Quit: %s\n", error);
	exit (1);
}

/* The reference's (reference/oo2ref.patch), with unsigned as uint16_t and unsigned long as uint32_t */
static fixed RefFixedByFrac (fixed a, fixed b)
{
	uint16_t	si,ax,cx,bx,di;
	uint32_t	r;

	si = (uint16_t)((uint32_t)b>>16);		// sign of result = sign of fraction
	ax = (uint16_t)a;
	cx = (uint16_t)((uint32_t)a>>16);
	if (cx & 0x8000)							// negative?
	{
		r = 0-(((uint32_t)cx<<16)|ax);		// neg cx / neg ax / sbb cx,0
		ax = (uint16_t)r;
		cx = (uint16_t)(r>>16);
		si ^= 0x8000;							// toggle sign of result
	}
	bx = (uint16_t)b;
	di = (uint16_t)(((uint32_t)ax*bx)>>16);	// fraction*fraction: di is low word of result
	r = (uint32_t)cx*bx + di;				// units*fraction, add, adc
	if (si & 0x8000)							// is the result negative?
		r = 0-r;
	return (fixed)r;
}

/* The reference's temp = (unsigned)(int)(hn/(int)(nx>>8)) | ((unsigned long)(unsigned)(int)(hn%(int)(nx>>8))<<16) */
static uint32_t RefIDiv (int32_t hn, int16_t d)
{
	return (uint16_t)(int16_t)(hn/d) | ((uint32_t)(uint16_t)(int16_t)(hn%d)<<16);
}

static long tried, failed;

static void tryf (fixed a, fixed b)
{
	fixed want = RefFixedByFrac (a,b), got = FixedByFrac (a,b);

	tried++;
	if (want != got && failed++ < 10)
		printf ("fixedtest: FixedByFrac(0x%08lx,0x%08lx): the reference's 0x%08lx, the port's 0x%08lx\n",
			(unsigned long)(uint32_t)a, (unsigned long)(uint32_t)b, (unsigned long)(uint32_t)want,
			(unsigned long)(uint32_t)got);
}

static void tryd (int32_t n, int16_t d)
{
	uint32_t want, got;

	if (d == 0 || (n == INT32_MIN && d == -1))
		return;						/* the 8086 faults; neither is reached (mindist bounds the divisor) */
	tried++;
	want = RefIDiv (n,d), got = OO2_IDiv (n,d);
	if (want != got && failed++ < 10)
		printf ("fixedtest: IDiv(%ld,%d): the reference's 0x%08lx, the port's 0x%08lx\n", (long)n, d,
			(unsigned long)want, (unsigned long)got);
}

static const uint32_t edge[] = {
	0, 1, 2, 0x7fff, 0x8000, 0x8001, 0xffff, 0x10000, 0x10001, 0x1ffff, 0x7fffffff, 0x80000000, 0x80000001,
	0xffffffff, 0xfffffffe, 0xffff0000, 0xffff8000, 0x7fff0000, 0x7fffffff, 0x00010000, 0x8000ffff, 0x80010000,
	0x12345678, 0x9abcdef0, 0x5800, 0x5700, 0x400000, 0xffc00000, 0x3fffff, 0xffc00001,
};
#define NEDGE (sizeof edge / sizeof edge[0])

int main (void)
{
	unsigned i, j;
	uint32_t seed = 1, a, b;
	int32_t x;

	for (i = 0; i < NEDGE; i++)
		for (j = 0; j < NEDGE; j++)
		{
			tryf ((fixed)edge[i], (fixed)edge[j]);
			tryd ((int32_t)edge[i], (int16_t)edge[j]);
		}
	for (i = 0; i < 451; i++)
		for (x = -(1l << 22); x < (1l << 22); x += 997)
			tryf (x, oo2_sintable[i]);
	for (i = 0; i < (1u << 25); i++)
	{
		seed = seed * 1103515245u + 12345u;
		a = seed;
		seed = seed * 1103515245u + 12345u;
		a ^= seed >> 16;
		seed = seed * 1103515245u + 12345u;
		b = seed;
		seed = seed * 1103515245u + 12345u;
		b ^= seed >> 16;
		tryf ((fixed)a, (fixed)b);
		tryd ((int32_t)a, (int16_t)b);
		tryd ((int32_t)a >> (b & 31), (int16_t)(b >> 16));
	}
	printf ("fixedtest: %ld inputs, %ld differ\n", tried, failed);
	return failed != 0 || tried == 0;
}
