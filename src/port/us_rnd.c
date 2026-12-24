/*
 * us_rnd.c: ID_US_A.ASM's random numbers, in C: US_InitRndT and US_RndT, over id's own table (taken from the
 * assembly at build time by tools/mkrndtable.py; test/host's rndtest checks it against the reference's).
 */
#include "WL_DEF.H"

extern const unsigned char oo2_rndtable[256];

/* id's rndindex was a 16-bit word; the golden checksums (reference/oo2ref_golden.c) read it as unsigned */
unsigned rndindex;

/* If randomize is false, the counter is set to 0 (a demo); if true, the platform's seed, as DOS's clock was */
void US_InitRndT (boolean randomize)
{
	rndindex = randomize ? (OO2_RandomSeed () & 0xff) : 0;
}

/* The next of the table's numbers, 0-255 */
int16_t US_RndT (void)
{
	rndindex = (rndindex + 1) & 0xff;
	return oo2_rndtable[rndindex];
}
