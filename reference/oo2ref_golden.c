/*
 * oo2ref_golden.c: the golden reference's checksums (spikes/golden/README.md).
 *
 * While id's demos play, the game logic advances one step a refresh: PollControls reads one demo command, then
 * every actor thinks for DEMOTICS (4) tics at once. After each step (and once before the first) this writes one
 * line to GOLDEN.TXT:
 *
 *     <demo> <step> <crc32>
 *
 * The CRC-32 covers, in this order and little-endian:
 *   - the random index (id's rndindex, ID_US_A);
 *   - gamestate: score, lives, health, ammo, keys, weapon, chosenweapon, bestweapon, killcount, secretcount,
 *     treasurecount, TimeCount;
 *   - the player and every actor, in the actor list's order: obclass, active, state, ticcount, flags, x, y,
 *     tilex, tiley, angle, dir, hitpoints, distance; "state" is the state's number in the list of id's statetype
 *     objects sorted by name (oo2ref_states.c, made at build time), so it means the same in every build;
 *   - every door: action, position, ticcount;
 *   - the push wall: pwallstate, pwallpos, pwallx, pwally, pwalldir.
 *
 * Each field is written as 16 bits (ints, enums, pointers turned to numbers) or 32 bits (longs, fixed), whatever
 * the compiler's own sizes, so another build (the OO-2's) can make the same bytes.
 */
#include "WL_DEF.H"

extern unsigned far rndindex;               /* id_us_a.S */
extern statetype   *__far oo2ref_statetab[]; /* oo2ref_states.c: id's states sorted by name */
extern int          oo2ref_nstates;

static int          golden = -1;        /* a DOS handle: id's memory manager takes the whole heap at start-up,
                                           so stdio, which mallocs its buffers, can't open a file later */
static int          goldendemo;
static unsigned     goldenstep;
static unsigned long crc;

/* Bit by bit, with no table: id's data segment has no room for one. */
#ifdef OO2REF_GOLDEN_DUMP	/* a debugging aid: the bytes each checksum covers, to GOLDEN.BIN */
static int dumpfd = -1;
static unsigned char __far dumpbuf[8192];
static unsigned dumpn;
#endif

static void put8 (unsigned b)
{
	int k;

#ifdef OO2REF_GOLDEN_DUMP
	if (dumpn < sizeof dumpbuf)
		dumpbuf[dumpn++] = b;
#endif
	crc ^= b & 0xff;
	for (k = 0; k < 8; k++)
		crc = (crc & 1) ? 0xedb88320ul ^ (crc >> 1) : crc >> 1;
}

static void put16 (unsigned v)
{
	put8 (v & 0xff);
	put8 (v >> 8);
}

static void put32 (unsigned long v)
{
	put16 ((unsigned)(v & 0xffff));
	put16 ((unsigned)(v >> 16));
}

static unsigned statenum (statetype *s)
{
	int i;

	if (!s)
		return 0xffff;
	for (i = 0; i < oo2ref_nstates; i++)
		if (oo2ref_statetab[i] == s)
			return i;
	return 0xfffe;                          /* not one of id's named states: shows as a mismatch */
}

static void putactor (objtype *ob)
{
	put16 (ob->obclass);
	put16 (ob->active);
	put16 (statenum (ob->state));
	put16 (ob->ticcount);
	put16 (ob->flags);
	put32 (ob->x);
	put32 (ob->y);
	put16 (ob->tilex);
	put16 (ob->tiley);
	put16 (ob->angle);
	put16 (ob->dir);
	put16 (ob->hitpoints);
	put32 (ob->distance);
}

/* Writes "<demo> <step> <crc>" or "<demo> end <step> playstate <n>" and a CR LF, without stdio (printf would
   bring newlib's locale tables into the full data segment). */
static void putnum (char **p, unsigned long v, int base, int width)
{
	char d[12];
	int n = 0;

	do
	{
		d[n++] = "0123456789abcdef"[v % base];
		v /= base;
	} while (v);
	while (n < width)
		d[n++] = '0';
	while (n)
		*(*p)++ = d[--n];
}

static void writeline (int demo, int end, unsigned step, unsigned long value)
{
	char line[48], *p = line;

	putnum (&p, demo, 10, 1);
	*p++ = ' ';
	if (end)
	{
		memcpy (p, "end ", 4);
		p += 4;
	}
	putnum (&p, step, 10, 1);
	*p++ = ' ';
	if (end)
	{
		memcpy (p, "playstate ", 10);
		p += 10;
		putnum (&p, value, 10, 1);
	}
	else
		putnum (&p, value, 16, 8);
	*p++ = '\r';
	*p++ = '\n';
	write (golden, line, p - line);
}

static void writestep (void)
{
	objtype *ob;
	int i;

	crc = 0xfffffffful;
#ifdef OO2REF_GOLDEN_DUMP	/* not in the checksum: the record's actors and doors, for tools/ref/golddiff.py */
	{
		unsigned n = 0;

		for (ob = player; ob; ob = ob->next)
			n++;
		dumpbuf[0] = n & 0xff, dumpbuf[1] = n >> 8;
		dumpbuf[2] = doornum & 0xff, dumpbuf[3] = doornum >> 8;
		dumpn = 4;
	}
#endif
	put16 (rndindex);

	put32 (gamestate.score);
	put16 (gamestate.lives);
	put16 (gamestate.health);
	put16 (gamestate.ammo);
	put16 (gamestate.keys);
	put16 (gamestate.weapon);
	put16 (gamestate.chosenweapon);
	put16 (gamestate.bestweapon);
	put16 (gamestate.killcount);
	put16 (gamestate.secretcount);
	put16 (gamestate.treasurecount);
	put32 (gamestate.TimeCount);

	for (ob = player; ob; ob = ob->next)
		putactor (ob);

	for (i = 0; i < doornum; i++)
	{
		put16 (doorobjlist[i].action);
		put16 (doorposition[i]);
		put16 (doorobjlist[i].ticcount);
	}

	put16 (pwallstate);
	put16 (pwallpos);
	put16 (pwallx);
	put16 (pwally);
	put16 (pwalldir);

	crc ^= 0xfffffffful;
#ifdef OO2REF_GOLDEN_DUMP
	if (dumpfd < 0)
		dumpfd = open ("GOLDEN.BIN", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	write (dumpfd, &dumpn, 2);
	{
		unsigned i, k;
		unsigned char chunk[64];

		for (i = 0; i < dumpn; i += k)
		{
			for (k = 0; k < sizeof chunk && i + k < dumpn; k++)
				chunk[k] = dumpbuf[i + k];
			write (dumpfd, chunk, k);
		}
	}
	dumpn = 0;
#endif
	writeline (goldendemo, 0, goldenstep, crc);
	goldenstep++;
}

/* PlayDemo, before PlayLoop: the level is set up. Step 0 is the state before the first refresh. */
void oo2ref_golden_begin (int demonumber)
{
	if (golden < 0)
	{
		void oo2ref_stack_paint (void);

		oo2ref_stack_paint ();
	}
	if (golden < 0)
		golden = open ("GOLDEN.TXT", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	if (golden < 0)
		Quit ("oo2ref: can't write GOLDEN.TXT");
	goldendemo = demonumber;
	goldenstep = 0;
#ifdef OO2REF_TIMING	/* the timing log (oo2ref_timing.c) */
	{ void oo2ref_timing_begin (int); oo2ref_timing_begin (demonumber); }
#endif
	writestep ();
}

/* PlayLoop, after each step's actors have thought and the view has been drawn. */
void oo2ref_golden_step (void)
{
#ifdef OO2REF_TIMING	/* the timing log (oo2ref_timing.c): the step's drawing has ended */
	{ void oo2ref_timing_draw (void); oo2ref_timing_draw (); }
#endif
	writestep ();
}

/* PlayDemo, after PlayLoop. */
void oo2ref_golden_end (void)
{
	writeline (goldendemo, 1, goldenstep, (unsigned long)playstate);
#ifdef OO2REF_TIMING	/* the timing log (oo2ref_timing.c), written between demos */
	{ void oo2ref_timing_end (void); oo2ref_timing_end (); }
#endif
}

/* The headless DemoLoop, after the last demo. */
void oo2ref_golden_close (void)
{
	unsigned oo2ref_stack_depth (void), oo2ref_stack_room (void);

	if (golden >= 0)
		close (golden);
	golden = -1;
#ifdef OO2REF_TIMING	/* the timing log (oo2ref_timing.c) */
	{ void oo2ref_timing_close (void); oo2ref_timing_close (); }
#endif
	printf ("oo2ref: during the demos the stack went %u bytes deep, of %u\n", oo2ref_stack_depth (), oo2ref_stack_room ());
}
