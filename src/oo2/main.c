/*
 * main.c: the card's start (W2's second pull request, #11). It checks OODOS, finds the bundle, makes the settings
 * folder, starts OOGS (as W0 did), paints the stack, and runs id's main (OO2_Main). Once id's start-up is done
 * (OO2_Started) it prints OO2_Ready's line; with no option of the port's it then goes on into id's own attract loop
 * (W5, #14: the owner's decision 8 on its plan), on the virtual clock, forever; with one, as below.
 *
 * - OODOS 2.14 or later (the owner's decision 3 on #11): only 2.14 tells a program its own file's full path
 *   (PROC_PATH, interface 4; review finding R6), so an older OODOS is refused, with a line that says why. The path
 *   is asked for (proc_path): SDK 0.4.0's argv[0] was "" (oocc's args.c); 0.7.0's is the path (#53), but OODOS's
 *   own answer needs no change.
 * - The bundle is that path's folder, WOLF3D.APP, which holds COMMAND.816 and the data. The program makes it the
 *   current folder (FS_CHDIR is the program's own), so id's bare names (VSWAP.WL6, WOLFTAB.BIN) are found there
 *   and CheckForEpisodes' search sees the data.
 * - id's settings are in SYSTEM:/Data/WOLF3D/ (OO2_SETTINGS), made here if it isn't there.
 * - Given -oosums (taken out of the command line before id sees it), it prints the data sums after the ready line
 *   (src/port/sums.c), then the machine time they took and the memory OODOS gives the program, a record for the
 *   report, never compared.
 * - Given -oolevel E M or -oolevel all (W3, #12; taken out too), it then runs the level mode (src/port/level.c):
 *   id's GameLoop on that level, its state at load and a tic later, which ends by OO2_Finish.
 * - Given -oodemos N (1 to 4), and -oodump D S with it (W4, #13; taken out too), it then returns to id's main, whose
 *   DemoLoop plays the first N of id's demos with the golden checksums (src/oo2/demos.c), which end by OO2_Finish.
 * - Given -ooscreens N, and -ooshot I... and -ookey I K with it (W5, #14; taken out too), it goes on into id's
 *   attract loop, prints each of the first N screens it shows (src/port/id_vl.c), holds screen I on the screen for
 *   oo2-test (src/oo2/screen.c), presses scan code K once screen I is shown, and ends after screen N by
 *   OO2_Finish. With -oohelp and -ooscreens 1 it shows id's help screens instead, and ends at their first page.
 * - Given -oocrctest (W4, #13; alone), it compares the CRC's assembly with its C reference instead
 *   (src/oo2/crctest.c), in place of id's start-up, and ends.
 * - Given -oocasttest N (W6, #15; alone), once id's start-up is done it compares the ray cast's assembly with its C
 *   reference over N of S1's random views, 1 to 1,000, and the push wall's fixed views (src/oo2/casttest.c), and
 *   ends.
 * - What it prints reaches COM1 (src/oo2/oosay.c). A line "wolf: FAIL" fails the card's test, after the line that
 *   says why (oo2-test stops at the marker's first characters, so a reason after it would be lost); an end before
 *   the ready line fails it too.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <os.h>
#include <gs.h>
#include "WL_DEF.H"

#define NEEDMAJOR	2
#define NEEDMINOR	14

static struct gs_caps	caps;
static boolean			ready, sums, crctest;
static unsigned			casttest;	/* -oocasttest's N, or 0 */
static char				path[512];	/* the program's file, then its folder: OODOS's paths are 511 characters at most */

/* the reason, then the marker the card's test fails on */
static void fail (const char *why)
{
	printf ("wolf: %s\nwolf: FAIL\n", why);
}

/* oo2port.h's: the reason and the test's marker first, then id's Quit; a second stop, inside Quit, exits at once */
void OO2_Stop (const char *why)
{
	static boolean	stopping;

	printf ("wolf: %s\nwolf: FAIL\n", why);
	if (stopping)
		exit (1);
	stopping = true;
	Quit ((char *)why);
}

/* WL_ASM.ASM's CheckIs386: the 65816 is no 386, but id asks only to choose its 386 code, which the port hasn't */
boolean CheckIs386 (void) { return true; }

/* JABHACK.ASM's patch of Borland's long divide: there is none */
void jabhack2 (void) {}

/* US_InitRndT's seed: 0, as on the host, so no run takes the time */
unsigned OO2_RandomSeed (void)
{
	return 0;
}

/* The page manager's banks (src/port/id_pm.c): from OODOS, from a bank's start, OO2_PAGEPAD bytes and then
   OO2_BANKSLOTS 4 KB slots, 241 of OODOS's 256-byte units. The rest of the bank stays OODOS's to give (review
   finding Q6 on #11). */
void *OO2_AllocBank (void)
{
	void *p;

	if (mem_alloc (OO2_BANKSLOTS * 16 + 1, MAF_BANK, 0, &p))	/* 256-byte units: the slots and the pad, 61,696 */
		return NULL;
	return p;
}

/* The stack's deepest use, as DOOM's (its src/oo2/i_system.c). The stack is in bank 0, OO2_STACKSIZE bytes (the
 * Makefile's STACK, the link's --stack-size), its top above main's frame. stackpaint, main's first call, fills it
 * with a mark from MARGIN bytes above its bottom (room for what main and crt0 hold above this frame) to just below
 * this frame; at the end, the lowest byte no longer marked is the deepest the stack went. */
#define MARGIN	512
#define MARK	0xA5

static uintptr_t	stacklow;	/* the lowest byte marked */
static uintptr_t	stackmark;	/* the byte above the highest marked */

static void stackreport (void)
{
	uintptr_t	p;

	for (p = stacklow; p < stackmark && *(byte *)p == MARK; p++)
		;
	if (p == stacklow)	/* the lowest mark is gone: the stack went at least this deep, maybe past its end */
		printf ("stack: overflow, at least %lu bytes below main, of %lu\n",
				(unsigned long)(stackmark - p), (unsigned long)OO2_STACKSIZE);
	else
		printf ("stack: %lu bytes below main, of %lu (and under %u above)\n",
				(unsigned long)(stackmark - p), (unsigned long)OO2_STACKSIZE, MARGIN);
}

static void stackpaint (void)
{
	byte		here;
	uintptr_t	p;

	stackmark = (uintptr_t)&here - 64;	/* below this frame: the loop's own locals are above it */
	stacklow = (uintptr_t)&here - (OO2_STACKSIZE - MARGIN);
	for (p = stacklow; p < stackmark; p++)
		*(byte *)p = MARK;
}

/* At the end, whichever way it comes: OOGS shut down, the stack's report, and a failure if id's start-up never
   finished (a Quit, an exit of its own) */
static void atend (void)
{
	gs_shutdown ();
	if (!ready)
		fail ("the program ended before id's start-up, the sums or level it was asked for and the shutdown were "
			  "done");
	stackreport ();
}

/* id's start-up is done: its line, the sums or the level mode if asked for, and the end (OO2_Finish) */
void OO2_Started (void)
{
	unsigned long		t;
	struct mem_info		m;

	OO2_Ready ();
	if (sums)
	{
		t = tm_ms ();
		OO2_Sums ();
		t = tm_ms () - t;
		memset (&m, 0, sizeof m);
		m.len = sizeof m;
		mem_info (&m);
		printf ("wolf: the sums took %lu ms; the program holds %u blocks of OODOS's memory, %u pages, %u of them "
				"the page manager's %u banks; %u pages free\n", t, m.blocks, m.bpages, oo2_pagebanks * (OO2_BANKSLOTS * 16 + 1),
				oo2_pagebanks, m.free);
	}
	if (casttest)	/* it says FAIL itself */
	{
		OO2_CastTest ((uint16_t)casttest);
		OO2_Finish ();
	}
	if (oo2_level >= 0)
		OO2_Level ();
	if (oo2_help)	/* -oohelp: id's help screens; -ooscreens 1 ends at their first page */
	{
		OO2_ScreenTimeFrom ();	/* its draw time from here: no fade-out comes before it */
		HelpScreens ();
		OO2_Stop ("HelpScreens returned before its first page was shown");
	}
	if (oo2_demos || oo2_screens || !sums)	/* id's DemoLoop plays the demos (src/oo2/demos.c), or its attract loop
											   runs: forever, or to -ooscreens' last screen */
		return;
	OO2_Finish ();
}

/* The end: ready only once ShutdownId has returned, so a Quit in it still fails the test (review finding Q2 on
   #11) */
void OO2_Finish (void)
{
	ShutdownId ();
	ready = true;
	exit (0);
}

/* OODOS's version, or 0 if it can't say */
static unsigned osversion (void)
{
	struct os_version	v;

	memset (&v, 0, sizeof v);
	v.len = sizeof v;
	if (os_version (&v))
		return 0;
	return v.major << 8 | v.minor;
}

int main (int argc, char **argv)
{
	unsigned	e, v, len;
	char		*slash;
	static char	why[80 + sizeof path];

	stackpaint ();
	v = osversion ();
	if (v < (NEEDMAJOR << 8 | NEEDMINOR))
	{
		sprintf (why, "One Off Wolfenstein needs OODOS %u.%u or later; this is OODOS %u.%u",
				 NEEDMAJOR, NEEDMINOR, v >> 8, v & 0xff);
		fail (why);
		return 1;
	}
	e = proc_path (0, path, sizeof path, &len);
	if (e)
	{
		sprintf (why, "OODOS gave no path for the program (PROC_PATH: error %u), so its bundle can't be found", e);
		fail (why);
		return 1;
	}
	if (len == 0 || len >= sizeof path)	/* review finding Q5 on #11 */
	{
		sprintf (why, "the program's path is %u characters, not 1 to %u, so its bundle can't be found", len,
				 (unsigned)sizeof path - 1);
		fail (why);
		return 1;
	}
	path[len] = 0;
	slash = strrchr (path, '/');
	if (!slash)
	{
		sprintf (why, "the program's path %s has no folder, so its bundle can't be found", path);
		fail (why);
		return 1;
	}
	*slash = 0;
	if (chdir (path))
	{
		sprintf (why, "can't make the bundle %s the current folder", path);
		fail (why);
		return 1;
	}
	printf ("wolf: the bundle is %s\n", path);
	fs_mkdir ("SYSTEM:/Data");			/* a folder already there is fine */
	fs_mkdir ("SYSTEM:/Data/WOLF3D");

	caps.len = sizeof caps;
	e = gs_init (GS_VERSION, &caps);
	if (e)
	{
		sprintf (why, "gs_init: error %u", e);
		fail (why);
		return 1;
	}
	atexit (atend);
	printf ("wolf: OOGS %u.%u, OODOS %u.%u, caps $%04X, video firmware %u.%u\n", caps.version >> 8,
			caps.version & 0xFF, caps.os_version >> 8, caps.os_version & 0xFF, caps.flags, caps.vid_fw >> 8,
			caps.vid_fw & 0xFF);

	for (e = 1, len = 1; e < (unsigned)argc; e++)	/* -oosums, -oolevel, -oodemos, -oodump, -ooscreens, -ooshot,
													   -ookey, -oohelp, -ooframeshot, -ooview, -oocrctest and -oocasttest are the
													   port's: id never sees them */
		if (!strcmp (argv[e], "-oodemos"))
		{
			oo2_demos = e + 1 < (unsigned)argc ? atoi (argv[e + 1]) : 0;
			if (oo2_demos < 1 || oo2_demos > 4)
			{
				fail ("-oodemos takes N, 1 to 4: the first N of id's demos");
				return 1;
			}
			e++;
		}
		else if (!strcmp (argv[e], "-oodump"))
		{
			if (e + 2 >= (unsigned)argc || (oo2_dumpdemo = atoi (argv[e + 1])) < 0 || oo2_dumpdemo > 3 ||
				(oo2_dumpstep = atoi (argv[e + 2])) < 0)
			{
				fail ("-oodump takes D S: the demo, 0 to 3, and its step");
				return 1;
			}
			e += 2;
		}
		else if ((v = OO2_ScreenOption (argc - (int)e, argv + e)) > 0)
			e += v - 1;
		else if (!strcmp (argv[e], "-ooscreens") || !strcmp (argv[e], "-ooshot") || !strcmp (argv[e], "-ookey"))
		{
			fail ("-ooscreens takes N (1 to 32), -ooshot I... (each 0 to 32), -ookey I K (a screen, a scan code)");
			return 1;
		}
		else if ((v = OO2_ViewOption (argc - (int)e, argv + e)) != 0)	/* -ooview N [S] (oo2port.h) */
		{
			if (v < 0)
			{
				fail ("-ooview takes N [S]: a view size, 4 to 20, from frame S of each demo (0: its first), at most 4 "
					  "times");
				return 1;
			}
			e += v - 1;
		}
		else if (!strcmp (argv[e], "-ooframeshot"))	/* demo 0's first frame held for oo2-test (oo2port.h) */
			oo2_frameshot = 1;
		else if (!strcmp (argv[e], "-oosums"))
			sums = true;
		else if (!strcmp (argv[e], "-oocrctest"))
			crctest = true;
		else if (!strcmp (argv[e], "-oocasttest"))
		{
			casttest = e + 1 < (unsigned)argc ? (unsigned)atoi (argv[e + 1]) : 0;
			if (casttest < 1 || casttest > 1000)
			{
				fail ("-oocasttest takes N, 1 to 1000: the random views");
				return 1;
			}
			e++;
		}
		else if (!strcmp (argv[e], "-oolevel"))
		{
			v = OO2_LevelOption (argc - (int)e - 1, argv + e + 1);
			if (!v)
			{
				fail ("-oolevel takes E M (the episode 0-5, the map 0-9) or all");
				return 1;
			}
			e += v;
		}
		else
			argv[len++] = argv[e];
	if (oo2_dumpdemo >= 0 && !oo2_demos)
	{
		fail ("-oodump needs -oodemos");
		return 1;
	}
	if (oo2_views && !oo2_demos)
	{
		fail ("-ooview needs -oodemos");
		return 1;
	}
	if (oo2_demos && (sums || oo2_level >= 0))
	{
		fail ("-oodemos goes alone: not with -oosums or -oolevel");
		return 1;
	}
	if (OO2_ScreenOptionsBad ())
	{
		fail ("-ooshot and -ookey need -ooscreens, past each screen they name; -oohelp needs -ooscreens 1");
		return 1;
	}
	if (oo2_screens && (sums || oo2_level >= 0 || oo2_demos))
	{
		fail ("-ooscreens goes alone: not with -oosums, -oolevel or -oodemos");
		return 1;
	}
	if (casttest && (len > 1 || sums || oo2_level >= 0 || oo2_demos || oo2_screens || crctest))
	{
		fail ("-oocasttest goes alone");
		return 1;
	}
	if (crctest)
	{
		if (len > 1 || sums || oo2_level >= 0 || oo2_demos || oo2_screens)
		{
			fail ("-oocrctest goes alone");
			return 1;
		}
		v = OO2_CrcTest ();
		ready = true;		/* it says FAIL itself */
		return v;
	}
	_argc = argc < 1 ? argc : (int)len;
	_argv = argv;
	OO2_Main ();
	return 0;
}
