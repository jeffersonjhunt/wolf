/*
 * view.c: the card's 3D view (W6, #15): nothing is drawn yet. W6's third pull request draws it through OOGS's G5
 * (gs/gsr.h), which needs an SDK whose OOGS links beside oodos.lib (comment 9432 on #15, section 7); until then the
 * card's view stays empty, as it was, and id's code runs as on the host. -oocasttest (src/oo2/casttest.c) sets
 * oo2_posthook to be given each post.
 */
#include "WL_DEF.H"

void OO2_ClearView (unsigned ceiling) { (void)ceiling; }
void (*oo2_posthook) (int16_t x, uint16_t w, uint16_t h, const uint8_t *column);

void OO2_DrawPost (int16_t x, uint16_t w, uint16_t h, const uint8_t *column)
{
	if (oo2_posthook)
		oo2_posthook (x, w, h, column);
}
void OO2_DrawRun (int16_t x, uint16_t w, uint16_t h, const uint8_t *page, int16_t top, uint16_t t0, uint16_t t1)
{
	(void)x, (void)w, (void)h, (void)page, (void)top, (void)t0, (void)t1;
}
void OO2_Frame (void) {}
