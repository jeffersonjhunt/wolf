/*
 * video.c: the 3D view's drawing, headless until W6, on the host and the card. WL_SCALE and the drawing in WL_DRAW
 * keep their interfaces and do nothing; what the logic reads (the renderer's ray cast, DrawScaleds, TransformActor)
 * is id's code and runs. The 2D, the pages and the palette are W5's: ID_VH.C and src/port/id_vl.c.
 */
#include "WL_DEF.H"

/* WL_SCALE.C's: the compiled scalers draw */
void SetupScaling (int16_t maxscaleheight) { (void)maxscaleheight; }
void ScaleShape (int16_t xcenter, int16_t shapenum, uint16_t height) { (void)xcenter, (void)shapenum, (void)height; }
void SimpleScaleShape (int16_t xcenter, int16_t shapenum, uint16_t height)
{ (void)xcenter, (void)shapenum, (void)height; }

/* oo2port.h's drawing of the view */
void OO2_ScalePost (void) {}
void OO2_ClearView (unsigned ceiling) { (void)ceiling; }
void OO2_TextScreen (const unsigned char *text, unsigned n) { (void)text, (void)n; }
