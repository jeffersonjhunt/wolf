/*
 * main.c: the host build's start, and its hooks for the golden checksums (reference/oo2ref_golden.c, shared with
 * the reference as it is, so both write the same GOLDEN.TXT).
 *
 *   wolf3d [-oostop DEMO STEP] [id's options]
 *
 * runs id's headless DemoLoop (OO2_GOLDEN: the four demos, then quit) in the current folder, which holds the game
 * data; GOLDEN.TXT and TABLES.BIN are written there. -oostop ends the run after the step STEP of demo DEMO is
 * written.
 */
#include "WL_DEF.H"

void oo2ref_golden_begin (int demonumber);
void oo2ref_golden_step (void);
void oo2ref_golden_end (void);
void oo2ref_golden_close (void);

static int stopdemo = -1, stopstep = -1, demo, step;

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

/* The reference measures its stack (oo2ref_lib.c): the host's has room */
void oo2ref_stack_paint (void) {}
unsigned oo2ref_stack_depth (void) { return 0; }
unsigned oo2ref_stack_room (void) { return 0; }

/* WL_ASM.ASM's CheckIs386: a 386, as the reference's DOSBox-X is */
boolean CheckIs386 (void) { return true; }

/* JABHACK.ASM's patch of Borland's long divide: there is none */
void jabhack2 (void) {}

unsigned OO2_RandomSeed (void)
{
	return 0;
}

int main (int argc, char **argv)
{
	int i, n = 1;

	for (i = 1; i < argc; i++)
		if (!strcmp (argv[i], "-oostop") && i + 2 < argc)
		{
			stopdemo = atoi (argv[i + 1]);
			stopstep = atoi (argv[i + 2]);
			i += 2;
		}
		else
			argv[n++] = argv[i];
	_argc = n;
	_argv = argv;
	OO2_Main ();
	return 0;
}
