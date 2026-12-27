/*
 * fixed.c: the arithmetic in WL_DRAW.C's inline asm, in C (docs/host.md, section 2). S1's FixedByFrac
 * (spikes/raycast/ray.c) and the 8086's IDIV, as the reference patch writes them (reference/oo2ref.patch);
 * test/host/fixedtest.c compares them with the reference's C.
 *
 * Only unsigned 32-bit arithmetic, so the result is the same at any int width and nothing depends on how C
 * shifts or overflows a signed number.
 *
 * On the card both are in 65816 assembly (src/oo2/cast816.s, W6, #15), and these are their C references, named
 * FixedByFracC and OO2_IDivC, which -oocasttest compares them with; the assembly's divide hands this one the cases
 * it doesn't take. The host runs these.
 */
#include <stdint.h>

#ifdef __OOCC__
#define FixedByFrac FixedByFracC
#define OO2_IDiv OO2_IDivC
#endif

typedef int32_t fixed;			/* WL_DEF.H's: id's long */
void Quit (char *error);		/* id's, in WL_MAIN.C */

/*
 * FixedByFrac: a 16.16 two's complement number times a fraction given as sign and magnitude (bit 31 the sign, the
 * low word the fraction; sintable's form). The 8086 multiplies the magnitude, hi*f + (lo*f >> 16) modulo 2^32,
 * and negates the result if the signs differ: so a negative product truncates toward zero. Bits 16-30 of b are
 * ignored, so a sine of exactly 1.0 (65,536) multiplies by 0, as in id's game.
 */
fixed FixedByFrac (fixed a, fixed b)
{
	uint16_t frac = (uint16_t)(uint32_t)b;
	uint16_t sign = (uint16_t)((uint32_t)b >> 16) & 0x8000u;
	uint32_t mag, r;

	if (a < 0)
	{
		mag = (uint32_t)0 - (uint32_t)a;
		sign ^= 0x8000u;
	}
	else
		mag = (uint32_t)a;
	r = (uint32_t)(uint16_t)(mag >> 16) * frac + (((uint32_t)(uint16_t)mag * frac) >> 16);
	if (sign)
		r = (uint32_t)0 - r;
	return (fixed)r;
}

/*
 * IDIV: DX:AX divided by a signed 16-bit word, quotient to AX and remainder to DX, both truncated toward zero, as
 * C's / and % are. id's callers keep the quotient within 16 bits (mindist bounds the divisor); the 8086 would
 * fault otherwise, and this keeps the low 16 bits.
 */
uint32_t OO2_IDiv (int32_t num, int16_t div)
{
	int32_t q, r;

	if (div == 0)
		Quit ("OO2_IDiv: divide by zero");
	if (num == INT32_MIN && div == -1)
		q = num, r = 0;                         /* the 8086 faults; C's would be undefined */
	else
		q = num / div, r = num % div;
	return (((uint32_t)r & 0xffffu) << 16) | ((uint32_t)q & 0xffffu);
}
