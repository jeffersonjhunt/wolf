/*
 * input.c: the headless input, on the host and the card (the owner's decision 8 on #11, until W7): no key is down,
 * and there is no mouse or joystick, so IN_CheckAck never ends a demo; the demos' moves come from the demo buffer,
 * in id's own PollControls (docs/w1-host-plan.md, section 2).
 */
#include "WL_DEF.H"

boolean		Keyboard[NumCodes], MousePresent, JoysPresent[MaxJoys], Paused;
char		LastASCII;
ScanCode	LastScan;
KeyboardDef	KbdDefs = {0x1d,0x38,0x47,0x48,0x49,0x4b,0x4d,0x4f,0x50,0x51};
JoystickDef	JoyDefs[MaxJoys];
ControlType	Controls[MaxPlayers];
Demo		DemoMode = demo_Off;
byte _seg	*DemoBuffer;
word		DemoOffset, DemoSize;

void IN_Startup (void) {}
void IN_Shutdown (void) {}
void IN_ClearKeysDown (void) { LastScan = sc_None; LastASCII = key_None; memset (Keyboard, 0, sizeof Keyboard); }
void IN_ReadControl (int16_t player, ControlInfo *info) { (void)player; memset (info, 0, sizeof *info); info->dir = dir_None; }
void IN_GetJoyAbs (word joy, word *xp, word *yp) { (void)joy; *xp = *yp = 0; }
void INL_GetJoyDelta (word joy, int16_t *dx, int16_t *dy) { (void)joy; *dx = *dy = 0; }
void IN_SetupJoy (word joy, word minx, word maxx, word miny, word maxy)
{ (void)joy, (void)minx, (void)maxx, (void)miny, (void)maxy; }
byte IN_JoyButtons (void) { return 0; }
byte IN_MouseButtons (void) { return 0; }
void IN_StartAck (void) {}
boolean IN_CheckAck (void) { return false; }
void IN_Ack (void) {}
/* IN_UserInput waits delay tics for a key, as id's: no key comes, so it waits them all */
boolean IN_UserInput (longword delay)
{
	longword lasttime = TimeCount;

	while (TimeCount - lasttime < delay)
		pl_idle ();
	return false;
}
char IN_WaitForASCII (void) { return key_Escape; }
