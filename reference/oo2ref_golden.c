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
 *
 * OO2_GOLDBUF, which the port's builds set and the reference never does (W4, #13, the owner's decision 1): the same
 * fields in the same order, but stored into a buffer as they are gathered, by macros, with one CRC over the buffer
 * at the end of the step (src/port/crc.c's OO2_CrcOf, the same CRC-32), and statenum by a binary search over the
 * states' addresses, sorted once. The bit-by-bit CRC and the linear search are the reference's, and make hostunit
 * checks that the two give the same lines. The buffer starts with the record's actors and doors (GOLDEN.BIN's
 * record, below), which the CRC doesn't cover. On the card (OO2_GOLDBUF without OO2_HOST) the lines go to the
 * platform's OO2_GoldenLine, which prints them on COM1, in place of GOLDEN.TXT; and the card's OO2_CrcOf is 65816
 * assembly (src/oo2/crc816.s), with crc.c's as its reference.
 */
#include "WL_DEF.H"

extern unsigned far rndindex;               /* id_us_a.S */
extern statetype   *__far oo2ref_statetab[]; /* oo2ref_states.c: id's states sorted by name */
extern int          oo2ref_nstates;

#if !defined OO2_GOLDBUF || defined OO2_HOST	/* the card has no file: its lines go to COM1 */
static int          golden = -1;        /* a DOS handle: id's memory manager takes the whole heap at start-up,
                                           so stdio, which mallocs its buffers, can't open a file later */
#endif
static int          goldendemo;
static unsigned     goldenstep;
static unsigned long crc;

#ifdef OO2_GOLDBUF
/* The buffer, by writestep's and putactor's put calls (review D1 on #13):
   - the record's head, 4: the actors' and doors' counts, 16 bits each;
   - the fixed fields, 30: rndindex 2, gamestate's score 4, its ten 16-bit fields (lives to treasurecount) 20,
     TimeCount 4;
   - each actor, 32 (putactor): obclass, active, state, ticcount, flags 2 each, x and y 4 each, tilex, tiley,
     angle, dir, hitpoints 2 each, distance 4; at most MAXACTORS, objlist's size;
   - each door, 6: action, position, ticcount; at most MAXDOORS;
   - the push wall, 10: pwallstate, pwallpos, pwallx, pwally, pwalldir.
   Before each actor and door, and the push wall, writestep checks there is room (room), and stops if not. */
#define GOLDHEAD	4
#define GOLDFIXED	30
#define GOLDACTOR	32
#define GOLDDOOR	6
#define GOLDPWALL	10
#define GOLDBUFSIZE	(GOLDHEAD + GOLDFIXED + MAXACTORS * GOLDACTOR + MAXDOORS * GOLDDOOR + GOLDPWALL)
unsigned char	*oo2ref_goldbuf;	/* the last step's record, for the card's -oodump */
unsigned		oo2ref_goldlen;
static unsigned char *bp;
static unsigned	tmp16;
static unsigned long tmp32;

#define put16(v)	(tmp16 = (unsigned)(v), *bp++ = (unsigned char)tmp16, *bp++ = (unsigned char)(tmp16 >> 8))
#define put32(v)	(tmp32 = (unsigned long)(v), put16 (tmp32 & 0xffff), put16 (tmp32 >> 16))

static void room (unsigned n)
{
	if ((unsigned)(bp - oo2ref_goldbuf) + n > GOLDBUFSIZE)
		Quit ("oo2ref: a step's record is larger than the checksum's buffer (GOLDBUFSIZE)");
}

/* The states by address, sorted at the first step, each with its number */
struct goldstate
{
	uintptr_t	addr;
	unsigned	num;
};
static struct goldstate *bystate;

static void sortstates (void)
{
	int i, k;
	struct goldstate s;

	bystate = malloc (oo2ref_nstates * sizeof *bystate);
	if (!bystate)
		Quit ("oo2ref: out of memory for the states");
	for (i = 0; i < oo2ref_nstates; i++)	/* by insertion, once: 305 states */
	{
		s.addr = (uintptr_t)oo2ref_statetab[i];
		s.num = i;
		for (k = i; k > 0 && bystate[k - 1].addr > s.addr; k--)
			bystate[k] = bystate[k - 1];
		bystate[k] = s;
	}
}

static unsigned statenum (statetype *s)
{
	uintptr_t a = (uintptr_t)s;
	int lo = 0, hi = oo2ref_nstates - 1, mid;

	if (!s)
		return 0xffff;
	while (lo <= hi)
	{
		mid = (lo + hi) >> 1;
		if (bystate[mid].addr == a)
			return bystate[mid].num;
		if (bystate[mid].addr < a)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return 0xfffe;                          /* not one of id's named states: shows as a mismatch */
}

#ifdef OO2_HOST
/* make hostunit's check of the binary search (wolf3d -oostates): every state's number is its place in the table,
   NULL is 0xffff, and an address that is no state's is 0xfffe, as the linear search gives. Returns the numbers
   that are wrong. */
unsigned oo2ref_golden_statecheck (void)
{
	int i;
	unsigned bad = 0;
	statetype notone;

	if (!bystate)
		sortstates ();
	for (i = 0; i < oo2ref_nstates; i++)
		if (statenum (oo2ref_statetab[i]) != (unsigned)i)
			bad++;
	if (statenum (NULL) != 0xffff)
		bad++;
	if (statenum (&notone) != 0xfffe)
		bad++;
	printf ("oo2ref: the binary search over %d states, NULL and one that is none: %u wrong\n", oo2ref_nstates, bad);
	return bad;
}
#endif
#else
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
#endif

#if defined OO2_GOLDBUF && defined OO2REF_GOLDEN_DUMP
static int dumpfd = -1;
#endif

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
#if defined OO2_GOLDBUF && !defined OO2_HOST	/* the card: on COM1 */
	*p = 0;
	OO2_GoldenLine (line);
#else
	*p++ = '\r';
	*p++ = '\n';
	write (golden, line, p - line);
#endif
}

static void writestep (void)
{
	objtype *ob;
	int i;

#ifdef OO2_GOLDBUF
	if (!oo2ref_goldbuf)
	{
		oo2ref_goldbuf = malloc (GOLDBUFSIZE);
		if (!oo2ref_goldbuf)
			Quit ("oo2ref: out of memory for the checksum's buffer");
		sortstates ();
	}
	bp = oo2ref_goldbuf + 4;
#else
	crc = 0xfffffffful;
#endif
#if defined OO2REF_GOLDEN_DUMP && !defined OO2_GOLDBUF	/* not in the checksum: the record's actors and doors, for tools/ref/golddiff.py */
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
#ifdef OO2_GOLDBUF
	{
		room (GOLDACTOR);
		putactor (ob);
	}
#else
		putactor (ob);
#endif

	for (i = 0; i < doornum; i++)
	{
#ifdef OO2_GOLDBUF
		room (GOLDDOOR);
#endif
		put16 (doorobjlist[i].action);
		put16 (doorposition[i]);
		put16 (doorobjlist[i].ticcount);
	}

#ifdef OO2_GOLDBUF
	room (GOLDPWALL);
#endif
	put16 (pwallstate);
	put16 (pwallpos);
	put16 (pwallx);
	put16 (pwally);
	put16 (pwalldir);

#ifdef OO2_GOLDBUF
	{
		unsigned n = 0;

		for (ob = player; ob; ob = ob->next)
			n++;
		oo2ref_goldbuf[0] = n & 0xff, oo2ref_goldbuf[1] = n >> 8;
		oo2ref_goldbuf[2] = doornum & 0xff, oo2ref_goldbuf[3] = doornum >> 8;
		oo2ref_goldlen = bp - oo2ref_goldbuf;
	}
#ifndef OO2_HOST
	OO2_GoldenGathered ();					/* the card times the gathering and the CRC apart */
#endif
	crc = OO2_CrcOf (oo2ref_goldbuf + 4, oo2ref_goldlen - 4);
#ifdef OO2REF_GOLDEN_DUMP	/* the same record as the reference's GOLDEN.BIN */
	if (dumpfd < 0)
		dumpfd = open ("GOLDEN.BIN", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	{
		unsigned char len[2];

		len[0] = oo2ref_goldlen & 0xff, len[1] = oo2ref_goldlen >> 8;
		write (dumpfd, len, 2);
		write (dumpfd, oo2ref_goldbuf, oo2ref_goldlen);
	}
#endif
#else
	crc ^= 0xfffffffful;
#endif
#if defined OO2REF_GOLDEN_DUMP && !defined OO2_GOLDBUF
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
#if !defined OO2_GOLDBUF || defined OO2_HOST	/* the card has no file, and measures its own stack */
	if (golden < 0)
	{
		void oo2ref_stack_paint (void);

		oo2ref_stack_paint ();
	}
	if (golden < 0)
		golden = open ("GOLDEN.TXT", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666);
	if (golden < 0)
		Quit ("oo2ref: can't write GOLDEN.TXT");
#endif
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
#if !defined OO2_GOLDBUF || defined OO2_HOST	/* the card has no file, and reports its own stack */
	unsigned oo2ref_stack_depth (void), oo2ref_stack_room (void);

	if (golden >= 0)
		close (golden);
	golden = -1;
#ifdef OO2REF_TIMING	/* the timing log (oo2ref_timing.c) */
	{ void oo2ref_timing_close (void); oo2ref_timing_close (); }
#endif
	printf ("oo2ref: during the demos the stack went %u bytes deep, of %u\n", oo2ref_stack_depth (), oo2ref_stack_room ());
#endif
}

#if defined OO2REF_FRAMES || defined OO2_HOST
/* The frames (oo2ref_frames.c): the demo playing and the step its next line will be */
void oo2ref_golden_where (int *demo, unsigned *step)
{
	*demo = goldendemo;
	*step = goldenstep;
}
#endif
