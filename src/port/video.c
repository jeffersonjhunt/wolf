/*
 * video.c: the 3D view's walls, on the host and the card (W6, #15). WL_DRAW's ScalePost hands the post it has built
 * to the platform, as id's asm called the post's compiled scaler: the height is the scaler's that id's directory
 * gives the post's wallheight (WL_SCALE.C's SetupScaling, fullscalefarcall), the texture column the wall page's.
 * The rest of the view's drawing is id's (WL_SCALE.C, WL_DRAW.C) over oo2port.h's OO2_DrawPost and OO2_DrawRun.
 */
#include "WL_DEF.H"

/* id's ScalePost: the scaler is fullscalefarcall[(wallheight & 0xfff8) >> 3], taken to maxscale by a signed
   compare (jle) of four times the index: (wallheight & 0xfff8) >> 1 is at most $7FFC, so it is the index's
   unsigned minimum with maxscale. postsource's high word names the wall page (WL_DRAW.C), its low word the
   texture column's offset in it (a multiple of 64). The Hit routines loaded the page (PM_GetPage). */
void OO2_ScalePost (void)
{
	uint16_t		i = (uint16_t)(wallheight[postx] & 0xfff8u) >> 3;
	const uint8_t	*page = PM_GetPageAddress ((int16_t)(postsource >> 16));

	if (!page)
		OO2_Stop ("ScalePost: a wall page not loaded");
	if ((int16_t)i > maxscale)
		i = (uint16_t)maxscale;
	OO2_DrawPost ((int16_t)postx, postwidth, (uint16_t)fullscalefarcall[i], page + (uint16_t)postsource);
}

void OO2_TextScreen (const unsigned char *text, unsigned n) { (void)text, (void)n; }
