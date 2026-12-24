/*
 * atan2.c: id's aim in integers. id's six callers (T_Launch, T_SchabbThrow, T_GiftThrow, T_FakeFire,
 * A_StartDeathCam, Died) all do
 *
 *     float angle = atan2 (dy,dx);  if (angle<0) angle = M_PI*2+angle;  iangle = angle/(M_PI*2)*ANGLES;
 *
 * oocc has no floating point. The answer is a step function of the direction, and tools/mkatan.py finds its 360
 * steps exactly and puts a separator for each between the two nearest directions a level can give, so no input
 * lies on one. Here the direction is turned into its quadrant, and the separators it has passed are found by
 * binary search, comparing exact 48-bit cross products. OO2_AtanRef, the float expression, is the reference the
 * test (test/host/atantest.c) compares this with.
 */
#include <stdint.h>
#include "oo2port.h"

void Quit (char *error);		/* id's, in WL_MAIN.C */

#define ATANBOX	0x400000l	/* |dx| and |dy| must be below 64 tiles */

/* a*b for a < 2**23 and b < 2**23, as 48 bits in hi:lo (16 high, 32 low), without a 64-bit type */
static void mul48 (uint32_t a, uint32_t b, uint32_t *hi, uint32_t *lo)
{
	uint32_t al = a & 0xffff, ah = a >> 16, bl = b & 0xffff, bh = b >> 16;
	uint32_t ll = al * bl, mid = al * bh + ah * bl, hh = ah * bh;	/* mid < 2**24: no carry out */
	uint32_t l = ll + (mid << 16);

	*hi = hh + (mid >> 16) + (l < ll);
	*lo = l;
}

/* Is the direction (u,w) past the separator s: s.u*w > s.w*u? */
static int past (const struct oo2_atansep *s, uint32_t u, uint32_t w)
{
	uint32_t h1, l1, h2, l2;

	mul48 (s->u, w, &h1, &l1);
	mul48 (s->w, u, &h2, &l2);
	return h1 > h2 || (h1 == h2 && l1 > l2);
}

int16_t OO2_AtanAngle (int32_t dy, int32_t dx)
{
	const struct oo2_atanquad *q;
	uint32_t u, w;
	int16_t lo, hi, mid;

	if (dx <= -ATANBOX || dx >= ATANBOX || dy <= -ATANBOX || dy >= ATANBOX)
		Quit ("OO2_AtanAngle: out of range");
	if (!dx && !dy)
		return 0;						/* atan2 (0,0) is 0 */
	/* turn (dx,dy) into the quadrant: [0,90) degrees, then [90,180) and so on */
	if (dx > 0 && dy >= 0)
		q = &oo2_atanquads[0], u = dx, w = dy;
	else if (dx <= 0 && dy > 0)
		q = &oo2_atanquads[1], u = dy, w = -dx;
	else if (dx < 0 && dy <= 0)
		q = &oo2_atanquads[2], u = -dx, w = -dy;
	else
		q = &oo2_atanquads[3], u = -dy, w = dx;
	/* the last separator passed: the separators are in order, and a direction passes a prefix of them */
	lo = 0, hi = q->n;					/* separators [0,lo) are passed, [hi,n) are not */
	while (lo < hi)
	{
		mid = (lo + hi) / 2;
		if (past (&q->sep[mid],u,w))
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo ? q->sep[lo-1].value : q->base;
}
