/*
 * demos.c: the card's demos (W4, #13; the owner's decisions on its plan). With -oodemos N the card plays the first
 * N of id's four demos, in id's order, through id's own DemoLoop and its golden block (WL_MAIN.C, built with
 * OO2_GOLDEN), with no drawing; the golden checksums are reference/oo2ref_golden.c's, built with OO2_GOLDBUF, and
 * each step's is printed on COM1:
 *
 *     wolf: golden D S CRC                    each step of demo D, from step 0, the state before the first refresh
 *     wolf: golden D end S playstate P        the demo's end
 *
 * which tools/democheck.py compares with the host build's GOLDEN.TXT. Then, a record for the report, never
 * compared, the time the demo's steps took, by the machine's clock (tm_ms), from step 1 on:
 *
 *     wolf: demo D steps S: logic L ms, poll P ms, cast C ms, gather G ms, crc K ms, line N ms, total T ms; X tics a
 *           second for the logic, Y with the cast
 *
 * - poll is from the step's start (the last line's end) to the end of PollControls' wait on the virtual clock
 *   (oo2_polled, src/port/id_sd.c's pl_idle);
 * - logic is from there to OO2_Phase, just before ThreeDRefresh: PollControls' demo command, the doors, the push
 *   wall and each actor's DoActor;
 * - cast is from there to the golden hook: ThreeDRefresh, the ray cast, DrawScaleds and the drawing through G5, with
 *   the frame's line, whose parts the view's record below gives (src/oo2/view.c);
 * - gather is writestep's gathering of the step's fields into its buffer, to OO2_GoldenGathered; crc is from there to
 *   OO2_GoldenLine, the CRC over the buffer (src/oo2/crc816.s) and the line's making; and line its printing;
 * - total is from step 1's start to the demo's end; the tics a second are 4 a step (DEMOTICS).
 *
 * and after it the demo's speed line (W6's fourth pull request), with the frame's parts (src/oo2/view.c) and the
 * palette's (src/port/id_vl.c), the logic, the poll and the test's own costs (the golden checksums' gather, CRC and
 * line, the frame's CRC and the palette's lines), the frames a second with and without the test's costs, and the
 * cycles a column, a sprite run, the weapon and a frame drawn (the clear, the walls, the sprites' G5 and the weapon):
 *
 *     wolf: speed D frames N (view W x H): cast C, walls W (...), sprites S (G5 R, ...), weapon P (...), clear L,
 *           show H (vsync V, F flips), other O, logic G (palette A, P sets), poll Q; test T (...); total T ms;
 *           X fps, Y without the test's; cycles: ...
 *
 * "other" is what is left of the cast phase: the frame's start, the fizzle, the flip's bookkeeping.
 *
 * With -ooview N [S] (src/port/video.c) the view size changes from step S's frame, as id's menu changes it; that
 * time is left out of the record.
 *
 * With -oodump D S as well, step S of demo D's record (the bytes its checksum covers, with the actors' and doors'
 * counts first, as GOLDEN.BIN's) is printed after its line, in hex, for democheck to name the fields that differ:
 *
 *     wolf: dump D S N                        N bytes, then
 *     wolf: dump OFFSET HEX...                32 bytes a line
 *
 * Its time isn't counted.
 *
 * Without -oodemos every hook here returns at once (review D2 on #13): id's own attract loop, which W5 needs as it
 * is, plays its demos with no checksum, no line, no timing and no oo2_polled.
 */
#include <stdio.h>
#include <os.h>
#include "WL_DEF.H"

void oo2ref_golden_begin (int demonumber);
void oo2ref_golden_step (void);
void oo2ref_golden_end (void);
void oo2ref_golden_close (void);

int oo2_demos;								/* -oodemos N, or 0 */
int oo2_dumpdemo = -1, oo2_dumpstep = -1;	/* -oodump D S */

enum {POLL, LOGIC, CAST, GATHER, CRC, LINE, PHASES};

static int				demo, ending, timing, dumped, inside;
static unsigned			step;
static unsigned long	mark, start, acc[PHASES], all[PHASES + 1], allsteps;

/* The time since the last mark, to phase p */
static void lap (int p)
{
	unsigned long	now = tm_ms ();

	acc[p] += now - mark;
	mark = now;
}

/* id_sd.c's pl_idle, once PollControls' wait is over */
static void polled (void)
{
	if (timing)
		lap (POLL);
}

void OO2_Phase (void)
{
	if (!oo2_demos || !timing)
		return;
	if (oo2_polled)			/* no wait this step: what there was is the logic's */
		oo2_polled = NULL;
	lap (LOGIC);
	OO2_ViewStart (mark);
}

/* Tenths of the tics a second, 4 a step, in ms */
static unsigned long rate (unsigned long steps, unsigned long ms)
{
	return ms ? steps * 4 * 10000ul / ms : 0;
}

static void report (const char *what, unsigned long steps, const unsigned long *t, unsigned long total)
{
	unsigned long	a = rate (steps, t[LOGIC]), b = rate (steps, t[LOGIC] + t[CAST]);

	printf ("wolf: %s steps %lu: logic %lu ms, poll %lu ms, cast %lu ms, gather %lu ms, crc %lu ms, line %lu ms, "
			"total %lu ms; %lu.%lu tics a second for the logic, %lu.%lu with the cast\n", what, steps, t[LOGIC],
			t[POLL], t[CAST], t[GATHER], t[CRC], t[LINE], total, a / 10, a % 10, b / 10, b % 10);
}

static void dump (void)
{
	unsigned	i, k;
	char		hex[2 * 32 + 1];

	printf ("wolf: dump %d %u %u\n", demo, step, oo2ref_goldlen);
	for (i = 0; i < oo2ref_goldlen; i += 32)
	{
		for (k = 0; k < 32 && i + k < oo2ref_goldlen; k++)
			sprintf (hex + 2 * k, "%02x", oo2ref_goldbuf[i + k]);
		printf ("wolf: dump %u %s\n", i, hex);
	}
	dumped = 1;
}

/* A golden demo playing: its number, and the step its next golden line will have (reference/oo2ref_golden.c's
   goldenstep: step 0's line is written at the demo's start, each later one after its step) */
int OO2_DemoFrame (int *d, unsigned *s)
{
	if (!oo2_demos || !inside || !demoplayback)
		return 0;
	if (d)
		*d = demo, *s = step + 1;
	return 1;
}

/* Time the demo's record leaves out */
void OO2_DemoHeld (unsigned long ms)
{
	mark += ms;
	start += ms;
}

/* -ooview's sizes from step s's frame (src/port/video.c), its time left out of the demo's record */
static void viewat (unsigned s)
{
	unsigned long	t = tm_ms ();

	OO2_ViewAt (s);
	OO2_DemoHeld (tm_ms () - t);
}

/* Tenths of a whole over n, n of a ms each */
static void tenths (unsigned long whole, unsigned long n, unsigned long *a, unsigned long *b)
{
	*a = n ? whole / n : 0, *b = n ? whole % n * 10 / n : 0;
}

/* The demo's speed line (W6's fourth pull request): its frames' parts (src/oo2/view.c), its palette sets
   (src/port/id_vl.c), the logic and the test's own costs, and its frames a second with and without them. The cycles
   are 10,230 a ms. A record, never compared. */
static void speed (unsigned long total)
{
	enum {P_CAST, P_CLEAR, P_WALLS, P_SPRITES, P_SPRITEG5, P_WEAPON, P_CRC, P_SHOW, P_VSYNC, NPARTS};
	enum {C_FRAMES, C_POSTS, C_COLUMNS, C_SPRITERUNS, C_WEAPONRUNS, C_SHOWS, NCOUNTS};
	unsigned long	p[NPARTS], c[NCOUNTS], sets, palms, linems, other, test, logic, f = 0, g = 0, h = 0, k = 0, n;
	unsigned long	a[4], b[4];

	OO2_ViewParts (p, c);
	OO2_PaletteTimes (&sets, &palms, &linems);
	n = c[C_FRAMES];
	other = acc[CAST] - (p[P_CAST] + p[P_CLEAR] + p[P_WALLS] + p[P_SPRITES] + p[P_WEAPON] + p[P_CRC] + p[P_SHOW]);
	logic = acc[LOGIC] - linems;
	test = acc[GATHER] + acc[CRC] + acc[LINE] + p[P_CRC] + linems;
	if (total)
		tenths (n * 10000ul, total, &f, &g);
	if (total > test)
		tenths (n * 10000ul, total - test, &h, &k);
	tenths (p[P_WALLS] * 10230ul, c[C_COLUMNS], &a[0], &b[0]);
	tenths (p[P_SPRITEG5] * 10230ul, c[C_SPRITERUNS], &a[1], &b[1]);
	tenths (p[P_WEAPON] * 10230ul, n, &a[2], &b[2]);
	tenths ((p[P_CLEAR] + p[P_WALLS] + p[P_SPRITEG5] + p[P_WEAPON]) * 10230ul, n, &a[3], &b[3]);
	printf ("wolf: speed %d frames %lu (view %u x %u): cast %lu, walls %lu (%lu posts, %lu columns), sprites %lu (G5 %lu, "
			"%lu runs), weapon %lu (%lu runs), clear %lu, show %lu (vsync %lu, %lu flips), other %lu, logic %lu (palette "
			"%lu, %lu sets), poll %lu; test %lu (goldens %lu, frame CRC %lu, palette lines %lu); total %lu ms; "
			"%lu.%lu fps, %lu.%lu without the test's; cycles: %lu.%lu a column, %lu.%lu a run, %lu.%lu the weapon, "
			"%lu.%lu a frame drawn\n", demo, n, (unsigned)viewwidth, (unsigned)viewheight, p[P_CAST], p[P_WALLS],
			c[C_POSTS], c[C_COLUMNS], p[P_SPRITES], p[P_SPRITEG5], c[C_SPRITERUNS], p[P_WEAPON], c[C_WEAPONRUNS],
			p[P_CLEAR], p[P_SHOW], p[P_VSYNC], c[C_SHOWS], other, logic, palms, sets, acc[POLL], test,
			acc[GATHER] + acc[CRC] + acc[LINE], p[P_CRC], linems, total, f / 10, f % 10, h / 10, h % 10, a[0], b[0],
			a[1], b[1], a[2], b[2], a[3], b[3]);
}

/* writestep's and the end's line (reference/oo2ref_golden.c) */
void OO2_GoldenLine (const char *line)
{
	if (!oo2_demos)
		return;
	if (timing)
		lap (CRC);
	printf ("wolf: golden %s\n", line);
	if (timing)
		lap (LINE);
	if (!ending && demo == oo2_dumpdemo && step == (unsigned)oo2_dumpstep)
	{
		dump ();
		mark = tm_ms ();
	}
	oo2_polled = timing ? polled : NULL;
}

/* writestep's, between the gathering and the CRC */
void OO2_GoldenGathered (void)
{
	if (oo2_demos && timing)
		lap (GATHER);
}

void OO2_GoldenBegin (int demonumber)
{
	if (!oo2_demos)
		return;
	demo = demonumber;
	step = 0;
	ending = timing = 0;
	oo2ref_golden_begin (demonumber);
	memset (acc, 0, sizeof acc);	/* from step 1 on */
	OO2_ViewTimes ();
	OO2_PaletteClear ();
	inside = 1;
	start = mark = tm_ms ();
	timing = 1;
	viewat (0);
	oo2_polled = polled;
}

void OO2_GoldenStep (void)
{
	if (!oo2_demos)
		return;
	if (timing)
		lap (CAST);
	step++;
	oo2ref_golden_step ();
	viewat (step);
}

void OO2_GoldenEnd (void)
{
	unsigned long	total;
	char			what[16];
	int				p;

	if (!oo2_demos)
		return;
	total = tm_ms () - start;
	timing = 0;
	oo2_polled = NULL;
	ending = 1;
	oo2ref_golden_end ();
	sprintf (what, "demo %d", demo);
	report (what, step, acc, total);
	speed (total);
	inside = 0;
	OO2_ViewEnd ();
	for (p = 0; p < PHASES; p++)
		all[p] += acc[p];
	all[PHASES] += total;
	allsteps += step;
}

/* After the last demo: the whole run's times, and the program's end */
void OO2_GoldenClose (void)
{
	if (!oo2_demos)
		return;
	oo2ref_golden_close ();
	report ("demos", allsteps, all, all[PHASES]);
	if (oo2_dumpdemo >= 0 && !dumped)
	{
		printf ("wolf: -oodump %d %d: the run has no such step\nwolf: FAIL\n", oo2_dumpdemo, oo2_dumpstep);
		exit (1);
	}
	OO2_Finish ();
}
