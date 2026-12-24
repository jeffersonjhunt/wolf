/*
 * sound.c: the host's sound, for plan steps 2 and 3 only: SD_'s interfaces with nothing behind them. Plan step 4
 * replaces it with id's ID_SD.C over a virtual clock (sd_tick) and the owner's sound rule (docs/w1-host-plan.md,
 * section 5): until then no sound plays, TimeCount does not move, and the host stops after a demo's step 0.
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

void SD_Startup (void) { AdLibPresent = SoundBlasterPresent = true; }
void SD_Shutdown (void) {}
void SD_Poll (void) {}
void SD_PositionSound (int16_t leftvol, int16_t rightvol) { (void)leftvol, (void)rightvol; }
void SD_SetPosition (int16_t leftvol, int16_t rightvol) { (void)leftvol, (void)rightvol; }
boolean SD_PlaySound (soundnames sound) { (void)sound; return false; }
word SD_SoundPlaying (void) { return 0; }
void SD_StopSound (void) {}
void SD_WaitSoundDone (void) {}
void SD_StartMusic (MusicGroup far *music) { (void)music; }
void SD_MusicOn (void) {}
void SD_MusicOff (void) {}
boolean SD_SetSoundMode (SDMode mode) { SoundMode = mode; return true; }
boolean SD_SetMusicMode (SMMode mode) { MusicMode = mode; return true; }
void SD_SetDigiDevice (SDSMode mode) { DigiMode = mode; }
void SD_StopDigitized (void) {}
void alOut (byte n, byte b) { (void)n, (void)b; }
