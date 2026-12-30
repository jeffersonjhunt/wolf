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

/* -ooview N [S] (W6's fourth pull request, the owner's decision 6 on W6's plan): view size N from frame S of each
   golden demo, the frame after its step S (0, the default: from its first). Each build's golden hooks call
   OO2_ViewAt after step S's line, so the size changes between two frames, never inside one: ThreeDRefresh has
   taken screenofs off bufferofs. It changes as id's menu changes it (CP_ChangeView's NewViewSize, then the border
   DrawPlayScreen draws on each page; none at 20, past the menu's 19, where id's border would be drawn off the
   screen). At sizes other than the demo's own the game isn't id's (shootdelta and the
   view's width are the logic's), so such a run is held to the other build, never to the goldens (make demoview). */
unsigned oo2_views, oo2_viewsize[OO2_VIEWS], oo2_viewstep[OO2_VIEWS];
static int	startsize;	/* the size the run started at, before the first demo's changes */

void OO2_ViewAt (unsigned step)
{
	unsigned	i, p, ofs;

	if (oo2_views && !startsize)
		startsize = viewsize;
	for (i = 0; i < oo2_views; i++)
		if (oo2_viewstep[i] == step)
		{
			NewViewSize ((int)oo2_viewsize[i]);
			if (viewsize > 19)	/* id's menu stops at 19: at 20 DrawPlayBorder's edges are at x and y -1, off the screen */
				continue;
			ofs = bufferofs;
			for (p = 0; p < 3; p++)
			{
				bufferofs = screenloc[p];
				DrawPlayBorder ();
			}
			bufferofs = ofs;
		}
}

/* A demo's end (review F1 on the fourth pull request): the size back to the run's, so the next demo starts as the
   first did (its DrawPlayScreen at that size) and "from frame S of each demo" holds for every demo */
void OO2_ViewEnd (void)
{
	if (oo2_views && startsize && viewsize != startsize)
		NewViewSize (startsize);
}

static int number (const char *s, unsigned long *v)
{
	char	*end;

	if (*s < '0' || *s > '9')
		return 0;
	*v = strtoul (s, &end, 10);
	return !*end;
}

/* argv[0] is an option: 0 if it isn't -ooview; else the words it takes, 2 or 3, or -1 if they are wrong */
int OO2_ViewOption (int argc, char **argv)
{
	unsigned long	n, s = 0;

	if (strcmp (argv[0], "-ooview"))
		return 0;
	if (argc < 2 || !number (argv[1], &n) || n < 4 || n > 20 || oo2_views == OO2_VIEWS)
		return -1;
	if (argc > 2 && number (argv[2], &s) && s > 65535ul)
		return -1;
	oo2_viewsize[oo2_views] = (unsigned)n;
	oo2_viewstep[oo2_views++] = (unsigned)s;
	return argc > 2 && number (argv[2], &s) ? 3 : 2;
}
