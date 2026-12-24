/*
 * atantest.c: the port's integer atan2 (src/port/atan2.c) against id's float expression, on the host's libm.
 *
 *   atantest             exit 0 if they agree at every input tried, 1 if not (the first few are printed)
 *   atantest ATAN.TXT    the same against the reference's own answers, "dx dy angle" a line (make atanref)
 *
 * Tried: every direction with |dx|,|dy| <= 1024; the two directions in the box nearest each of the 360 thresholds
 * (tools/mkatan.py's list); for each separator, the directions on either side of it at 2048 widths across the
 * box; the axes and diagonals at every length up to 2**22; and 16M directions from a fixed random sequence over
 * the box. tools/mkatan.py proves the rest: no direction in the box is nearer a threshold than its report says.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define ANGLES 360
#define BOX ((1l << 22) - 1)

int16_t OO2_AtanAngle (int32_t dy, int32_t dx);
struct oo2_atansep { uint32_t u, w; int16_t value; };
struct oo2_atanquad { int16_t base, n; const struct oo2_atansep *sep; };
extern const struct oo2_atanquad oo2_atanquads[4];
extern const int32_t oo2_atannear[720][2];

void Quit (char *error)
{
	fprintf (stderr, "atantest: Quit: %s\n", error);
	exit (1);
}

/* id's (WL_ACT2.C's T_Launch) */
static int16_t ref (int32_t deltay, int32_t deltax)
{
	float angle;
	int16_t iangle;

	angle = atan2 (deltay,deltax);
	if (angle<0)
		angle = M_PI*2+angle;
	iangle = angle/(M_PI*2)*ANGLES;
	return iangle;
}

static long tried, failed;

static void try (int32_t dx, int32_t dy)
{
	int16_t want, got;

	if (dx < -BOX || dx > BOX || dy < -BOX || dy > BOX)
		return;
	tried++;
	want = ref (dy,dx);
	got = OO2_AtanAngle (dy,dx);
	if (want != got && failed++ < 10)
		printf ("atantest: (%ld,%ld): id's %d, the port's %d\n", (long)dx, (long)dy, want, got);
}

static void try8 (int32_t dx, int32_t dy)
{
	try (dx,dy), try (-dx,dy), try (dx,-dy), try (-dx,-dy);
	try (dy,dx), try (-dy,dx), try (dy,-dx), try (-dy,-dx);
}

/* The reference's answers, from its own atan2 (newlib's, in DOSBox-X) */
static int fromfile (const char *path)
{
	FILE *f = fopen (path, "r");
	long dx, dy, n = 0, bad = 0;
	int want, got;

	if (!f)
	{
		perror (path);
		return 1;
	}
	while (fscanf (f, "%ld %ld %d", &dx, &dy, &want) == 3)
	{
		n++;
		got = OO2_AtanAngle ((int32_t)dy, (int32_t)dx);
		if (got != want && bad++ < 10)
			printf ("atantest: (%ld,%ld): the reference's %d, the port's %d\n", dx, dy, want, got);
	}
	fclose (f);
	printf ("atantest: %s: %ld directions, %ld differ\n", path, n, bad);
	return bad != 0 || n == 0;
}

int main (int argc, char **argv)
{
	int32_t x, y, i, j;
	uint32_t seed = 12345;
	int q, n;

	if (argc == 2)
		return fromfile (argv[1]);

	for (x = -1024; x <= 1024; x++)
		for (y = -1024; y <= 1024; y++)
			try (x,y);
	for (i = 0; i < 720; i++)
		for (x = -1; x <= 1; x++)
			for (y = -1; y <= 1; y++)
				try (oo2_atannear[i][0] + x, oo2_atannear[i][1] + y);
	for (q = 0; q < 4; q++)
		for (n = 0; n < oo2_atanquads[q].n; n++)
		{
			const struct oo2_atansep *s = &oo2_atanquads[q].sep[n];

			for (j = 0; j < 2048; j++)
			{
				int64_t u = BOX - j * (BOX / 2048), w = u * (int64_t)s->w / s->u, k;

				for (k = w - 1; k <= w + 2; k++)
				{
					int32_t a = (int32_t)u, b = (int32_t)k;	/* (a,b) in the quadrant; turned back */
					if (q == 0) try (a,b);
					else if (q == 1) try (-b,a);
					else if (q == 2) try (-a,-b);
					else try (b,-a);
				}
			}
		}
	for (i = 1; i <= BOX; i++)
		try8 (i,0), try8 (i,i);
	for (i = 0; i < (1l << 24); i++)
	{
		seed = seed * 1103515245u + 12345u;
		x = (int32_t)(seed >> 9) - (1l << 22);
		seed = seed * 1103515245u + 12345u;
		y = (int32_t)(seed >> 9) - (1l << 22);
		try (x,y);
	}
	printf ("atantest: %ld directions, %ld differ\n", tried, failed);
	return failed != 0 || tried == 0;
}
