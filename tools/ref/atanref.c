/*
 * atanref.c: id's aim, its float atan2 expression (WL_ACT2.C's T_Launch), as the reference computes it: gcc-ia16
 * and newlib's soft-float atan2, in DOSBox-X. For the port's integer atan2 to be checked against (make atanref).
 *
 *   ATANREF < NEAR.TXT > ATAN.TXT     each input line "dx dy", each output line "dx dy angle"
 *
 * NEAR.TXT is the directions in the box nearest each of id's 360 thresholds (tools/mkatan.py's list).
 */
#include <math.h>
#include <stdio.h>

#define ANGLES 360

int main (void)
{
	long	deltax, deltay;
	float	angle;
	int		iangle;

	while (scanf ("%ld %ld", &deltax, &deltay) == 2)
	{
		angle = atan2 (deltay,deltax);
		if (angle<0)
			angle = M_PI*2+angle;
		iangle = angle/(M_PI*2)*ANGLES;
		printf ("%ld %ld %d\n", deltax, deltay, iangle);
	}
	return 0;
}
