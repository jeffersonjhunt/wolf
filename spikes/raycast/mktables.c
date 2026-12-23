/* S1: the ray cast's tables, made on the host as id's BuildTables and CalcProjection (WL_MAIN.C) make them, with
 * the same float and double variables. oocc has no floating point, so the card can't make them itself.
 *
 *   mktables OUT.c      writes finetangent, sintable, and pixelangle and heightnumerator for viewwidth 320, 256,
 *                       240 (id's default view size, 15) and 160 (SetViewSize's widths are multiples of 16)
 *
 * id's game made these with Borland C's x87 code, which keeps 80-bit intermediates; this host's double may round
 * differently in the last place. Whether any entry differs from the DOS game's is for W1 to check (README). */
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
#define NPROJ        4                  /* ray.h's */
#define PI           3.141592657        /* WL_DEF.H's, not M_PI */

static const float radtoint = (float)FINEANGLES/2/PI;

static int32_t finetangent[FINEANGLES/4];
static int32_t sintable[ANGLES+ANGLES/4+1];  /* id's is ANGLES+ANGLES/4: its loop writes one past the end */

static void BuildTables(void)
{
    int i;
    float angle, anglestep;
    double tang;
    int32_t value;

    for (i = 0; i < FINEANGLES/8; i++) {
        tang = tan((i+0.5)/radtoint);
        finetangent[i] = (int32_t)(tang*TILEGLOBAL);
        finetangent[FINEANGLES/4-1-i] = (int32_t)(1/tang*TILEGLOBAL);
    }

    angle = 0;
    anglestep = PI/2/ANGLEQUAD;
    for (i = 0; i <= ANGLEQUAD; i++) {
        value = (int32_t)(GLOBAL1*sin(angle));
        sintable[i] =
          sintable[i+ANGLES] =
          sintable[ANGLES/2-i] = value;
        sintable[ANGLES-i] =
          sintable[ANGLES/2+i] = (int32_t)((uint32_t)value | 0x80000000UL);
        angle += anglestep;
    }
}

static int16_t pixelangle[320];
static int32_t heightnumerator, scale;

static void CalcProjection(long focal, unsigned viewwidth)
{
    int i;
    int32_t intang;
    float angle;
    double tang;
    double facedist;
    int halfview;

    facedist = focal+MINDIST;
    halfview = viewwidth/2;
    scale = (int32_t)(halfview*facedist/(VIEWGLOBAL/2));
    heightnumerator = (TILEGLOBAL*scale)>>6;
    for (i = 0; i < halfview; i++) {
        tang = (int32_t)i*VIEWGLOBAL/(int32_t)viewwidth/facedist;
        angle = atan(tang);
        intang = (int32_t)(angle*radtoint);
        pixelangle[halfview-1-i] = (int16_t)intang;
        pixelangle[halfview+i] = (int16_t)-intang;
    }
}

static const unsigned widths[NPROJ] = { 320, 256, 240, 160 };

int main(int argc, char **argv)
{
    FILE *f;
    int i, w;
    int32_t hn[NPROJ];

    if (argc != 2) {
        fprintf(stderr, "usage: mktables OUT.c\n");
        return 2;
    }
    f = fopen(argv[1], "w");
    if (!f) {
        perror(argv[1]);
        return 1;
    }
    BuildTables();
    fprintf(f, "/* Made by mktables.c: id's BuildTables and CalcProjection. Not edited by hand. */\n");
    fprintf(f, "#include \"ray.h\"\n\nconst w32 finetangent[FINEANGLES/4] = {\n");
    for (i = 0; i < FINEANGLES/4; i++)
        fprintf(f, "%ldL,%s", (long)finetangent[i], i % 8 == 7 ? "\n" : " ");
    fprintf(f, "};\n\nconst fixed sintable[ANGLES+ANGLES/4] = {\n");
    for (i = 0; i < ANGLES+ANGLES/4; i++)
        fprintf(f, "(w32)0x%08lxUL,%s", (unsigned long)(uint32_t)sintable[i], i % 6 == 5 ? "\n" : " ");
    fprintf(f, "};\n");
    for (w = 0; w < NPROJ; w++) {
        CalcProjection(FOCALLENGTH, widths[w]);
        hn[w] = heightnumerator;
        fprintf(f, "\nstatic const w16 pixelangle%u[%u] = {\n", widths[w], widths[w]);
        for (i = 0; i < (int)widths[w]; i++)
            fprintf(f, "%d,%s", pixelangle[i], i % 16 == 15 ? "\n" : " ");
        fprintf(f, "};\n");
    }
    fprintf(f, "\nconst struct projection projections[NPROJ] = {\n");
    for (w = 0; w < NPROJ; w++)
        fprintf(f, "    { %u, %ldL, pixelangle%u },\n", widths[w], (long)hn[w], widths[w]);
    fprintf(f, "};\n");
    if (fclose(f) != 0) {
        perror(argv[1]);
        return 1;
    }
    return 0;
}
