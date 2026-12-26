/*
 * id_sd.c: ID_SD's sound model, on the host and the card (docs/host.md, sections 2 and 3; the owner's
 * decision 8 on #11, until W7 and W8 put OOGS in its place). ID_SD.C is the machine's:
 * the timer interrupt, the AdLib's and the SoundBlaster's ports and DMA. This keeps everything of it the game's logic
 * can see, as id's code does it (SD_PlaySound's priorities, SD_SoundPlaying's answer, TimeCount), and nothing that
 * makes a sound.
 *
 * The clock is virtual. sd_tick() is one timer interrupt at 700 Hz (id's rate with AdLib music on): every 10th adds
 * one to TimeCount, 70 a second. It runs only when id's code waits: each of id's busy waits calls pl_idle(), which
 * calls sd_tick() once, on both builds.
 *
 * The sound is timed in game tics (the owner's rule "1a" on #6, 2026-12-23; docs/host.md, section 3): a sound asked
 * for in a step whose tic is T (lasttimecount) starts on tic T + 1 and plays 2 samples a tic (the AdLib service's
 * 140 Hz), so a sound of len samples is over once the clock reaches T + 1 + ceil(len/2). The tics are counted on a
 * clock of the sound's own (sdclock), which TimeCount's resets (PlayLoop's, the menus') don't move, as the
 * interrupt's count in id's game didn't; inside a demo's step, where the logic runs, it is TimeCount's T exactly.
 *
 * Digitised sounds (the SoundBlaster's) don't reach SD_SoundPlaying, so the logic never sees them; their priority
 * decides only which is heard. They are over once the clock reaches T + 1 + ceil(len/100): 7,000 bytes a second
 * (SDL_StartSB's rate), 100 a tic. That rule is the port's own: nothing the logic reads depends on it.
 */
#include "WL_DEF.H"

boolean		AdLibPresent, SoundSourcePresent, SoundBlasterPresent, NeedsMusic, SoundPositioned, DigiPlaying;
SDMode		SoundMode;
SDSMode		DigiMode;
SMMode		MusicMode;
int16_t		DigiMap[LASTSOUND];
longword	TimeCount;
word		NumDigi;
word		_seg *DigiList;

static boolean		SD_Started, nextsoundpos;
static int16_t		LeftPosition, RightPosition;
static soundnames	SoundNumber, DigiNumber;
static word			SoundPriority, DigiPriority;
static memptr		*SoundTable;		/* id's: the cached sounds of the current mode, in audiosegs */
boolean				sqActive;			/* id's: the music is on (nothing reads it until W8 plays it) */
static void			(*SoundUserHook) (void);

static uint32_t		sdclock;			/* tics since start; TimeCount's resets don't move it */
static uint16_t		hack;				/* interrupts since the last tic */
static boolean		soundon;			/* the AdLib or PC sound effect: id's alSound or pcSound */
static uint32_t		soundend;			/* the tic it is over on */
static uint32_t		digiend;

/* OO-2: each set alone: a word chained into the 8-bit enum is a port32 warning from oocc 1.13 (#53) */
#define	SDL_SoundFinished()	{SoundNumber = 0; SoundPriority = 0;}

/* The sound clock's tic for the current step's tic, lasttimecount (WL_DRAW.C) */
static uint32_t steptic (void)
{
	if ((uint32_t)lasttimecount > TimeCount)
		return sdclock;
	return sdclock - (TimeCount - (uint32_t)lasttimecount);
}

/* What has run out by now */
static void sd_update (void)
{
	if (soundon && sdclock >= soundend)
	{
		soundon = false;
		SDL_SoundFinished ();
	}
	if (DigiPlaying && sdclock >= digiend)
	{
		DigiPlaying = false;
		DigiNumber = 0;
		DigiPriority = 0;
		SoundPositioned = false;
	}
}

/* One timer interrupt, at 700 Hz */
void sd_tick (void)
{
	if (++hack < 10)
		return;
	hack = 0;
	TimeCount++;
	sdclock++;
	sd_update ();
	if (SoundUserHook)
		SoundUserHook ();
}

/* id's busy waits: time moves only here. The card's demo timing (src/oo2/demos.c) is told, once, when a demo
   step's wait in PollControls is over: its clock has reached the step's DEMOTICS (4) tics. */
void		(*oo2_polled) (void);

void pl_idle (void)
{
	void	(*p) (void);

	sd_tick ();
	if (oo2_polled && TimeCount >= (uint32_t)lasttimecount + 4)
	{
		p = oo2_polled;
		oo2_polled = NULL;
		p ();
	}
}

void SD_Startup (void)
{
	int16_t i;

	if (SD_Started)
		return;
	SoundUserHook = 0;
	TimeCount = 0;
	SD_SetSoundMode (sdm_Off);
	SD_SetMusicMode (smm_Off);
	/* the reference's machine, DOSBox-X: an AdLib and a SoundBlaster, no Sound Source */
	SoundSourcePresent = false;
	AdLibPresent = true;
	SoundBlasterPresent = true;

	/* SDL_SetupDigi: the digitised sounds' list, VSWAP's last page */
	{
		memptr	list;
		word	far *p,pg;

		MM_GetPtr (&list,PMPageSize);
		p = (word far *)PM_GetPage (ChunksInFile - 1);
		_fmemcpy ((void far *)list,(void far *)p,PMPageSize);
		pg = PMSoundStart;
		for (i = 0;i < PMPageSize / (sizeof(word) * 2);i++,p += 2)
		{
			if (pg >= ChunksInFile - 1)
				break;
			pg += (p[1] + (PMPageSize - 1)) / PMPageSize;
		}
		MM_GetPtr ((memptr *)&DigiList,(uint32_t)(i * sizeof(word) * 2));	/* at most a page: 16 bits hold it */
		_fmemcpy ((void far *)DigiList,(void far *)list,i * sizeof(word) * 2);
		MM_FreePtr (&list);
		NumDigi = i;
		for (i = 0;i < LASTSOUND;i++)
			DigiMap[i] = -1;
	}
	SD_Started = true;
}

void SD_Default (boolean gotit,SDMode sd,SMMode sm)
{
	boolean	gotsd,gotsm;

	gotsd = gotsm = gotit;
	if (gotsd && sd == sdm_AdLib)
		gotsd = AdLibPresent;
	if (!gotsd)
		sd = AdLibPresent ? sdm_AdLib : sdm_PC;
	if (sd != SoundMode)
		SD_SetSoundMode (sd);
	if (gotsm && sm == smm_AdLib)
		gotsm = AdLibPresent;
	if (!gotsm && AdLibPresent)
		sm = smm_AdLib;
	if (sm != MusicMode)
		SD_SetMusicMode (sm);
}

void SD_Shutdown (void)
{
	if (!SD_Started)
		return;
	SD_MusicOff ();
	SD_StopSound ();
	SD_Started = false;
}

void SD_SetUserHook (void (* hook)(void))
{
	SoundUserHook = hook;
}

void SD_Poll (void)
{
	sd_update ();
}

void SD_PositionSound (int16_t leftvol,int16_t rightvol)
{
	LeftPosition = leftvol;
	RightPosition = rightvol;
	nextsoundpos = true;
}

void SD_SetPosition (int16_t leftpos,int16_t rightpos)
{
	if (leftpos < 0 || leftpos > 15 || rightpos < 0 || rightpos > 15 || (leftpos == 15 && rightpos == 15))
		Quit ("SD_SetPosition: Illegal position");
}

void SD_StopDigitized (void)
{
	DigiPlaying = false;
	DigiNumber = 0;
	DigiPriority = 0;
	SoundPositioned = false;
	if ((DigiMode == sds_PC) && (SoundMode == sdm_PC))
		SDL_SoundFinished ();
}

void SD_PlayDigitized (word which,int16_t leftpos,int16_t rightpos)
{
	if (!DigiMode)
		return;
	SD_StopDigitized ();
	if (which >= NumDigi)
		Quit ("SD_PlayDigitized: bad sound number");
	SD_SetPosition (leftpos,rightpos);
	DigiPlaying = true;
	digiend = steptic () + 1 + ((uint32_t)DigiList[(which * 2) + 1] + 99) / 100;
}

void SD_SetDigiDevice (SDSMode mode)
{
	if (mode == DigiMode)
		return;
	SD_StopDigitized ();
	if (mode == sds_SoundBlaster && !SoundBlasterPresent)
	{
		if (!SoundSourcePresent)
			return;
		mode = sds_SoundSource;
	}
	if (mode == sds_SoundSource && !SoundSourcePresent)
		return;
	DigiMode = mode;
}

/* The sound effect starts: SDL_PCPlaySound and SDL_ALPlaySound, timed in tics */
static void startsound (SoundCommon far *s)
{
	soundon = true;
	soundend = steptic () + 1 + (s->length + 1) / 2;
}

boolean SD_SetSoundMode (SDMode mode)
{
	boolean	result = false;
	word	tableoffset = 0;

	SD_StopSound ();
	if ((mode == sdm_AdLib) && !AdLibPresent)
		mode = sdm_PC;
	switch (mode)
	{
	case sdm_Off:
		result = true;
		break;
	case sdm_PC:
		tableoffset = STARTPCSOUNDS;
		result = true;
		break;
	case sdm_AdLib:
		if (AdLibPresent)
		{
			tableoffset = STARTADLIBSOUNDS;
			result = true;
		}
		break;
	}
	if (result && (mode != SoundMode))
	{
		SoundMode = mode;
		SoundTable = (memptr *)&audiosegs[tableoffset];
	}
	return result;
}

boolean SD_SetMusicMode (SMMode mode)
{
	boolean	result = false;

	SD_FadeOutMusic ();
	switch (mode)
	{
	case smm_Off:
		NeedsMusic = false;
		result = true;
		break;
	case smm_AdLib:
		if (AdLibPresent)
		{
			NeedsMusic = true;
			result = true;
		}
		break;
	}
	if (result)
		MusicMode = mode;
	return result;
}

/* id's SD_PlaySound, as it is, less the hardware */
boolean SD_PlaySound (soundnames sound)
{
	boolean		ispos;
	SoundCommon	far *s;
	int16_t		lp,rp;

	sd_update ();
	lp = LeftPosition;
	rp = RightPosition;
	LeftPosition = 0;
	RightPosition = 0;

	ispos = nextsoundpos;
	nextsoundpos = false;

	if (sound == (soundnames)-1)	/* id's -1: soundnames is a byte on oocc and the host */
		return false;

	s = SoundTable ? (SoundCommon far *)SoundTable[sound] : NULL;
	if ((SoundMode != sdm_Off) && !s)
		Quit ("SD_PlaySound() - Uncached sound");

	if ((DigiMode != sds_Off) && (DigiMap[sound] != -1))
	{
		if ((DigiMode == sds_PC) && (SoundMode == sdm_PC))
		{
			if (s->priority < SoundPriority)
				return false;
			soundon = false;
			SD_PlayDigitized (DigiMap[sound],lp,rp);
			SoundPositioned = ispos;
			SoundNumber = sound;
			SoundPriority = s->priority;
		}
		else
		{
			if (DigiPriority && !DigiNumber)
				Quit ("SD_PlaySound: Priority without a sound");
			if (s->priority < DigiPriority)
				return false;
			SD_PlayDigitized (DigiMap[sound],lp,rp);
			SoundPositioned = ispos;
			DigiNumber = sound;
			DigiPriority = s->priority;
		}
		return true;
	}

	if (SoundMode == sdm_Off)
		return false;
	if (!s->length)
		Quit ("SD_PlaySound() - Zero length sound");
	if (s->priority < SoundPriority)
		return false;

	startsound (s);
	SoundNumber = sound;
	SoundPriority = s->priority;
	return false;
}

word SD_SoundPlaying (void)
{
	sd_update ();
	if ((SoundMode == sdm_PC || SoundMode == sdm_AdLib) && soundon)
		return SoundNumber;
	return false;
}

void SD_StopSound (void)
{
	if (DigiPlaying)
		SD_StopDigitized ();
	soundon = false;
	SoundPositioned = false;
	SDL_SoundFinished ();
}

void SD_WaitSoundDone (void)
{
	while (SD_SoundPlaying ())
		pl_idle ();
}

void SD_MusicOn (void)
{
	sqActive = true;
}

void SD_MusicOff (void)
{
	sqActive = false;
}

void SD_StartMusic (MusicGroup far *music)
{
	(void)music;
	SD_MusicOff ();
	if (MusicMode == smm_AdLib)
		SD_MusicOn ();
}

void SD_FadeOutMusic (void)
{
	if (MusicMode == smm_AdLib)
		SD_MusicOff ();
}

/* id's: "DEBUG - not written" */
boolean SD_MusicPlaying (void)
{
	return false;
}

void alOut (byte n,byte b)
{
	(void)n, (void)b;
}
