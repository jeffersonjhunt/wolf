/*
 * ready.c: the line both builds print once id's start-up (InitGame) is done, OO2_Started's (W2's second pull request,
 * #11). It says what InitGame read and made: the settings ReadConfig read from CONFIG.WL6 (the view size, the sound
 * modes, the controls and the high scores), the page file's header, the digitised sounds' count, the view the view
 * size gave, and a CRC-32 of the tables BuildTables and CalcProjection read from WOLFTAB.BIN. The card's test
 * compares the card's line with the host's (tools/cardcheck.py), so the card is shown to read the same files to
 * the same values.
 */
#include "WL_DEF.H"

extern word NumDigi;			/* ID_SD's (src/port/id_sd.c) */

static uint32_t crc;

static void crcbytes (const void *p, uint32_t n)
{
	const byte *b = p;
	int k;

	while (n--)
	{
		crc ^= *b++;
		for (k = 0; k < 8; k++)
			crc = (crc >> 1) ^ (0xedb88320ul & (0 - (crc & 1)));
	}
}

static uint32_t crcof (const void *p, uint32_t n)
{
	crc = 0xfffffffful;
	crcbytes (p, n);
	return crc ^ 0xfffffffful;
}

void OO2_Ready (void)
{
	uint32_t tables, controls;

	crc = 0xfffffffful;
	crcbytes (finetangent, FINEANGLES/4 * 4l);
	crcbytes (sintable, (ANGLES+ANGLES/4+1) * 4l);
	crcbytes (pixelangle, viewwidth * 2l);
	tables = crc ^ 0xfffffffful;
	crc = 0xfffffffful;
	crcbytes (dirscan, sizeof dirscan);
	crcbytes (buttonscan, sizeof buttonscan);
	crcbytes (buttonmouse, sizeof buttonmouse);
	crcbytes (buttonjoy, sizeof buttonjoy);
	controls = crc ^ 0xfffffffful;
	printf ("wolf: ready %s view %d %dx%d sound %d music %d digi %d mouse %d,%d joystick %d,%d,%d,%d "
		"controls %08lx scores %08lx pages %u,%u,%u sounds %u scale %ld,%ld tables %08lx\n",
		extension, (int)viewsize, (int)viewwidth, (int)viewheight, (int)SoundMode, (int)MusicMode, (int)DigiMode,
		(int)mouseenabled, (int)mouseadjustment, (int)joystickenabled, (int)joypadenabled,
		(int)joystickprogressive, (int)joystickport, (unsigned long)controls,
		(unsigned long)crcof (Scores, sizeof(HighScore) * (uint32_t)MaxScores),
		(unsigned)ChunksInFile, (unsigned)PMSpriteStart, (unsigned)PMSoundStart, (unsigned)NumDigi,
		(long)scale, (long)heightnumerator, (unsigned long)tables);
}
