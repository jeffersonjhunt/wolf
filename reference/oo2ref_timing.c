/*
 * oo2ref_timing.c: the reference's timing log, for the host's pacing model (docs/w1-host-plan.md, section 3).
 * Built only with -DOO2REF_TIMING (make timing), never into the goldens' WOLFREF.EXE.
 *
 * UpdateFace returns before its two US_RndT calls while the chaingun's pickup sound (GETGATLINGSND) plays, so
 * when an AdLib sound ends, counted in timer interrupts, can reach the random index. This logs, by HackCount
 * (ID_SD's count of timer interrupts, 700 a second with AdLib music), everything that decides it:
 *
 *   B  a demo begins (a = the demo's number)
 *   S  a step's wait has ended: its logic starts (a = how many tics late the wait found TimeCount)
 *   D  a step's drawing has ended (oo2ref_golden_step)
 *   U  UpdateFace looks at the sound (a = SD_SoundPlaying ()): logged while a sound plays and the first time
 *      after
 *   P  SD_PlaySound is asked for a sound (a = the sound | what SD_SoundPlaying () gave << 8,
 *      b = the sound's priority | 0x8000 if it goes to the digitised device, c = SoundPriority before)
 *   L  the AdLib sound asked for has started (b:c = its length in samples, alLengthLeft)
 *   E  the timer interrupt found an AdLib sound run out (a = the sound; its HackCount is the interrupt's)
 *
 * Each record is five little-endian words: the type, HackCount, a, b, c. They are kept in a far buffer and
 * written to TIMING.BIN at each demo's end, so the log takes no disk time while a demo plays (a buffer that
 * fills is written at once, and an F record marks it). A DOS handle, as GOLDEN.TXT's.
 */
#include "WL_DEF.H"

extern word HackCount;                     /* ID_SD.C; counted by the timer interrupt (id_sd_a.S) */

/* Set by the timer interrupt (id_sd_a.S, DOFX) when an AdLib sound runs out. */
volatile word oo2ref_alendsound, oo2ref_alendhack, oo2ref_alends;

#define HALF 3000                          /* gcc-ia16's objects are at most 32 KB: two halves */
#define NREC (2 * HALF)
static word __far reca[HALF][5];
static word __far recb[HALF][5];
#define rec(i) ((i) < HALF ? reca[i] : recb[(i) - HALF])
static unsigned   nrec;
static word       seenends;
static int        fd = -1;

static word hack (void)
{
	return *(volatile word *)&HackCount;
}

static void flush (void)
{
	unsigned i, k;
	word chunk[5 * 8];

	if (fd < 0)
		fd = open ("TIMING.BIN", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	if (fd < 0)
		Quit ("oo2ref: can't write TIMING.BIN");
	for (i = 0; i < nrec; i += k)
	{
		for (k = 0; k < 8 && i + k < nrec; k++)
		{
			int j;

			for (j = 0; j < 5; j++)
				chunk[5 * k + j] = rec (i + k)[j];
		}
		write (fd, chunk, 10 * k);
	}
	nrec = 0;
}

static void put (word type, word h, word a, word b, word c)
{
	if (nrec == NREC)
	{
		flush ();
		put ('F', hack (), 0, 0, 0);
	}
	{
		word __far *r = rec (nrec);

		r[0] = type, r[1] = h, r[2] = a, r[3] = b, r[4] = c;
	}
	nrec++;
}

/* An AdLib sound that has run out since the last record: logged before the record that follows it. At most
   one can, as a sound starts only in SD_PlaySound, which logs first. */
static void ends (void)
{
	word n, s, h;
	unsigned f;

	f = oo2ref_pushf_cli ();
	n = oo2ref_alends, s = oo2ref_alendsound, h = oo2ref_alendhack;
	oo2ref_popf (f);
	if (n != seenends)
	{
		put ('E', h, s, n - seenends, 0);
		seenends = n;
	}
}

void oo2ref_timing_begin (int demo)
{
	ends ();
	put ('B', hack (), demo, 0, 0);
}

void oo2ref_timing_step (long late)
{
	word h = hack ();

	ends ();
	put ('S', h, (word)late, 0, 0);
}

void oo2ref_timing_draw (void)
{
	word h = hack ();

	ends ();
	put ('D', h, 0, 0, 0);
}

/* Only while a sound plays, and the first time after: the times between are the steps'. */
void oo2ref_timing_face (unsigned playing)
{
	static unsigned last;
	word h = hack ();

	ends ();
	if (playing || last)
		put ('U', h, playing, 0, 0);
	last = playing;
}

void oo2ref_timing_play (unsigned sound, unsigned playing, unsigned before, unsigned priority, int digi)
{
	word h = hack ();

	ends ();
	put ('P', h, sound | (playing << 8), priority | (digi ? 0x8000 : 0), before);
}

void oo2ref_timing_started (unsigned long length)
{
	put ('L', hack (), 0, (word)(length & 0xffff), (word)(length >> 16));
}

void oo2ref_timing_end (void)
{
	ends ();
	flush ();
}

void oo2ref_timing_close (void)
{
	if (fd >= 0)
		close (fd);
	fd = -1;
}
