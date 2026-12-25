# Spike S4: the golden reference

Issue 10. This spike is the oracle for the whole port. It builds id's Wolfenstein 3D source as released for DOS,
using free tools: gcc-ia16 for the C, and GNU as (binutils-ia16) for id's assembly. It plays id's four demos
headless in DOSBox-X and writes one checksum per logic step of the game state. It then checks that the build plays
the demos the same way as the original WOLF3D.EXE, by comparing the last frame of each demo.

The game data is the owner's, and so is everything made from it: checksum files, videos and screenshots. All of
it stays in `build/`. Only the SHA-256s of the checksum files are committed ([goldens.sha256](goldens.sha256)).

## Results

**The reference plays all four demos to their end in sync with the original WOLF3D.EXE, and its goldens are
reproducible.**

- **Sync.** The last frame of each demo, from the reference and from the owner's WOLF3D.EXE (each recorded by
  DOSBox-X, scaled to 320x200), is identical byte for byte, for all four demos. compare.py samples 1840 points
  over the whole screen (view and status bar), with 64 to 104 distinct colours among them per frame, and none
  differs. The frames show floor 38, 44, 57 and 32 with scores 3900, 13600, 6600 and 5600.
- **How the demos end.** In both programs every demo ends with the player killed (`playstate` 2, `ex_died`),
  before the recorded input runs out. The original does this too, and plays the same way each time round its
  attract loop (its second pass through demo 0 ends on the same frame), so it is how these demos play with this
  data and program, not a fault in the reference.
- **The owner's WOLF3D.EXE is not the exact build the source release makes:** its sign-on screen differs (the
  source's SIGNON.OBJ has another logo). The game logic agrees, as the frames show.
- **Reproducible.** Two clean builds (fetch, patch, build) gave byte-identical WOLFREF.EXEs, and their runs gave
  byte-identical GOLDEN.TXTs: 5394 lines, steps 0..691, 0..1899, 0..1140 and 0..1656 for demos 0 to 3, and each
  demo's end line. The
  SHA-256 is in [goldens.sha256](goldens.sha256).
- **View size.** The demos play at view size 15 (240 columns), from the owner's CONFIG.WL6; the reference runs the
  ray cast and DrawScaleds every step at that size (question 2).
- **The checks can fail.** A one-character fault in the game logic, `shootdelta = viewwidth/12` for `/10` in
  SetViewSize (the gun's aim tolerance, question 1), built the same way: its checksums part from the goldens at
  demo 0 step 176, `sha256sum -c goldens.sha256` fails, every demo ends elsewhere (steps 639, 387, 916, 290), and
  compare.py finds 495 to 695 of the 1840 points different in each last frame and exits 1. The fault was made in
  a throwaway copy of the source and is in no committed file.

## How to run it

The tools run in a container image ([Dockerfile](Dockerfile)): Ubuntu 24.04 with tkchia's gcc-ia16 6.3.0,
libi86, binutils-ia16 and DOSBox-X.

The PPA has packages for amd64 only. On an arm64 host the image runs as `linux/amd64` under the container
runtime's emulation. We chose this over building gcc-ia16 from source on arm64:

- emulation needs no toolchain build of our own;
- it worked first time;
- DOSBox-X still ran at about real speed;
- the emulated runs are deterministic in cycles, so emulation can't change a result.

From the worktree root, with the game data in `private/` (as in every worktree):

```sh
docker build --platform linux/amd64 -t wolf-golden:dev spikes/golden
G=~/.config/sdlc/tools/gate.sh              # the gate lock (the fleet's gate tool), for builds and emulator runs

# Two clean builds: each fetches id's source at the pinned commit, applies oo2ref.patch and builds WOLFREF.EXE.
$G build/golden/b1.log spikes/golden/dk.sh spikes/golden/build.sh build/golden/b1
$G build/golden/b2.log spikes/golden/dk.sh spikes/golden/build.sh build/golden/b2

cmp build/golden/b1/WOLFREF.EXE build/golden/b2/WOLFREF.EXE

# Each plays the four demos headless; the checksums go to <run>/GOLDEN.TXT and the screen to <run>/capture/.
$G build/golden/r1.log spikes/golden/dk.sh spikes/golden/run_ref.sh build/golden/b1/WOLFREF.EXE build/golden/run1 600
$G build/golden/r2.log spikes/golden/dk.sh spikes/golden/run_ref.sh build/golden/b2/WOLFREF.EXE build/golden/run2 600
cmp build/golden/run1/GOLDEN.TXT build/golden/run2/GOLDEN.TXT
(cd build/golden/run1 && sha256sum -c ../../../spikes/golden/goldens.sha256)

# The original WOLF3D.EXE's attract loop, recorded; then each demo's last frame, from both, compared.
$G build/golden/o.log spikes/golden/dk.sh spikes/golden/run_orig.sh 660
spikes/golden/dk.sh python3 -I spikes/golden/tools/lastframes.py build/golden/orig/frames build/golden/orig/capture/*.avi
spikes/golden/dk.sh python3 -I spikes/golden/tools/lastframes.py build/golden/run1/frames build/golden/run1/capture/*.avi
for i in 0 1 2 3; do python3 -I spikes/golden/tools/compare.py build/golden/orig/frames/demo$i.ppm build/golden/run1/frames/demo$i.ppm; done
```

[dk.sh](dk.sh) runs a command in the image. It mounts the worktree at `/w`, and the game data, which is what
`private/` links to, at `/data`, read-only.

The build runs in the container's own `/tmp`. id's includes need a case-sensitive file system, and the bind mount
may not be one.

## What is here

| File | What it is |
|---|---|
| [fetch.sh](fetch.sh) | Clones id's source (github.com/id-Software/wolf3d) at commit `05167784ef009d0d0daefe8d012b027f39dc8541` into a new folder and applies [oo2ref.patch](oo2ref.patch). id's source is not committed here; W1 imports it. |
| [oo2ref.patch](oo2ref.patch) | Every change to id's files. Each one is `#ifdef OO2REF /* OO-2 reference: why */ … #else` followed by id's lines unchanged, so the patch only adds lines. The two exceptions are the `^Z` (end-of-file marks) at the end of VERSION.H and FOREIGN.H, which gcc rejects and which can carry no marker. |
| [build.sh](build.sh), [ref/Makefile](ref/Makefile) | The build: gcc-ia16, `-mcmodel=medium -march=i286` (id's Borland build was medium model, 286). |
| [ref/oo2ref.h](ref/oo2ref.h) | Included first in every file. It maps Borland's `far`, `huge`, `_seg`, `interrupt`, `MK_FP` and friends to gcc-ia16's. |
| [ref/oo2ref_lib.c](ref/oo2ref_lib.c) | The Borland library calls libi86 lacks: `farmalloc`, `farcoreleft`, `coreleft`, `movedata`, `filelength`, `creat` and others. It also has id's inline-assembly helpers (XMS calls, the mouse, DOS reads). |
| ref/*.S | id's .ASM files (TASM IDEAL mode), translated instruction for instruction into GNU as, plus ScalePost and ScaleLine (id's inline assembly in WL_DRAW.C and WL_SCALE.C). |
| [ref/omf2c.py](ref/omf2c.py) | Turns id's two data objects (OBJ/GAMEPAL.OBJ, OBJ/SIGNON.OBJ, in Borland's OMF format) into assembly. |
| [ref/oo2ref_golden.c](ref/oo2ref_golden.c), [ref/mkstates.py](ref/mkstates.py) | The checksums. |
| [run_ref.sh](run_ref.sh), [run_orig.sh](run_orig.sh), [dosbox.conf](dosbox.conf), [tools/vidcap.py](tools/vidcap.py) | The DOSBox-X runs, with video capture started from inside DOS through DOSBox-X's integration device. |
| [tools/lastframes.py](tools/lastframes.py), [tools/compare.py](tools/compare.py) | Find each demo's last frame in a capture, and compare two frames at sampled points. |
| [tools/fptables.py](tools/fptables.py) | Checks whether id's floating-point tables could come out differently under gcc's soft float than under Borland's 8087. |

## The changes to id's code

The changes fall into three kinds.

**(a) To build with gcc-ia16 and a free assembler.** 25 of id's files are touched. Each change keeps id's meaning:

- **id's assembly is in TASM IDEAL mode, which JWasm can't parse.** JWasm's OMF objects also can't be linked by
  the ia16 ELF linker. So the free assembler is GNU as, and each of id's .ASM files was translated instruction for
  instruction into `ref/*.S`. These include the ray caster (WL_DR_A), the random-number table (ID_US_A) and the
  sound interrupts (ID_SD_A).
- **Borland's inline assembly** (`asm …` blocks) was rewritten as C that does the same arithmetic. Examples:
  - FixedByFrac's sign-and-magnitude multiply;
  - TransformActor's 32/16 `idiv`, with its quotient and remainder;
  - CAL_HuffExpand;
  - the VGA writes;
  - FizzleFade's LFSR.

  ScalePost and ScaleLine stay as assembly in `ref/wl_draw_a.S`.

  The C versions of the decoders were checked against a separate Python decoder over all of the game data: 186
  CRC-32s matched.
- **Borland-only syntax:**
  - `_seg` pointers became far pointers, and `(unsigned)segptr` became `FP_SEG(segptr)`;
  - casts used as lvalues became `*(unsigned *)&x`;
  - `T far *a, *b` was split, because gcc applies `__far` to every declarator;
  - the pseudo-registers `_AX`/`geninterrupt` became `int86`.
- **What is left out:**
  - Borland's start-up code (C0.ASM) and long-division helper (H_LDIV.ASM): gcc brings its own.
  - The critical-error handler (`harderr`): libi86 has none. It only matters for a disk error.
  - `jabhack2`: it patched Borland's LDIV@ in memory to work around a 386 bug, and there is no LDIV@ here.

**Where gcc-ia16 differs from Borland underneath.** These did not show as build errors. Each one made the build
hang, crash or play differently, and each is fixed so that the code means what it meant under Borland:

- **ES is callee-saved in gcc-ia16's calling convention; Borland let a routine change it.** gcc keeps values in ES
  across calls (SelectDodgeDir kept `turnaround` there across US_RndT), so a translated routine that changes ES
  must save it. US_RndT, US_InitRndT, AsmRefresh, ScalePost, ScaleLine and VL_ScreenToScreen push and pop ES.
  Before this, demo 0 quit with "Walk: Bad dir" at step 66.
- **gcc-ia16's interrupt functions spill to the stack through the interrupted DS before they load DS.** Borland's
  `interrupt` loaded DS first. SDL_SBService, the SoundBlaster IRQ, did this, and the IRQ can land inside
  ScaleLine, which points DS at a sprite. The demo then froze at step 62. SDL_SBService is now an ordinary
  function, called from an assembly entry (`SDL_SBServiceEntry` in ref/id_sd_a.S) that saves the registers and
  loads DS as Borland's prologue did. A scan of every object for a `ds:[bp]` access found no other compiled
  function doing this (ScaleLine's are id's: there BP points into the sprite, not at a stack frame).
- **Enums.** gcc-ia16 makes enums as small as they fit (`-fshort-enums` is its default); Borland made them ints.
  CONFIG.WL6 is read field by field into enum variables, and the actor and game structs hold enums. The build uses
  `-fno-short-enums`.
- **Structs.** Borland packed structs to bytes; ref/oo2ref.h ends with `#pragma pack(1)` (after the system
  headers), so the structs id reads from files and the ones the checksum walks have Borland's layout.
- **Variables an interrupt changes.** Borland reread a global in every loop; gcc keeps it in a register unless it
  is `volatile`. TimeCount (`while (TimeCount < lasttime+4);` in SDL_CheckSS hung at start-up), LastScan,
  LastASCII, Keyboard, Paused, SoundNumber, SoundPriority, DigiPlaying, alTimeCount and the sound pointers are
  declared `volatile`, in id's headers and files.
- **A table overrun Borland's layout hid.** BuildTables writes `sintable[ANGLES+ANGLES/4]`, one past the end.
  Under Borland that landed in padding; under gcc it overwrote `finetangent[0]`, the straight-ahead ray then never
  hit a wall, and the ray cast wrote `spotvis` over DGROUP. `sintable` has one more entry. No game value changes.
- **The 64 KB data segment.** id's near data and gcc's C library nearly fill DGROUP, and id's memory manager
  (MM_Startup) takes the near heap that is left, so the stack Borland gave 4 KB of has to be reserved. `coreleft`
  (ref/oo2ref_lib.c) keeps 2 KB for it and stops with a message if too little is left. A small `printf` family in
  ref/oo2ref_lib.c replaces newlib's, which brought about 2 KB of locale data. The checksum code keeps its tables
  far.
- **EMS is off in DOSBox-X** (dosbox.conf), for both programs: the original WOLF3D.EXE stops with "PML_MapEMS:
  Page mapping failed" under DOSBox-X's EMS. Both use XMS and conventional memory, which the demos don't depend on.

**(b) Headless.**

- FinishSignon doesn't wait for a key.
- DemoLoop plays the four demos in the attract loop's order (0, 1, 2, 3), then quits. This skips the title,
  credits and high-score screens and their waits.
- id's own timing is kept: the demos' fixed 4-tic steps waiting on the timer, the vertical-blank waits and the
  fades. DOSBox-X runs them as fast as the emulated machine allows. The checksum doesn't depend on any of them (see
  question 1).

**(c) The checksums.** These are [ref/oo2ref_golden.c](ref/oo2ref_golden.c), with three hooks:

- in PlayDemo, before PlayLoop;
- in PlayLoop, after each step;
- in PlayDemo, after PlayLoop.

The checksums go to `GOLDEN.TXT`:

- one line `<demo> <step> <crc32>` per step, plus step 0 before the first one;
- one `<demo> end <steps> playstate <n>` line per demo.

The CRC covers:

- the random index;
- the game state: score, lives, health, ammo, keys, weapons, counts and TimeCount;
- the player and every actor: class, active, state, tics left, flags, x, y, tile, angle, dir, hit points and
  distance;
- every door: action, position and tics;
- the push wall.

An actor's state is numbered by its place in the name-sorted list of id's `statetype` objects, which is made at
build time, so the number means the same in any build. Each field is written as 16 or 32 bits, little-endian.

**"One checksum a tic" is one a step here.** In a demo, id's loop reads one demo command and then runs every actor
for 4 tics at once (`tics = DEMOTICS`). No state exists between those 4 tics.

## Question 1: what of the renderer does the game logic read during a demo?

**Confirmed, with two more effects the brief didn't list.** The draw pass (ThreeDRefresh) runs after the actors
each step, and the next step's logic reads what it left. All of these depend on the view size:

1. **FL_VISABLE** (WL_DRAW.C, DrawScaleds). The ray cast (`AsmRefresh`, WL_DR_A) marks `spotvis` for every tile a
   ray reaches, and the screen has `viewwidth` rays, at the angles in `pixelangle`. An actor is visible when its
   tile, or a neighbour tile that is not a wall, is in `spotvis`, and `TransformActor` gives it a nonzero
   `viewheight` (it is beyond `MINDIST`). The flag is read by:
   - **GunAttack** and **KnifeAttack** (WL_AGENT.C:1144, 1202): only visible actors can be hit;
   - **T_Shoot** (WL_ACT2.C:3547, 3554): an enemy's hit chance on the player is lower when the player can see it.
2. **viewx and transx** (TransformActor, WL_DRAW.C). GunAttack and KnifeAttack take only actors with
   `abs(viewx - centerx) < shootdelta`, and choose the nearest by `transx`. `viewx` depends on `scale`
   (CalcProjection, from `viewwidth`). `centerx = viewwidth/2-1` and `shootdelta = viewwidth/10` are set in
   SetViewSize (WL_MAIN.C:1292). **So the shot tolerance follows the view width: confirmed.**
3. **Actors wake when seen.** DrawScaleds sets `obj->active = true` for every visible actor (WL_DRAW.C:1285). An
   inactive actor in an area the player can't reach doesn't think at all (WL_PLAY.C:1291).
4. **Items are picked up in the draw pass.** For each static object whose tile is in `spotvis`, DrawScaleds calls
   `TransformTile`. If that puts the object within grab range (`nx < TILEGLOBAL && |ny| < TILEGLOBAL/2`), it calls
   `GetBonus` (WL_DRAW.C:1243-1249). So health, ammo, keys, treasure and weapons are taken in the renderer, and only
   when the item's tile was reached by a ray. GetBonus changes the game state, and the bonus flash palette.

It doesn't read anything else, as far as I found:

- `wallheight`, `vislist` and the scalers only draw.
- SetSoundLoc (WL_GAME.C) reads the view's `viewx`/`viewy`, but only to place sound.
- The palette shifts only draw.

**One more input that is not the renderer: the sound device.** UpdateFace (WL_AGENT.C:310) returns early, before
its two `US_RndT()` calls, while `SD_SoundPlaying() == GETGATLINGSND`. So when the chaingun's pickup sound ends,
measured in timer ticks by the sound interrupt, changes the random index. It also depends on the sound mode (no
sound means it never returns early). The demos keep in step with the timer (each step waits for 4 tics), so this is
deterministic given the sound mode. **The goldens are made with the owner's CONFIG.WL6, which selects AdLib
sound.** The port has to match it: the length of the sound in tics while the demo plays.

## Question 2: the view size the demos play at

**PlayDemo does not set the view size.**

- It plays at whatever `viewsize` the game has. That comes from CONFIG.WL6 (ReadConfig), or is 15 when there is no
  config file (`viewsize = 15` in ReadConfig's defaults).
- The owner's CONFIG.WL6 has `viewsize` 15.
- So the demos play at **view size 15**: `viewwidth` 240, `viewheight` 120, `centerx` 119, `shootdelta` 24.

**The goldens must be made, and the port's checks run, at view size 15.** id's original program checks the same
way.

Two consequences follow:

- Players who shrink the view change what the demos do. id's demos are known to desync at other view sizes, which
  is this effect.
- The OO-2 port must compute FL_VISABLE, viewx and the item pickups as if the view were 240 wide, with id's
  `pixelangle` table for 240 rays, whatever it draws. It needs the same answer for every tile a ray reaches.

## Risks to the golden's fidelity

- **Floating point.** BuildTables and CalcProjection make `finetangent`, `sintable` and `pixelangle` with `tan`,
  `sin` and `atan`, then truncate. Borland used the 8087; gcc-ia16 uses soft float, which rounds each step.
  [tools/fptables.py](tools/fptables.py) computes every entry at view size 15. It found that no entry differs
  between an exact intermediate and a rounded one. The closest any entry comes to an integer is `sintable[90]` (a
  relative distance of 6e-13), far beyond a last-place error. The logic also calls `atan2` at run time, in the
  projectile and death-cam aiming (T_Launch, T_SchabbThrow, T_GiftThrow, T_FakeFire, A_StartDeathCam, Died). The
  last-frame comparison covers those as far as the demos use them.
- **Struct and enum layout** follow Borland's (`#pragma pack(1)`, `-fno-short-enums`), above.
- **The C library differs.** gcc's start-up code, `malloc` and DOS calls are newlib/libi86's. The game logic
  calls none of them while a demo plays.
- **Sound.** The goldens depend on the sound mode (question 1). Change CONFIG.WL6 or the DOSBox-X sound cards and
  they change.
- **Order of evaluation.** C leaves it unspecified. The only expressions with two `US_RndT()` calls are in the
  menu's quit prompt (WL_MENU.C:869, 2904), which doesn't run in a demo.

## Measurements

Taken on the runs above: DOSBox-X 2024.03.01, `cycles=fixed 25000`, 386, S3 SVGA, SB16 with OPL2, XMS on, EMS
off ([dosbox.conf](dosbox.conf)).

- **Demo lengths, in logic steps of 4 tics at 70 Hz:** 692, 1900, 1141 and 1657 steps (39.5, 108.6, 65.2 and
  94.7 seconds of game time).
- **Stack:** 554 bytes deep at most during the demos, of 2266 bytes free above the near heap. It is measured by
  painting the stack at the first demo and scanning it at the end (`oo2ref_stack_depth`); the program prints it.
- **Data segment:** `__ebss` is 0xF006 in WOLFREF.MAP: 61446 bytes of DGROUP's 65536 are id's near data, the C
  library's and the checksum's, leaving 4090 for id's near heap and the stack.
- **WOLFREF.EXE** is 263120 bytes.

## Dumping the DOS game's tables (for W1)

DOSBox-X in this image (2024.03.01, the Ubuntu package) has no debugger, so its memory can't be dumped from
outside. The cheap way is from inside: a debug build of the reference that writes the tables to a file right after
`NewViewSize (viewsize);` in InitGame (WL_MAIN.C), with DOS `open`/`write` (stdio's `fopen` fails once MM_Startup
has taken the heap). For example, `pixelangle[0..MAXVIEWWIDTH-1]`, `finetangent[0..FINEANGLES/4-1]`,
`sintable[0..ANGLES+ANGLES/4-1]`, `scale`, `heightnumerator`, `minheightdiv`, `viewwidth` and `viewheight`, each
little-endian, into `TABLES.BIN` in the run folder. The tables are made by id's code under gcc's soft float, which
[tools/fptables.py](tools/fptables.py) found can't differ from the 8087's; to check against the original program
itself, W1 would need a DOSBox-X built with its debugger (`MEMDUMPBIN`).
