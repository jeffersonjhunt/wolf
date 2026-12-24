/*
 * oo2port.h: the port's replacements for id's assembly and the machine, as id's changed files call them. Included
 * by borland.h, so before id's own headers: plain C types only. Each is marked OO-2 where id's code calls it.
 */
#ifndef OO2PORT_H
#define OO2PORT_H

#include <stdint.h>

/* The 8086's IDIV of a 32-bit number by a 16-bit one (src/port/fixed.c): DX:AX, the remainder in the high word
   and the quotient in the low, as id's inline asm left them */
uint32_t OO2_IDiv (int32_t num, int16_t div);

/* CAL_HuffExpand's decoder (src/port/huff.c): length bytes from source into dest, by id's Huffman tree, its 255
   nodes as pairs of 16-bit words (bit0, bit1): 0-255 a byte, 256 up the node 256 less */
void OO2_HuffExpand (const unsigned char *source, unsigned char *dest, int32_t length, const uint16_t *nodes);

/* The text screen id leaves on the way out: n bytes of characters and attributes, 80x25 */
void OO2_TextScreen (const unsigned char *text, unsigned n);

/* The golden checksums (reference/oo2ref_golden.c), by the platform's hooks: the demo's start, each step, its end,
   and after the last demo */
void OO2_GoldenBegin (int demonumber);
void OO2_GoldenStep (void);
void OO2_GoldenEnd (void);
void OO2_GoldenClose (void);

/* id's main, which the platform's calls */
void OO2_Main (void);

/* The clock (src/host/id_sd.c): id's busy waits call pl_idle (); on the host it runs one timer interrupt,
   sd_tick (), 700 a second, so time moves only while id's code waits */
void pl_idle (void);
void sd_tick (void);

/* The platform's seed for US_InitRndT (TRUE): DOS's clock was id's; the host's is 0, so no run takes the time */
unsigned OO2_RandomSeed (void);

/* The tables id's BuildTables and CalcProjection made with float and double, made on the host by
   tools/mktables.c into build/gen/tables.c: sintable with the one entry past its end that BuildTables writes,
   and CalcProjection's results for every view width SetViewSize can be given (16 to 320, by 16) */
extern const int32_t oo2_finetangent[900];
extern const int32_t oo2_sintable[451];
struct oo2_projection
{
	uint16_t viewwidth;
	int32_t scale, heightnumerator;
	int16_t minheightdiv;
	const int16_t *pixelangle;
};
extern const struct oo2_projection oo2_projections[20];

/* id's aim, atan2 through floats (T_Launch and the others), in integers: the answer in ANGLES (0-359) for the
   direction (dx,dy), |dx| and |dy| below 2**22. src/port/atan2.c; its table is made by tools/mkatan.py. */
int16_t OO2_AtanAngle (int32_t dy, int32_t dx);
struct oo2_atansep
{
	uint32_t u, w;				/* the separator's direction, turned into the quadrant */
	int16_t value;				/* the answer from it on */
};
struct oo2_atanquad
{
	int16_t base, n;			/* the answer on the quadrant's first axis, and the separators in it */
	const struct oo2_atansep *sep;
};
extern const struct oo2_atanquad oo2_atanquads[4];

/* The VGA's memory at an offset in segment A000h, which id's code reads and writes directly (CA_CacheScreen, the
   debug keys' PicturePause), in place of MK_FP (0xa000, offset): the platform's. The headless builds have none,
   and stop if it is reached (src/port/borland.c); W5 puts OOGS in its place. */
void *OO2_VGAMemory (unsigned offset);

/* The drawing, which is the platform's (src/host: nothing, in W1) */
void OO2_ScalePost (void);                 /* WL_DRAW's ScalePost: postx, postwidth, postsource, wallheight */
void OO2_ClearView (unsigned ceiling);     /* WL_DRAW's VGAClearScreen */
void OO2_ShowPage (unsigned displayofs);   /* the CRTC's start address */

#endif
