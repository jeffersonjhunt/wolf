/*
 * main.c: the host build's start, and its hooks for the golden checksums (reference/oo2ref_golden.c, shared with
 * the reference as it is, so both write the same GOLDEN.TXT).
 *
 *   wolf3d [-oodemos N] [-oostates] [-oostop DEMO STEP] [-ooready] [-oosums] [-oolevel E M | -oolevel all] [id's options]
 *
 * runs id's headless DemoLoop (OO2_GOLDEN: the four demos, then quit) in the current folder, which holds the game
 * data; GOLDEN.TXT and TABLES.BIN are written there. -oodemos N plays only the first N of them (1 to 4), as the card
 * does with the same option (W4, #13); -oostates checks the golden checksums' binary search of the states, and
 * ends. -oostop ends the run after the step STEP of demo DEMO is
 * written. -ooready ends it once InitGame is done, with the line OO2_Ready prints, as the card does in W2;
 * -oosums does the same, and after the ready line prints the data sums (src/port/sums.c), as the card does;
 * -oolevel does the same, then runs the level mode (src/port/level.c), as the card does.
 */
#include "WL_DEF.H"

void oo2ref_golden_begin (int demonumber);
void oo2ref_golden_step (void);
void oo2ref_golden_end (void);
void oo2ref_golden_close (void);

int oo2_demos = 4;

static int stopdemo = -1, stopstep = -1, demo, step, ready, sums;

static void stopped (void)
{
	if (demo == stopdemo && step == stopstep)
	{
		oo2ref_golden_close ();
		printf ("oo2: stopped after demo %d step %d\n", demo, step);
		exit (0);
	}
}

void OO2_GoldenBegin (int demonumber)
{
	demo = demonumber;
	step = 0;
	oo2ref_golden_begin (demonumber);
	stopped ();
}

void OO2_GoldenStep (void)
{
	step++;
	oo2ref_golden_step ();
	stopped ();
}

void OO2_GoldenEnd (void)
{
	oo2ref_golden_end ();
}

void OO2_GoldenClose (void)
{
	oo2ref_golden_close ();
}

/* The card times a step's parts here; the host doesn't */
void OO2_Phase (void) {}

/* The reference measures its stack (oo2ref_lib.c): the host's has room */
void oo2ref_stack_paint (void) {}
unsigned oo2ref_stack_depth (void) { return 0; }
unsigned oo2ref_stack_room (void) { return 0; }

/* WL_ASM.ASM's CheckIs386: a 386, as the reference's DOSBox-X is */
boolean CheckIs386 (void) { return true; }

/* JABHACK.ASM's patch of Borland's long divide: there is none */
void jabhack2 (void) {}

/* id's start-up is done: with -ooready, its line, and the end, as on the card; with -oosums the data sums too, and
   with -oolevel the level mode, which ends by OO2_Finish */
void OO2_Started (void)
{
	if (!ready)
		return;
	OO2_Ready ();
	if (sums)
		OO2_Sums ();
	if (oo2_level >= 0)
		OO2_Level ();
	OO2_Finish ();
}

void OO2_Finish (void)
{
	ShutdownId ();
	exit (0);
}

/* The page manager's banks (src/port/id_pm.c): the host has no banks, so a block of the slots' size */
void *OO2_AllocBank (void)
{
	return malloc (OO2_BANKSLOTS * 4096L);
}

unsigned OO2_RandomSeed (void)
{
	return 0;
}

int main (int argc, char **argv)
{
	int i, k, n = 1;

	for (i = 1; i < argc; i++)
		if (!strcmp (argv[i], "-oostop") && i + 2 < argc)
		{
			stopdemo = atoi (argv[i + 1]);
			stopstep = atoi (argv[i + 2]);
			i += 2;
		}
		else if (!strcmp (argv[i], "-oodemos") && i + 1 < argc)
		{
			oo2_demos = atoi (argv[++i]);
			if (oo2_demos < 1 || oo2_demos > 4)
			{
				fprintf (stderr, "oo2: -oodemos takes N, 1 to 4: the first N of id's demos\n");
				return 2;
			}
		}
#ifdef OO2_GOLDBUF	/* the binary search is the buffered checksums' (wolf3d-plain has none) */
		else if (!strcmp (argv[i], "-oostates"))	/* make hostunit's check of the golden's state lookup */
		{
			unsigned oo2ref_golden_statecheck (void);

			return oo2ref_golden_statecheck () ? 1 : 0;
		}
#endif
		else if (!strcmp (argv[i], "-ooready"))
			ready = 1;
		else if (!strcmp (argv[i], "-oosums"))
			ready = sums = 1;
		else if (!strcmp (argv[i], "-oolevel"))
		{
			k = OO2_LevelOption (argc - i - 1, argv + i + 1);
			if (!k)
			{
				fprintf (stderr, "oo2: -oolevel takes E M (episode 0-5, map 0-9) or all\n");
				return 2;
			}
			ready = 1;
			i += k;
		}
		else
			argv[n++] = argv[i];
	_argc = n;
	_argv = argv;
	OO2_Main ();
	return 0;
}
