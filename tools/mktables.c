/*
 * mktables.c: the trig and projection tables, made on the host as id's BuildTables and CalcProjection (WL_MAIN.C)
 * make them, with the same float and double variables and id's widths (int 16 bits, long 32). The card has no
 * floating point (the owner's decision 5 on #6), so the port makes them here, and tools/mktabfile.c puts them in
 * WOLFTAB.BIN, which both builds read (src/port/oo2port.h); the host build's TABLES.BIN is checked against the
 * reference's (make hostunit).
 *
 *   mktables OUT.c
 *
 * After S1's (spikes/raycast/mktables.c).
 */
#include <math.h>
#include <stdio.h>
#include <stdint.h>

#define FINEANGLES   3600
#define ANGLES       360
#define ANGLEQUAD    (ANGLES/4)
#define GLOBAL1      (1L<<16)
#define TILEGLOBAL   GLOBAL1
#define MINDIST      (0x5800L)
#define FOCALLENGTH  (0x5700L)
#define VIEWGLOBAL   0x10000L
#define PI           3.141592657        /* WL_DEF.H's */
#define NPROJ        20                 /* view widths 16 to 320 */

static const float radtoint = (float)FINEANGLES/2/PI;
static int32_t finetangent[FINEANGLES/4];
static int32_t sintable[ANGLES+ANGLES/4+1];  /* id's is ANGLES+ANGLES/4: its loop writes one past the end */

static void BuildTables (void)
{
	int16_t i;
	float angle, anglestep;
	double tang;
	int32_t value;

	for (i = 0; i < FINEANGLES/8; i++)
	{
		tang = tan ((i+0.5)/radtoint);
		finetangent[i] = (int32_t)(tang*TILEGLOBAL);
		finetangent[FINEANGLES/4-1-i] = (int32_t)(1/tang*TILEGLOBAL);
	}
	angle = 0;
	anglestep = PI/2/ANGLEQUAD;
	for (i = 0; i <= ANGLEQUAD; i++)
	{
		value = (int32_t)(GLOBAL1*sin (angle));
		sintable[i] =
		  sintable[i+ANGLES] =
		  sintable[ANGLES/2-i] = value;
		sintable[ANGLES-i] =
		  sintable[ANGLES/2+i] = (int32_t)((uint32_t)value | 0x80000000UL);
		angle += anglestep;
	}
}

static int16_t pixelangle[320];
static int32_t scale, heightnumerator;
static int16_t minheightdiv;

static void CalcProjection (int32_t focal, uint16_t viewwidth)
{
	int16_t i;
	int32_t intang;
	float angle;
	double tang;
	double facedist;
	int16_t halfview;

	facedist = focal+MINDIST;
	halfview = viewwidth/2;
	scale = (int32_t)(halfview*facedist/(VIEWGLOBAL/2));
	heightnumerator = (int32_t)((uint32_t)(TILEGLOBAL*scale)>>6);	/* id's long: scale is positive */
	minheightdiv = (int16_t)(heightnumerator/0x7fff +1);
	for (i = 0; i < halfview; i++)
	{
		tang = (int32_t)((int32_t)i*VIEWGLOBAL/(int32_t)viewwidth)/facedist;
		angle = atan (tang);
		intang = (int32_t)(angle*radtoint);
		pixelangle[halfview-1-i] = (int16_t)intang;
		pixelangle[halfview+i] = (int16_t)-intang;
	}
}

int main (int argc, char **argv)
{
	FILE *f;
	int i, w;
	int32_t sc[NPROJ], hn[NPROJ];
	int16_t md[NPROJ];

	if (argc != 2)
	{
		fprintf (stderr, "usage: mktables OUT.c\n");
		return 2;
	}
	f = fopen (argv[1], "w");
	if (!f)
	{
		perror (argv[1]);
		return 1;
	}
	BuildTables ();
	fprintf (f, "/* Made by tools/mktables.c: id's BuildTables and CalcProjection. Not edited by hand. */\n");
	fprintf (f, "#include \"oo2port.h\"\n\nconst int32_t oo2_finetangent[900] = {\n");
	for (i = 0; i < FINEANGLES/4; i++)
		fprintf (f, "%ldL,%s", (long)finetangent[i], i % 8 == 7 ? "\n" : " ");
	fprintf (f, "};\n\nconst int32_t oo2_sintable[451] = {\n");
	for (i = 0; i < ANGLES+ANGLES/4+1; i++)
		fprintf (f, "(int32_t)0x%08lxUL,%s", (unsigned long)(uint32_t)sintable[i], i % 6 == 5 ? "\n" : " ");
	fprintf (f, "};\n");
	for (w = 0; w < NPROJ; w++)
	{
		uint16_t vw = (w+1)*16;

		CalcProjection (FOCALLENGTH, vw);
		sc[w] = scale, hn[w] = heightnumerator, md[w] = minheightdiv;
		fprintf (f, "\nstatic const int16_t pixelangle%u[%u] = {\n", vw, vw);
		for (i = 0; i < vw; i++)
			fprintf (f, "%d,%s", pixelangle[i], i % 16 == 15 ? "\n" : " ");
		fprintf (f, "};\n");
	}
	fprintf (f, "\nstruct oo2_projection oo2_projections[20] = {\n");
	for (w = 0; w < NPROJ; w++)
		fprintf (f, "\t{ %u, %ldL, %ldL, %d, pixelangle%u },\n", (w+1)*16, (long)sc[w], (long)hn[w], md[w], (w+1)*16);
	fprintf (f, "};\n");
	if (fclose (f) != 0)
	{
		perror (argv[1]);
		return 1;
	}
	return 0;
}
