/*
 * sums.c: the data sums, on both builds (W2's third pull request, #11; the owner's decision 7). Once id's start-up
 * is done, with -oosums, OO2_Started calls OO2_Sums. It reads all of the game's data through id's own calls, and
 * prints a CRC-32 of each piece as id's code leaves it in memory, one line each:
 *
 *   wolf: sum wall|sprite|sound PAGE LENGTH CRC     each VSWAP chunk, by PM_GetPage
 *   wolf: sum map MAP WIDTH HEIGHT CRC...           each map's MAPPLANES planes, as CA_CacheMap expands them
 *   wolf: sum pic CHUNK LENGTH CRC                  each graphics chunk, by CA_CacheGrChunk: on the card read as
 *                                                   tools/mkvgaexp.py expanded it, on the host by id's Huffman
 *   wolf: sum audio CHUNK LENGTH CRC                each audio chunk, by CA_CacheAudioChunk
 *   wolf: sum settings 0 LENGTH CRC                 the settings' globals once start-up is done (below)
 *   wolf: sums wall N sprite N ... settings N all CRC    the count of each kind, and a CRC of every line above
 *
 * make test compares the card's lines with the host's, entry by entry (tools/sumcheck.py). A chunk this read
 * caches is freed again, and one that id's start-up had cached stays. The CRC is zlib's. Its table is in two
 * halves of 16 bits, so that the 65816 does no 32-bit arithmetic for each byte, and the halves are in a block, off
 * the data bank.
 */
#include "WL_DEF.H"

static uint16_t	*crclo, *crchi;		/* the table's low and high halves, 256 each */
static uint16_t	lo, hi;				/* the CRC so far, inverted */
static uint16_t	all_lo, all_hi;		/* the CRC of the lines */
static word		counts[7];
static char		*kinds[7] = {"wall","sprite","sound","map","pic","audio","settings"};
enum {K_WALL, K_SPRITE, K_SOUND, K_MAP, K_PIC, K_AUDIO, K_SETTINGS};

static void crctable (void)
{
	uint16_t	i, k;
	uint32_t	c;

	crclo = malloc (256 * sizeof *crclo);
	crchi = malloc (256 * sizeof *crchi);
	if (!crclo || !crchi)
		Quit ("OO2_Sums: out of memory");
	for (i = 0; i < 256; i++)
	{
		c = i;
		for (k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xedb88320ul & (0 - (c & 1)));
		crclo[i] = (uint16_t)c;
		crchi[i] = (uint16_t)(c >> 16);
	}
}

static void crcstart (void)
{
	lo = hi = 0xffff;
}

static void crcbytes (const void *p, uint16_t n)
{
	const byte	*b = p;
	byte		i;

	while (n--)
	{
		i = (byte)(lo ^ *b++);
		lo = (uint16_t)((lo >> 8 | hi << 8) ^ crclo[i]);
		hi = (uint16_t)((hi >> 8) ^ crchi[i]);
	}
}

static uint32_t crcend (void)
{
	return ((uint32_t)hi << 16 | lo) ^ 0xfffffffful;
}

static uint32_t crcof (const void *p, uint16_t n)
{
	crcstart ();
	crcbytes (p, n);
	return crcend ();
}

/* A line: printed, counted, and taken into the CRC of all the lines */
static void line (int kind, const char *text)
{
	uint16_t	l = lo, h = hi;

	printf ("wolf: sum %s\n", text);
	lo = all_lo;
	hi = all_hi;
	crcbytes (text, strlen (text));
	all_lo = lo;
	all_hi = hi;
	lo = l;
	hi = h;
	counts[kind]++;
}

static void sum (int kind, unsigned n, const void *p, uint16_t length)
{
	char	text[48];

	sprintf (text, "%s %u %u %08lx", kinds[kind], n, length, (unsigned long)crcof (p, length));
	line (kind, text);
}

/* VSWAP's chunks: the walls, the sprites, then the sounds */
static void pages (void)
{
	word	i;
	int		kind;

	for (i = 0; i < ChunksInFile; i++)
	{
		if (!PMPages[i].offset)		/* a sparse page, which PM_GetPage refuses: its length only */
		{
			char	text[32];

			sprintf (text, "%s %u sparse %u", kinds[i < PMSpriteStart ? K_WALL : i < PMSoundStart ? K_SPRITE
					 : K_SOUND], i, PMPages[i].length);
			line (i < PMSpriteStart ? K_WALL : i < PMSoundStart ? K_SPRITE : K_SOUND, text);
			continue;
		}
		kind = i < PMSpriteStart ? K_WALL : i < PMSoundStart ? K_SPRITE : K_SOUND;
		sum (kind, i, PM_GetPage (i), PMPages[i].length);
	}
}

/* Each map, by CA_CacheMap, into the planes id's code plays on */
static void maps (void)
{
	int		m, plane;
	char	text[80];
	uint32_t	c[MAPPLANES];

	for (m = 0; m < NUMMAPS; m++)
	{
		if (!mapheaderseg[m])		/* a sparse map */
			continue;
		CA_CacheMap (m);
		for (plane = 0; plane < MAPPLANES; plane++)
			c[plane] = crcof (mapsegs[plane], 64*64*2);
		sprintf (text, "map %d %u %u", m, mapheaderseg[m]->width, mapheaderseg[m]->height);
		for (plane = 0; plane < MAPPLANES; plane++)
			sprintf (text + strlen (text), " %08lx", (unsigned long)c[plane]);
		line (K_MAP, text);
	}
}

/* Each graphics chunk, by CA_CacheGrChunk, at the size id's code allocated for it */
static void pics (void)
{
	int		c;
	boolean	was;

	for (c = 0; c < NUMCHUNKS; c++)
	{
		was = grsegs[c] != NULL;
		CA_CacheGrChunk (c);
		if (!grsegs[c])				/* a sparse chunk */
			continue;
		sum (K_PIC, c, grsegs[c], (uint16_t)OO2_BlockSize (&grsegs[c]));
		if (!was)
			UNCACHEGRCHUNK (c);
	}
}

/* Each audio chunk, by CA_CacheAudioChunk: the PC speaker's and the AdLib's sounds, the digitised sounds' places,
   and the music */
static void audio (void)
{
	int		c;
	boolean	was;

	for (c = 0; c < NUMSNDCHUNKS; c++)
	{
		was = audiosegs[c] != NULL;
		CA_CacheAudioChunk (c);
		if (!audiosegs[c])
			Quit ("OO2_Sums: an audio chunk wasn't read");
		sum (K_AUDIO, c, audiosegs[c], (uint16_t)OO2_BlockSize ((memptr *)&audiosegs[c]));
		if (!was)
			MM_FreePtr ((memptr *)&audiosegs[c]);
	}
}

/* The settings' globals as id's start-up leaves them: the high scores, the sound modes, the controls, the view size
   and the mouse's speed. These are the values after ReadConfig's fix-ups (its defaults and the checks of what the
   machine has) and after the SD_Set*Mode calls, not CONFIG.WL6's bytes as read; the ready line shows the same
   values (src/port/ready.c), so this entry adds little to it. */
static void settings (void)
{
	int16_t	w[12];
	byte	*b;
	uint16_t	n, k;

	w[0] = SoundMode;
	w[1] = MusicMode;
	w[2] = DigiMode;
	w[3] = mouseenabled;
	w[4] = joystickenabled;
	w[5] = joypadenabled;
	w[6] = joystickprogressive;
	w[7] = joystickport;
	w[8] = viewsize;
	w[9] = mouseadjustment;
	w[10] = w[11] = 0;
	n = sizeof(HighScore) * MaxScores + sizeof w + sizeof dirscan + sizeof buttonscan + sizeof buttonmouse
		+ sizeof buttonjoy;
	b = malloc (n);
	if (!b)
		Quit ("OO2_Sums: out of memory");
	k = 0;
	memcpy (b + k, Scores, sizeof(HighScore) * MaxScores), k += sizeof(HighScore) * MaxScores;
	for (n = 0; n < 12; n++)	/* each 16 bits, low byte first, whatever the host's order */
		b[k++] = (byte)w[n], b[k++] = (byte)((uint16_t)w[n] >> 8);
	memcpy (b + k, dirscan, sizeof dirscan), k += sizeof dirscan;
	memcpy (b + k, buttonscan, sizeof buttonscan), k += sizeof buttonscan;
	memcpy (b + k, buttonmouse, sizeof buttonmouse), k += sizeof buttonmouse;
	memcpy (b + k, buttonjoy, sizeof buttonjoy), k += sizeof buttonjoy;
	sum (K_SETTINGS, 0, b, k);
	free (b);
}

void OO2_Sums (void)
{
	int		k;
	char	text[160];

	crctable ();
	all_lo = all_hi = 0xffff;
	pages ();
	maps ();
	pics ();
	audio ();
	settings ();
	text[0] = 0;
	for (k = 0; k < 7; k++)
		sprintf (text + strlen (text), "%s %u ", kinds[k], counts[k]);
	lo = all_lo;
	hi = all_hi;
	printf ("wolf: sums %sall %08lx\n", text, (unsigned long)crcend ());
	free (crclo);
	free (crchi);
}
