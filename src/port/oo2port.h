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
#ifdef __OOCC__
/* On the card OO2_IDiv, FixedByFrac and id's CalcHeight are 65816 assembly (src/oo2/cast816.s, W6, #15); their C
   references, which -oocasttest compares them with, are these: src/port/fixed.c's and WL_DRAW.C's */
uint32_t OO2_IDivC (int32_t num, int16_t div);
int32_t FixedByFracC (int32_t a, int32_t b);
int CalcHeightC (void);
int CalcHeight (void);
#endif

/* CAL_HuffExpand's decoder (src/port/huff.c): length bytes from source into dest, by id's Huffman tree, its 255
   nodes as pairs of 16-bit words (bit0, bit1): 0-255 a byte, 256 up the node 256 less */
void OO2_HuffExpand (const unsigned char *source, unsigned char *dest, int32_t length, const uint16_t *nodes);
/* The same, but it stops when the source's held bytes run out too, and returns the bytes it put out */
int32_t OO2_HuffExpandHeld (const unsigned char *source, uint32_t held, unsigned char *dest, int32_t length,
		const uint16_t *nodes);

/* The card reads VGAGRAPH's chunks as tools/mkvgaexp.py expanded them at build time (VGAXHEAD and VGAXGRPH in the
   bundle), straight into their blocks, with no Huffman (S3's decision on #11). The host keeps id's Huffman over
   VGAGRAPH, which is the check of that tool: the sums of the two builds are compared (make test). */
#ifndef OO2_HOST
#define OO2_RAWGRAPHICS
#endif

/* The text screen id leaves on the way out: n bytes of characters and attributes, 80x25 */
void OO2_TextScreen (const unsigned char *text, unsigned n);

/* id's big transfers: CA_FarRead and CA_FarWrite (and through them the pages, the chunks, the maps and the saves),
   _dos_write, and the tables' file. length bytes, 0 to 65,535, into or out of one block within a bank, in one
   call. On the card they are OODOS's fs_read and fs_write themselves, with their unsigned count, not POSIX's read
   and write, whose int answer makes a transfer of more than 32,767 bytes look like a failure (review finding P1
   on #11). FS_READ moves the sectors by DMA from end to end: from the SD card into the kernel's sector cache on
   channel 0, and from the cache into the buffer on channel 3. The CPU copies none of them (the owner's "Big
   reads", 2026-12-24, on #11). On the host they are read and write, for the same answers. They return the bytes
   moved, or -1 on an error. Fewer than length means the end of the file, or a full disk. */
int32_t OO2_FileRead (int handle, void *dest, uint16_t length);
int32_t OO2_FileWrite (int handle, const void *source, uint16_t length);

/* The golden checksums (reference/oo2ref_golden.c), by the platform's hooks: the demo's start, each step, its end,
   and after the last demo */
void OO2_GoldenBegin (int demonumber);
void OO2_GoldenStep (void);
void OO2_GoldenEnd (void);
void OO2_GoldenClose (void);

/* The demos (W4, #13): how many of id's four demos WL_MAIN.C's golden block plays, in id's order, before the end.
   On the host 4, or N with -oodemos N; on the card 0 (the block doesn't run, and id's attract loop is as it was),
   or N with -oodemos N. On the card OO2_GoldenClose ends the program (OO2_Finish). */
extern int oo2_demos;
extern int oo2_dumpdemo, oo2_dumpstep;	/* the card's -oodump D S (src/oo2/demos.c), or -1 */
/* PlayLoop's, just before ThreeDRefresh: the step's logic is done (the card times the step's parts with it;
   nothing on the host, or without -oodemos) */
void OO2_Phase (void);
/* The card's golden line, "D S CRC" or "D end S playstate P" (reference/oo2ref_golden.c, built with OO2_GOLDBUF):
   printed on COM1 as "wolf: golden ...". The record its checksum covers is oo2ref_goldbuf's oo2ref_goldlen bytes:
   the actors' and doors' counts (16 bits each), then the fields, as GOLDEN.BIN's record. */
void OO2_GoldenLine (const char *line);
/* The card's, in writestep between gathering a step's fields and their CRC, so the two are timed apart */
void OO2_GoldenGathered (void);
extern unsigned char *oo2ref_goldbuf;
extern unsigned oo2ref_goldlen;

/* id's main, which the platform's calls */
void OO2_Main (void);

/* The platform's, called by id's main once InitGame is done: on the card it prints OO2_Ready's line and stops there
   (W2), and the host does the same with -ooready (src/host/main.c, src/oo2/main.c). OO2_Ready prints what id's
   start-up read and made (src/port/ready.c), the same line on both builds. */
void OO2_Started (void);
void OO2_Ready (void);

/* The platform's end once the port's runs are done (OO2_Started's, and the level mode's after its tic): id's
   managers shut down, then the program's normal end, which on the card reports the stack */
void OO2_Finish (void);

/* The data sums (src/port/sums.c), which OO2_Started runs after the ready line when the program is given -oosums:
   a CRC-32 of each VSWAP chunk, map, graphics chunk and audio chunk, and of the settings, each read through id's
   own calls, one line each, which make test compares between the two builds (tools/sumcheck.py) */
void OO2_Sums (void);

/* zlib's CRC-32, by a table in 16-bit halves (src/port/crc.c), for the sums, the level's state and the demos'
   checksums */
struct oo2_crc
{
	uint16_t	lo, hi;			/* the CRC so far, inverted */
};
void OO2_CrcStart (struct oo2_crc *c);
void OO2_CrcBytes (struct oo2_crc *c, const void *p, uint16_t n);
uint32_t OO2_CrcEnd (const struct oo2_crc *c);
uint32_t OO2_CrcOf (const void *p, uint16_t n);
#ifdef __OOCC__
/* On the card, OO2_CrcOf is src/oo2/crc816.s's assembly, and this is crc.c's C, its reference (src/oo2/crctest.c) */
uint32_t OO2_CrcOfC (const void *p, uint16_t n);
/* The card's -oocrctest: the two compared (src/oo2/crctest.c); 0 if they always agree */
int OO2_CrcTest (void);
#endif

/* WL_DR_A.ASM's AsmRefresh, which is OO2_CastRays (0, viewwidth): the ray cast over columns first to end - 1, id's
   Hit routines called for each (src/port/raycast.c) */
void OO2_CastRays (uint16_t first, uint16_t end);
#ifdef __OOCC__
/* On the card, OO2_CastRays is src/oo2/cast816.s's assembly, and this is raycast.c's C, its reference
   (src/oo2/casttest.c) */
void OO2_CastRaysC (uint16_t first, uint16_t end);
/* The routes the card's C reference takes, counted (raycast.c): each kind of hit in each quadrant (QUAD: xtilestep
   > 0 times 2, plus ytilestep > 0), a door passed because its half step leaves the tile or because it is open past
   the point, a push wall passed, and the angle's two wraps */
enum
{
	OO2_ROUTE_VWALL = 0, OO2_ROUTE_HWALL = 4, OO2_ROUTE_VDOOR = 8, OO2_ROUTE_HDOOR = 12, OO2_ROUTE_VPWALL = 16,
	OO2_ROUTE_HPWALL = 20, OO2_ROUTE_VDOOROUT = 24, OO2_ROUTE_VDOOROPEN, OO2_ROUTE_HDOOROUT, OO2_ROUTE_HDOOROPEN,
	OO2_ROUTE_VPWALLPASS, OO2_ROUTE_HPWALLPASS, OO2_ROUTE_WRAPNEG, OO2_ROUTE_WRAP360, OO2_ROUTES
};
extern unsigned long oo2_castroutes[OO2_ROUTES];
/* The card's -oocasttest N: the two compared over N of S1's random views (1 to 1,000) and the push wall's fixed
   views (src/oo2/casttest.c); 0 if they always agree */
int OO2_CastTest (uint16_t nrandom);
/* Its sections for DrawScaleds's steps and ThreeDRefresh's clear (src/oo2/drawtest.c): before the views, after the
   C's cast of each, then the check (0 if they always agree) and the record */
void OO2_DrawTestArith (void);
void OO2_DrawTestView (uint16_t view);
int OO2_DrawTestCheck (void);
void OO2_DrawTestReport (void);
/* The card's 3D view's posts, to the cast's test as OO2_DrawPost is given them, while it is set (src/oo2/view.c) */
extern void (*oo2_posthook) (int16_t x, uint16_t w, uint16_t h, const uint8_t *column);
#endif

/* The level mode (W3, #12; src/port/level.c). The platform's main gives OO2_LevelOption what follows "-oolevel" on
   the command line: "E M" (the episode, 0 to 5, and the map in it, 0 to 9) or "all". It returns how many of those
   arguments it took, or 0 if they are neither. Then OO2_Started calls OO2_Level, which starts a game as the menu
   does and runs id's GameLoop; it ends by OO2_Finish. id's GameLoop calls OO2_Loaded once the level is set up, and
   PlayLoop calls OO2_Tic after each tic: each prints the level's state as CRC lines, and does nothing without
   -oolevel. */
extern int oo2_level;			/* the map asked for, 0 to 59, or -1: no -oolevel */
int OO2_LevelOption (int argc, char **argv);
void OO2_Level (void);
void OO2_Loaded (void);
void OO2_Tic (void);

/* The size a memory manager block was asked for, by its owner (src/port/id_mm.c): a memptr *, which is void ** */
uint32_t OO2_BlockSize (void **baseptr);

/* The blocks of OO2_BANKSLOTS pages the page manager has taken from the platform (src/port/id_pm.c): on the card,
   OODOS's memory runs */
extern uint16_t oo2_pagebanks;

/* Where id's settings file is kept, as a prefix to its name (WL_MAIN.C's configname): on the card
   SYSTEM:/Data/WOLF3D/, outside the bundle (spec.md, "Saves and settings"), which the card's main makes; on the
   host the current folder. The saves follow in W10. */
#ifdef OO2_HOST
#define OO2_SETTINGS ""
#else
#define OO2_SETTINGS "SYSTEM:/Data/WOLF3D/"
#endif

/* A block of OO2_PAGEPAD bytes and then OO2_BANKSLOTS 4 KB slots from a bank's start, for the page manager to cut
   into pages (src/port/id_pm.c): the platform's (on the card OODOS's mem_alloc). NULL if there is none. 15, not 16:
   the 16th would end at the bank's end, where a pointer one past it wraps; and a block asks for no more than it
   uses (review finding Q6 on #11). The pad (W6, #15: review F1 on its first pull request, the owner's decision 5 on
   its plan): a sprite's column starts at id's corrected top, up to 63 bytes before its page, and OOGS's G5 draws
   no column that leaves its bank, so no page starts within OO2_PAGEPAD bytes of one. */
#define OO2_BANKSLOTS	15
#define OO2_PAGEPAD		64
void *OO2_AllocBank (void);

/* The clock (src/port/id_sd.c): id's busy waits call pl_idle (); on both builds it runs one timer interrupt,
   sd_tick (), 700 a second, so time moves only while id's code waits */
void pl_idle (void);
void sd_tick (void);
/* Called once by pl_idle, then cleared, when the clock has reached a demo step's tics (lasttimecount + DEMOTICS):
   the end of PollControls' wait, for the card's demo timing (src/oo2/demos.c). NULL on the host. */
extern void (*oo2_polled) (void);

/* The platform's seed for US_InitRndT (TRUE): DOS's clock was id's; the host's is 0, so no run takes the time */
unsigned OO2_RandomSeed (void);

/* The tables id's BuildTables and CalcProjection made with float and double, made on the host by
   tools/mktables.c (and the atan2's by tools/mkatan.py), and put in WOLFTAB.BIN by tools/mktabfile.c, which both
   builds read at start, off the data bank (the owner's decision 2 on #11): finetangent, sintable with the one
   entry past its end that BuildTables writes, and CalcProjection's results for every view width SetViewSize
   can be given (16 to 320, by 16). OO2_LoadTables reads the file into a block (src/port/tables.c), points
   finetangent and sintable into it, and fills oo2_projections and oo2_atanquads; the unit tests and
   mktabfile link the generated C (build/host/gen/tables.c and atan.c) instead. */
void OO2_LoadTables (int32_t **finetangent, int32_t **sintable);
struct oo2_projection
{
	uint16_t viewwidth;
	int32_t scale, heightnumerator;
	int16_t minheightdiv;
	const int16_t *pixelangle;
};
extern struct oo2_projection oo2_projections[20];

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
extern struct oo2_atanquad oo2_atanquads[4];

/* The VGA's memory at an offset in segment A000h, which id's code reads and writes directly (the debug keys'
   PicturePause), in place of MK_FP (0xa000, offset): the platform's. Nothing has it: it stops if it is reached
   (src/port/borland.c), as no screen may silently come out black (S1's note on #14). CA_CacheScreen draws through
   VL_MemToScreen (W5). */
void *OO2_VGAMemory (unsigned offset);

/* The screen (W5, #14; the owner's decisions 2 to 4 on its plan): id's three pages and its latches are four
   surfaces of the platform's, a byte a pixel in rows OO2_PITCH bytes apart. Surfaces 0 to 2 are id's pages, each
   OO2_PITCH by OO2_PAGEROWS with id's 200 rows at its top, shown centred; OO2_LATCH is the latches', OO2_PITCH by
   OO2_LATCHROWS. src/port/id_vl.c turns id's planar offsets into them. On the card they are OOGS's surfaces
   (src/oo2/screen.c), on the host memory (src/host/screen.c). Rectangles lie inside their surfaces. */
#define OO2_PITCH		320
#define OO2_PAGEROWS	240
#define OO2_LATCH		3
#define OO2_LATCHROWS	200
void OO2_ScreenStart (void);				/* the mode, the four surfaces cleared to entry 0, page 0 shown */
uint8_t *OO2_Pixels (unsigned s);			/* surface s's first pixel, for the CPU, until any call below */
void OO2_Upload (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *src);	/* packed rows */
void OO2_Fill (unsigned s, unsigned x, unsigned y, unsigned w, unsigned h, unsigned colour);
void OO2_Copy (unsigned from, unsigned sx, unsigned sy, unsigned to, unsigned dx, unsigned dy, unsigned w,
		unsigned h);
void OO2_Show (unsigned s, unsigned row);	/* page s from row, its 200 rows centred, from the next blank, waited for */
void OO2_Palette (const uint16_t *rgb);		/* the 256 entries, as $0RGB words */
void OO2_Fade (const uint16_t *from, const uint16_t *to, unsigned level);	/* 256 entries, level 0 (from) to 256 */
void OO2_Border (unsigned entry);
/* -ooshot's screen i, kept: the page shown (64,000 indexes) and id's palette as set (768 bytes, 6 bits each). The
   host writes them to SHOTi.BIN in its folder; the card says "wolf: shot I" and holds the screen for oo2-test. */
void OO2_Shot (unsigned i, const uint8_t *page, const uint8_t *palette);

/* src/port/id_vl.c's, for ID_VH.C's text and fizzle, and the platforms' mains: pixel (x, y) from id's offset ofs,
   for the CPU (valid until the next platform call but OO2_Pixels); -ooscreens N, -ooshot I..., -ookey I K and
   -oohelp (argv[0] the option: the arguments taken, or 0), and whether a shot or key asked for can't come; and
   VL_FadeIn's end */
uint8_t *OO2_ScreenPixel (uint16_t ofs, uint16_t x, uint16_t y);
extern int oo2_screens, oo2_help;
int OO2_ScreenOption (int argc, char **argv);
int OO2_ScreenOptionsBad (void);
void OO2_ScreenShown (void);
void OO2_SignonShown (void);			/* FinishSignon's wait: the sign-on, screen 0 */
/* -ookey's key, pressed for the next IN_CheckAck (src/port/input.c); SIGNON.OBJ's picture from the bundle's
   SIGNON.BIN, and its block let go; and peekb's read of the VGA's memory (src/port/id_vl.c) */
void OO2_PressKey (unsigned scan);
void OO2_ScreenTimeFrom (void);			/* a screen's draw time from here, when no fade-out comes before it */
uint8_t *OO2_Signon (void);
void OO2_SignonFree (void);
uint8_t OO2_VGAPeek (uint16_t ofs);

/* A stop the platform's test sees at once: the reason and "wolf: FAIL" are printed first, then id's Quit (why).
   A second stop, from inside Quit's shutdown, exits at once (review V4 and V5 on #14; Quit can hang when it is
   called early on the card, #54). Each platform's main has it. */
void OO2_Stop (const char *why);

#ifdef OO2_HOST
/* The host's: a picture or the tile8 chunk, Huffman-decoded from VGAGRAPH by id's planes, put in rows, as
   tools/mkvgaexp.py stores them for the card (src/host/screen.c; the owner's decision 5) */
void OO2_DeplaneChunk (int chunk);
#endif

/* The 3D view (W6, #15: the owner's decisions on its plan, comment 9432). id's WL_SCALE.C makes no code: its
   SetupScaling keeps id's directory, each index's height in fullscalefarcall (id's step by three above half the
   view included), and ScaleShape and SimpleScaleShape stay id's, with ScaleLine's segments drawn as runs.
   src/port/video.c's OO2_ScalePost turns WL_DRAW's post into OO2_DrawPost. The platform draws into the view of the
   page bufferofs names (ThreeDRefresh has added screenofs), viewwidth by viewheight, by id's compiled scalers' rule,
   which is OOGS's G5 (gs/gsr.h): a post of height h (even) has its top at row (viewheight - h) / 2, texel t fills
   its rows t*h/64 to (t+1)*h/64 - 1, and only the view's rows and columns are written. On the host, C
   (src/host/view.c); on the card G5 (src/oo2/view.c, W6's third pull request): a frame's posts in one gsr_cols,
   its sprites' runs and then the weapon's in gsr_runs, drawn in id's order. */
void OO2_ScalePost (void);                 /* WL_DRAW's ScalePost: postx, postwidth, postsource, wallheight */
void OO2_ClearView (unsigned ceiling);     /* WL_DRAW's VGAClearScreen: id's two halves, ceiling and floor */
/* w columns from view column x, each texture column column (64 texels) at height h */
void OO2_DrawPost (int16_t x, uint16_t w, uint16_t h, const uint8_t *column);
/* A run: texels t0 to t1 - 1 of the sprite column whose texel 0 is at page + top (id's corrected top: it may lie
   before the page, the texels drawn never do), placed as a post of height h is, w columns from view column x */
void OO2_DrawRun (int16_t x, uint16_t w, uint16_t h, const uint8_t *page, int16_t top, uint16_t t0, uint16_t t1);
/* ThreeDRefresh, WallRefresh done, before DrawScaleds: the card draws the frame's posts (one gsr_cols), so that its
   times part the ray cast, the walls and the sprites (W6's fourth pull request); nothing on the host */
void OO2_Walls (void);
/* ThreeDRefresh, the sprites drawn, before DrawPlayerWeapon: the card draws the frame's sprites so far (its runs
   in G5's gsr_runs), so that its times part the sprites from the weapon; nothing on the host */
void OO2_Weapon (void);
/* ThreeDRefresh, the view drawn, before the fizzle and the flip: the card draws what is left; in the demos, the
   frame's line (reference/oo2ref_frames.c on the host, FRAMES.TXT; on the card "wolf: frame D F S CRC", the same
   fields, src/oo2/view.c), and with -ooframeshot, OO2_FrameShot */
void OO2_Frame (void);
/* -ooframeshot (both builds' mains): demo 0's first frame is kept as shot 0, the page shown as it will be after
   the flip (OO2_Shot: the host's SHOT0.BIN, the card's screen held for oo2-test), for test/demos.test's capture;
   OO2_FrameShot (src/port/id_vl.c) does it at the first frame of a golden demo, and nothing after */
extern int oo2_frameshot;
void OO2_FrameShot (void);
/* Whether a golden demo is playing, with its number and the step its next golden line will have (src/oo2/demos.c,
   src/host/main.c) */
int OO2_DemoFrame (int *demo, unsigned *step);
#ifdef __OOCC__
/* The card's demo timing and its 3D view's (src/oo2/demos.c, src/oo2/view.c): time the demo's record leaves out
   (the frame's shot held); the view's times, cleared at a demo's start and given to the demo's speed line at its
   end (OO2_ViewParts: the parts in ms, then their counts, as view.c's enum names them); the frame's start, at
   OO2_Phase; the flip's times (src/oo2/screen.c) */
void OO2_DemoHeld (unsigned long ms);
void OO2_ViewTimes (void);
void OO2_ViewParts (unsigned long *ms, unsigned long *count);
void OO2_ViewStart (unsigned long now);
void OO2_ViewShown (unsigned long start, unsigned long vsync, unsigned long end);
/* VL_SetPalette's times in a golden demo (src/port/id_vl.c): the sets, the ms they took, and the ms their lines took
   (the test's); cleared at a demo's start */
void OO2_PaletteTimes (unsigned long *sets, unsigned long *ms, unsigned long *linems);
void OO2_PaletteClear (void);
#endif
/* The palette shifts (W6's fourth pull request, the owner's decision 7 on W6's plan): InitRedShifts' end gives id's
   palette and its 6 red and 3 white shift palettes, and VL_SetPalette keeps them in the card's 12 bits, rounded
   once, so a shift is only the 512 bytes to the card (src/port/id_vl.c) */
void OO2_KeepPalettes (uint8_t *red, int reds, uint8_t *white, int whites, uint8_t *normal);
/* -ooview N [S] (both builds' mains, up to OO2_VIEWS pairs): view size N from golden step S's frame of each demo (S
   0: its first); OO2_ViewAt (src/port/video.c), from the golden hooks after step S is done, sets it as id's menu
   does, NewViewSize and the border on each page */
#define OO2_VIEWS	4
extern unsigned oo2_views, oo2_viewsize[OO2_VIEWS], oo2_viewstep[OO2_VIEWS];
void OO2_ViewAt (unsigned step);
void OO2_ViewEnd (void);	/* the golden hooks, at a demo's end: the size back to the run's */
int OO2_ViewOption (int argc, char **argv);	/* a main's: the words -ooview takes, 0 if argv[0] isn't it, -1 if wrong */
/* The page an offset of id's names, and its pixel (x, y) in it (src/port/id_vl.c) */
unsigned OO2_ScreenPlace (uint16_t ofs, unsigned *x, unsigned *y);
void OO2_ShowPage (unsigned displayofs);   /* the CRTC's start: src/port/id_vl.c's VL_SetScreen */

#endif
