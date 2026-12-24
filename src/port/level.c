/*
 * level.c: the level mode, on both builds (W3, #12; the owner's decisions on its plan, 2026-12-24).
 *
 *   WOLF3D -oolevel E M     episode E (0 to 5), map M in it (0 to 9): its state at load and a tic later
 *   WOLF3D -oolevel all     E1M1 at load and a tic later, then each of the 60 maps after it at load
 *
 * Once id's start-up is done, OO2_Started calls OO2_Level, which starts a game as the menu does: NewGame (gd_hard,
 * E), the map, then id's own GameLoop. GameLoop sets the level up (ClearMemory, DrawPlayScreen, SetupGameLevel,
 * StartMusic, PM_CheckMainMem, PreloadGraphics, DrawLevel, all headless) and calls OO2_Loaded, which prints the
 * level's state. PlayLoop then runs its first pass with no input: CalcTics waits on the shared virtual clock
 * (src/port/id_sd.c), so tics is 1 on both builds, then the doors, the push wall, each actor and the cast
 * (ThreeDRefresh) run. After it PlayLoop calls OO2_Tic, which prints the state again. With "all", the maps after
 * E1M1 are then set up one after another by the calls GameLoop makes between levels that change the state
 * (StopMusic, ClearMemory, SetupGameLevel, StartMusic, PM_CheckMainMem), each printed at load. The loop skips the
 * intermission, DrawPlayScreen, PreloadGraphics and DrawLevel, and runs no tic or cast on those maps. Then the
 * program ends by the platform's normal end (OO2_Finish).
 *
 * The state is one line for each piece, a CRC-32 (src/port/crc.c) of its fields:
 *
 *   wolf: level MAP PHASE PIECE N BYTES CRC         MAP 0 to 59, PHASE load or tic, N the piece's count
 *
 *   planes       the two map planes as SetupGameLevel leaves them          tilemap, spotvis   as they are
 *   actorat      each tile, 16 bits: a wall's tile or a door's 0x80|n as it is, an actor 0x8000|its index,
 *                anything else 0xfffe (below)
 *   actors       every field of each actor, in the list's order, then lastobj and objfreelist
 *   statics      every field of each static, up to laststatobj
 *   doors        every field of each door and its position, then lastdoorobj and the push wall's fields
 *   areas        areaconnect and areabyplayer
 *   gamestate    every field of gametype                                    globals   the play loop's globals
 *   grcached, audiocached, pages    which graphics chunks, audio chunks and VSWAP pages are in memory
 *   golden       at load only: the golden checksums' own fields and order (reference/oo2ref_golden.c), which
 *                make hostunit compares with demo 0's step 0 on E4M8
 *
 * Every field is written by itself, little-endian, at a fixed width (8 bits for a byte, 16 for an int, unsigned
 * or enum, 32 for a long or fixed), so the two builds' struct layouts and enum sizes don't matter. A pointer is
 * written as a number: an actor as its index in objlist (0xffff for none), a state as its number in id's states
 * sorted by name (the goldens' oo2ref_states.c), a static's visspot as its offset in spotvis. id's stale fields
 * (a door's ticcount, a dressing's itemnumber) are written too: the two builds run the same code.
 *
 * A pointer that is none of those (a state not in the table, an actor outside objlist, a visspot outside spotvis,
 * an actorat entry that is neither a tile nor an actor) is written as 0xfffe, which both builds could write alike,
 * so each is counted too, and after the pieces of each map and phase comes
 *
 *   wolf: level MAP PHASE unknown N                 N such pointers: tools/levelcheck.py fails on any
 *
 * On E1M1 (map 0) each actor, static and door has a line of its own as well, so that a mismatch names it:
 *
 *   wolf: level 0 PHASE actor I class C tile X,Y state S tics T CRC
 *   wolf: level 0 PHASE static I shape S tile X,Y CRC
 *   wolf: level 0 PHASE door I tile X,Y action A CRC
 *
 * and at the end "wolf: levels maps M lines N all CRC": the maps printed, the lines, and a CRC of the lines.
 * make test compares the card's lines with the host's, entry by entry (tools/levelcheck.py). The card also prints
 * the machine time of each part ("wolf: time ..."), a record for the report, never compared.
 */
#ifndef OO2_HOST
#include <os.h>			/* tm_ms: the machine's clock */
#endif
#include "WL_DEF.H"

extern unsigned		rndindex;				/* src/port/us_rnd.c */
extern statetype	*__far oo2ref_statetab[];	/* oo2ref_states.c: id's states sorted by name */
extern int			oo2ref_nstates;
extern int16_t		gotgatgun;				/* WL_AGENT.C's int */
extern objtype		*LastAttacker;
extern int32_t		playerxmove, playerymove;	/* WL_AGENT.C's longs */
extern int16_t		damagecount, bonuscount;	/* WL_PLAY.C's ints */
extern int16_t		objcount;
extern boolean		palshifted;

int		oo2_level = -1;
static boolean	all;
static int		map;						/* the map being printed */
static const char	*phase;

static struct oo2_crc	piece;			/* the piece's CRC so far */
static uint32_t		bytes;				/* and its length */
static struct oo2_crc	lines;			/* the CRC of the lines */
static unsigned		nlines, nmaps;
static byte			rec[MAPSIZE*2];		/* a record's fields, as written: an actor's 58 bytes, a row of actorat */
static uint16_t		recn;

/* ------------------------------------------------------------------------------------------------------------ */
/* The machine time, on the card only */

#ifdef OO2_HOST
#define NOW()	0ul
#else
#define NOW()	tm_ms ()
#endif

static unsigned long	tstart, tloaded, tstate;

static void timeline (const char *what, unsigned long ms)
{
#ifdef OO2_HOST
	(void)what, (void)ms;
#else
	printf ("wolf: time %s %lu ms\n", what, ms);
#endif
}

/* ------------------------------------------------------------------------------------------------------------ */
/* The fields */

static void put8 (unsigned b)
{
	rec[recn++] = (byte)b;
}

static void put16 (unsigned v)
{
	rec[recn++] = (byte)v;
	rec[recn++] = (byte)(v >> 8);
}

static void put32 (uint32_t v)
{
	put16 ((unsigned)v);
	put16 ((unsigned)(v >> 16));
}

/* the record into the piece's CRC */
static void flush (void)
{
	OO2_CrcBytes (&piece, rec, recn);
	bytes += recn;
	recn = 0;
}

static void putbytes (const void *p, uint16_t n)
{
	flush ();
	OO2_CrcBytes (&piece, p, n);
	bytes += n;
}

/* a pointer that is none of the things it should be: counted, and written as 0xfffe */
static unsigned unknowns;

static unsigned unknown (void)
{
	unknowns++;
	return 0xfffe;
}

static unsigned statenum (statetype *s)
{
	int	i;

	if (!s)
		return 0xffff;
	for (i = 0; i < oo2ref_nstates; i++)
		if (oo2ref_statetab[i] == s)
			return i;
	return unknown ();				/* not one of id's named states */
}

static unsigned objnum (objtype *o)
{
	if (!o)
		return 0xffff;
	if (o >= objlist && o < objlist + MAXACTORS)
		return (unsigned)(o - objlist);
	return unknown ();
}

/* ------------------------------------------------------------------------------------------------------------ */
/* The lines */

static void say (const char *text)
{
	printf ("wolf: level %s\n", text);
	OO2_CrcBytes (&lines, text, strlen (text));
	nlines++;
}

static void begin (void)
{
	OO2_CrcStart (&piece);
	bytes = 0;
	recn = 0;
}

static void end (const char *what, unsigned n)
{
	char	text[64];

	flush ();
	sprintf (text, "%d %s %s %u %lu %08lx", map, phase, what, n, (unsigned long)bytes,
			 (unsigned long)OO2_CrcEnd (&piece));
	say (text);
}

/* a record's own line (E1M1 only): its words in clear, then the CRC of its fields as written so far */
static void record (const char *what, unsigned i, const char *clear)
{
	char	text[96];

	if (map != 0)
		return;
	sprintf (text, "%d %s %s %u %s %08lx", map, phase, what, i, clear, (unsigned long)OO2_CrcOf (rec, recn));
	say (text);
}

/* ------------------------------------------------------------------------------------------------------------ */
/* The pieces */

static void actors (void)
{
	objtype	*ob;
	unsigned	n = 0;
	char	clear[48];

	begin ();
	for (ob = player; ob; ob = ob->next, n++)
	{
		put16 (ob->active); put16 (ob->ticcount); put16 (ob->obclass); put16 (statenum (ob->state));
		put8 (ob->flags); put32 (ob->distance); put16 (ob->dir); put32 (ob->x); put32 (ob->y);
		put16 (ob->tilex); put16 (ob->tiley); put8 (ob->areanumber); put16 (ob->viewx); put16 (ob->viewheight);
		put32 (ob->transx); put32 (ob->transy); put16 (ob->angle); put16 (ob->hitpoints); put32 (ob->speed);
		put16 (ob->temp1); put16 (ob->temp2); put16 (ob->temp3); put16 (objnum (ob->next));
		put16 (objnum (ob->prev));
		sprintf (clear, "class %u tile %u,%u state %u tics %d", (unsigned)ob->obclass, ob->tilex, ob->tiley,
				 statenum (ob->state), (int)ob->ticcount);
		record ("actor", objnum (ob), clear);
		flush ();
	}
	put16 (objnum (lastobj));
	put16 (objnum (objfreelist));
	end ("actors", n);
}

static void statics (void)
{
	statobj_t	*st;
	unsigned	i;
	char	clear[40];

	begin ();
	for (st = statobjlist, i = 0; st < laststatobj; st++, i++)
	{
		put8 (st->tilex); put8 (st->tiley);
		put16 (!st->visspot ? 0xffff : st->visspot >= &spotvis[0][0] && st->visspot < &spotvis[0][0] + sizeof spotvis
			   ? (unsigned)(st->visspot - &spotvis[0][0]) : unknown ());
		put16 (st->shapenum); put8 (st->flags); put8 (st->itemnumber);
		sprintf (clear, "shape %d tile %u,%u", st->shapenum, st->tilex, st->tiley);
		record ("static", i, clear);
		flush ();
	}
	end ("statics", i);
}

static void doors (void)
{
	int		i;
	char	clear[40];

	begin ();
	for (i = 0; i < doornum; i++)
	{
		put8 (doorobjlist[i].tilex); put8 (doorobjlist[i].tiley); put16 (doorobjlist[i].vertical);
		put8 (doorobjlist[i].lock); put16 (doorobjlist[i].action); put16 (doorobjlist[i].ticcount);
		put16 (doorposition[i]);
		sprintf (clear, "tile %u,%u action %u", doorobjlist[i].tilex, doorobjlist[i].tiley,
				 (unsigned)doorobjlist[i].action);
		record ("door", i, clear);
		flush ();
	}
	put16 ((unsigned)(lastdoorobj - doorobjlist));
	put16 (pwallstate); put16 (pwallpos); put16 (pwallx); put16 (pwally); put16 (pwalldir);
	end ("doors", doornum);
}

static void actorat_ (void)
{
	int		x, y;
	uintptr_t	v;
	objtype	*o;

	begin ();
	for (x = 0; x < MAPSIZE; x++)
	{
		for (y = 0; y < MAPSIZE; y++)
		{
			o = actorat[x][y];
			v = (uintptr_t)o;
			if (v < 256)
				put16 ((unsigned)v);
			else if (o >= objlist && o < objlist + MAXACTORS)
				put16 (0x8000 | (unsigned)(o - objlist));
			else
				put16 (unknown ());
		}
		flush ();
	}
	end ("actorat", 1);
}

static void gamestate_ (void)
{
	begin ();
	put16 (gamestate.difficulty); put16 (gamestate.mapon); put32 (gamestate.oldscore); put32 (gamestate.score);
	put32 (gamestate.nextextra); put16 (gamestate.lives); put16 (gamestate.health); put16 (gamestate.ammo);
	put16 (gamestate.keys); put16 (gamestate.bestweapon); put16 (gamestate.weapon); put16 (gamestate.chosenweapon);
	put16 (gamestate.faceframe); put16 (gamestate.attackframe); put16 (gamestate.attackcount);
	put16 (gamestate.weaponframe); put16 (gamestate.episode); put16 (gamestate.secretcount);
	put16 (gamestate.treasurecount); put16 (gamestate.killcount); put16 (gamestate.secrettotal);
	put16 (gamestate.treasuretotal); put16 (gamestate.killtotal); put32 (gamestate.TimeCount);
	put32 (gamestate.killx); put32 (gamestate.killy); put16 (gamestate.victoryflag);
	end ("gamestate", 1);
}

static void globals (void)
{
	int		i;

	begin ();
	put16 (rndindex); put16 (mapon); put16 (mapwidth); put16 (mapheight); put16 (playstate); put16 (madenoise);
	put32 (TimeCount); put32 (lasttimecount); put16 (tics); put32 (thrustspeed); put16 (anglefrac);
	put16 (gotgatgun); put16 (facecount); put16 (objnum (LastAttacker)); put16 (objnum (killerobj));
	put16 (plux); put16 (pluy); put32 (viewx); put32 (viewy); put16 (viewangle);
	put32 (frameon); put16 (running); put32 (playerxmove); put32 (playerymove); put16 (damagecount);
	put16 (bonuscount); put16 (palshifted); put16 (controlx); put16 (controly); put16 (objcount);
	put16 (singlestep); put16 (godmode); put16 (noclip); put16 (extravbls); put32 (viewsin); put32 (viewcos);
	flush ();
	for (i = 0; i < NUMBUTTONS; i++)
		put16 (buttonheld[i]), put16 (buttonstate[i]);
	end ("globals", 1);
}

/* which chunks or pages are in memory: one byte each, and how many */
static void cache (void)
{
	int		i;
	unsigned	n;

	begin ();
	for (i = n = 0; i < NUMCHUNKS; i++, flush ())
		put8 (grsegs[i] != NULL), n += grsegs[i] != NULL;
	end ("grcached", n);
	begin ();
	for (i = n = 0; i < NUMSNDCHUNKS; i++, flush ())
		put8 (audiosegs[i] != NULL), n += audiosegs[i] != NULL;
	end ("audiocached", n);
	begin ();
	for (i = n = 0; i < ChunksInFile; i++, flush ())
		put8 (PM_GetPageAddress (i) != NULL), n += PM_GetPageAddress (i) != NULL;
	end ("pages", n);
}

/* The golden checksums' fields, in their order and widths (reference/oo2ref_golden.c's writestep) */
static void golden (void)
{
	objtype	*ob;
	int		i;

	begin ();
	put16 (rndindex);
	put32 (gamestate.score); put16 (gamestate.lives); put16 (gamestate.health); put16 (gamestate.ammo);
	put16 (gamestate.keys); put16 (gamestate.weapon); put16 (gamestate.chosenweapon); put16 (gamestate.bestweapon);
	put16 (gamestate.killcount); put16 (gamestate.secretcount); put16 (gamestate.treasurecount);
	put32 (gamestate.TimeCount);
	flush ();
	for (ob = player; ob; ob = ob->next, flush ())
	{
		put16 (ob->obclass); put16 (ob->active); put16 (statenum (ob->state)); put16 (ob->ticcount);
		put16 (ob->flags); put32 (ob->x); put32 (ob->y); put16 (ob->tilex); put16 (ob->tiley);
		put16 (ob->angle); put16 (ob->dir); put16 (ob->hitpoints); put32 (ob->distance);
	}
	for (i = 0; i < doornum; i++, flush ())
	{
		put16 (doorobjlist[i].action); put16 (doorposition[i]); put16 (doorobjlist[i].ticcount);
	}
	put16 (pwallstate); put16 (pwallpos); put16 (pwallx); put16 (pwally); put16 (pwalldir);
	end ("golden", 1);
}

/* The level's state, every piece, for the map and the phase */
static void state (int m, const char *ph)
{
	int		i;
	unsigned long	t = NOW ();

	char	text[32];

	map = m;
	phase = ph;
	unknowns = 0;
	nmaps += ph[0] == 'l';
	if (ph[0] == 'l')
		golden ();
	begin ();
	for (i = 0; i < MAPPLANES; i++)
		putbytes (mapsegs[i], 64*64*2);
	end ("planes", MAPPLANES);
	begin ();
	putbytes (tilemap, sizeof tilemap);
	end ("tilemap", 1);
	actorat_ ();
	begin ();
	putbytes (spotvis, sizeof spotvis);
	end ("spotvis", 1);
	actors ();
	statics ();
	doors ();
	begin ();
	putbytes (areaconnect, sizeof areaconnect);
	for (i = 0; i < NUMAREAS; i++)
		put16 (areabyplayer[i]);
	end ("areas", NUMAREAS);
	gamestate_ ();
	globals ();
	cache ();
	sprintf (text, "%d %s unknown %u", map, phase, unknowns);
	say (text);
	tstate = NOW () - t;
}

/* ------------------------------------------------------------------------------------------------------------ */
/* The mode */

/* What follows -oolevel: "E M" or "all" */
int OO2_LevelOption (int argc, char **argv)
{
	int		e, m;

	if (argc >= 1 && !strcmp (argv[0], "all"))
	{
		oo2_level = 0;
		all = true;
		return 1;
	}
	if (argc < 2 || strlen (argv[0]) != 1 || strlen (argv[1]) != 1 || !isdigit (argv[0][0])
		|| !isdigit (argv[1][0]))
		return 0;
	e = argv[0][0] - '0';
	m = argv[1][0] - '0';
	if (e > 5)
		return 0;
	oo2_level = e * 10 + m;
	return 2;
}

void OO2_Level (void)
{
	tstart = NOW ();
	OO2_CrcStart (&lines);
	NewGame (gd_hard, oo2_level / 10);
	gamestate.mapon = oo2_level % 10;
	GameLoop ();
	Quit ("OO2_Level: GameLoop returned");
}

/* id's GameLoop, once the level is set up (after DrawLevel) */
void OO2_Loaded (void)
{
	if (oo2_level < 0)
		return;
	tloaded = NOW ();
	state (oo2_level, "load");
	timeline ("load (NewGame to the level set up)", tloaded - tstart);
	timeline ("load's state lines", tstate);
	tloaded = NOW ();
}

/* id's PlayLoop, after each tic (where the goldens take their step) */
void OO2_Tic (void)
{
	int		m;
	unsigned long	t, lo = 0xfffffffful, hi = 0, total = 0;
	char	what[64];

	if (oo2_level < 0 || demoplayback)
		return;
	timeline ("tic (the level set up to the tic done)", NOW () - tloaded);
	state (oo2_level, "tic");
	timeline ("tic's state lines", tstate);
	if (all)
	{
		for (m = 1; m < NUMMAPS; m++)	/* GameLoop's calls between levels, less the drawing (above) */
		{
			t = NOW ();
			StopMusic ();
			ClearMemory ();
			gamestate.episode = m / 10;
			gamestate.mapon = m % 10;
			SetupGameLevel ();
			StartMusic ();
			PM_CheckMainMem ();
			t = NOW () - t;
			state (m, "load");
			sprintf (what, "map %d load", m);
			timeline (what, t);
			total += t;
			if (t < lo)
				lo = t;
			if (t > hi)
				hi = t;
		}
		sprintf (what, "maps 1-%d load lowest %lu highest %lu, total", NUMMAPS - 1, lo, hi);
		timeline (what, total);
	}
	timeline ("the whole level mode", NOW () - tstart);
	printf ("wolf: levels maps %u lines %u all %08lx\n", nmaps, nlines, (unsigned long)OO2_CrcEnd (&lines));
	OO2_Finish ();
}
