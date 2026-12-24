/*
 * video.c: the headless video, on the host and the card (the owner's decision 8 on #11): nothing is drawn (the
 * owner's decision 6 on #6). ID_VL, ID_VH, WL_SCALE and the drawing in WL_DRAW keep their interfaces and do nothing;
 * what the logic reads (the renderer's ray cast, DrawScaleds, TransformActor) is id's code and runs. W5 and W6 put
 * OOGS's drawing in its place.
 */
#include "WL_DEF.H"

/* ID_VL.C's */
uint16_t	bufferofs, displayofs, pelpan, screenseg = 0xa000, linewidth, ylookup[MAXSCANLINES], bordercolor;
boolean		screenfaded;

/* ID_VH.C's */
pictabletype	_seg *pictable;
pictabletype	_seg *picmtable;
spritetabletype	_seg *spritetable;
byte		fontcolor, backcolor;
int16_t		fontnumber;
int16_t		px, py;

void VL_Startup (void) {}
void VL_Shutdown (void) {}
void VL_SetVGAPlaneMode (void) {}
void VL_TestPaletteSet (void) {}
void VL_SetPalette (byte far *palette) { (void)palette; }
void VL_SetScreen (int16_t crtc, int16_t pelpan_) { (void)crtc, (void)pelpan_; }
void VL_MungePic (byte far *source, uint16_t width, uint16_t height) { (void)source, (void)width, (void)height; }
void VL_MemToScreen (byte far *source, int16_t width, int16_t height, int16_t x, int16_t y)
{ (void)source, (void)width, (void)height, (void)x, (void)y; }
void VL_ScreenToScreen (uint16_t source, uint16_t dest, int16_t width, int16_t height)
{ (void)source, (void)dest, (void)width, (void)height; }
void VL_Bar (int16_t x, int16_t y, int16_t width, int16_t height, int16_t color)
{ (void)x, (void)y, (void)width, (void)height, (void)color; }
void VL_ColorBorder (int16_t color) { bordercolor = color; }
void VL_FadeIn (int16_t start, int16_t end, byte far *palette, int16_t steps)
{ (void)start, (void)end, (void)palette, (void)steps; screenfaded = false; }
void VL_FadeOut (int16_t start, int16_t end, int16_t red, int16_t green, int16_t blue, int16_t steps)
{ (void)start, (void)end, (void)red, (void)green, (void)blue, (void)steps; screenfaded = true; }
void VL_VGAWriteMode (int16_t x) { (void)x; }
void VL_VGAMapMask (int16_t x) { (void)x; }
void VL_VGAReadMap (int16_t x) { (void)x; }

/* The vertical blank, 70 a second as the reference's VGA: a tic of the clock for each */
void VL_WaitVBL (int16_t vbls)
{
	int16_t i;

	for (i = 0; i < vbls * 10; i++)
		pl_idle ();
}

void VW_UpdateScreen (void) {}
int16_t VW_MarkUpdateBlock (int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{ (void)x1, (void)y1, (void)x2, (void)y2; return 1; }
void VW_MeasurePropString (char far *string, word *width, word *height)
{ *width = (word)(8 * strlen (string)); *height = 10; }
void VWB_DrawPropString (char far *string) { (void)string; }
void VWB_Bar (int16_t x, int16_t y, int16_t width, int16_t height, int16_t color)
{ (void)x, (void)y, (void)width, (void)height, (void)color; }
void VWB_DrawPic (int16_t x, int16_t y, int16_t chunknum) { (void)x, (void)y, (void)chunknum; }
void VWB_DrawTile8 (int16_t x, int16_t y, int16_t tile) { (void)x, (void)y, (void)tile; }
void VWB_Hlin (int16_t x1, int16_t x2, int16_t y, int16_t color) { (void)x1, (void)x2, (void)y, (void)color; }
void VWB_Vlin (int16_t y1, int16_t y2, int16_t x, int16_t color) { (void)y1, (void)y2, (void)x, (void)color; }
void VWB_Plot (int16_t x, int16_t y, int16_t color) { (void)x, (void)y, (void)color; }
void LatchDrawPic (uint16_t x, uint16_t y, uint16_t picnum) { (void)x, (void)y, (void)picnum; }
void LoadLatchMem (void) {}
boolean FizzleFade (uint16_t source, uint16_t dest, uint16_t width, uint16_t height, uint16_t frames, boolean abortable)
{ (void)source, (void)dest, (void)width, (void)height, (void)frames, (void)abortable; return false; }

/* WL_SCALE.C's: the compiled scalers draw */
void SetupScaling (int16_t maxscaleheight) { (void)maxscaleheight; }
void ScaleShape (int16_t xcenter, int16_t shapenum, uint16_t height) { (void)xcenter, (void)shapenum, (void)height; }
void SimpleScaleShape (int16_t xcenter, int16_t shapenum, uint16_t height)
{ (void)xcenter, (void)shapenum, (void)height; }

/* oo2port.h's drawing */
void OO2_ScalePost (void) {}
void OO2_ClearView (unsigned ceiling) { (void)ceiling; }
void OO2_ShowPage (unsigned ofs) { (void)ofs; }
void OO2_TextScreen (const unsigned char *text, unsigned n) { (void)text, (void)n; }
