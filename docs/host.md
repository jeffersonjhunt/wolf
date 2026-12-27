# The host build

The host build (`make host`) is "the port's code, built natively with oocc's widths (16-bit `int`), so the host tests
what the card runs" ([PLAN.md](../PLAN.md), W1). It matches the goldens on every step of id's four demos
(`make goldens`, [reference/README.md](../reference/README.md)). W1 made it; its plan, its steps and the owner's
decisions on its questions are on issue 6.

It rests on a survey of id's code as imported (`wolf3d/WOLFSRC`) and on what spike S4 found
([spikes/golden/README.md](../spikes/golden/README.md)). DOOM's D1 is the model: its host build is id's code with a
headless platform layer (`host/`), compared with its goldens tic for tic by `make hosttest`. Wolfenstein 3D's problem
is the other way round: DOOM was 32-bit code going to a 16-bit machine, and its host was the faithful build. id's
Wolfenstein 3D is 16-bit code, and oocc's widths are close to Borland's, so here the **card** is the faithful build
and the 64-bit host is the one that has to be made to behave.

## What id's code leans on

The game's logic files (WL_ACT1, WL_ACT2, WL_AGENT, WL_STATE, WL_GAME, WL_PLAY) are plain C: no inline assembly,
a few `far` pointers. Everything machine-dependent is in the ID_ libraries, the renderer and the .ASM files:

| File | Lines | Inline `asm` lines | What is the machine's |
| --- | ---: | ---: | --- |
| ID_SD.C, ID_SD_A.ASM | 2367, 526 | 238 | the timer interrupt (which counts TimeCount and plays the sound), the AdLib and SoundBlaster ports, the SB IRQ |
| ID_CA.C | 1767 | 151 | the Huffman decoder (CAL_HuffExpand), `_seg` and huge pointers, file reads |
| WL_DRAW.C, WL_DR_A.ASM | 1403, 739 | 147 | the ray cast (AsmRefresh), FixedByFrac, TransformActor's 32/16 divide, ScalePost, VGA writes |
| ID_VL.C, ID_VL_A.ASM | 1084, 742 | 121 | VGA modes, planes, latches, the palette, 34 port accesses |
| WL_SCALE.C | 733 | 101 | the compiled scalers: x86 machine code built at run time (SetupScaling) |
| ID_VH.C, ID_VH_A.ASM | 547, 110 | 55 | fonts and pictures to planar memory, latches |
| ID_IN.C | 990 | 36 | the keyboard interrupt, the mouse and joystick by interrupt and port |
| ID_PM.C | 1199 | 32 | the page manager: EMS and XMS by interrupt (39 uses of `_AX` and friends) |
| ID_MM.C | 953 | 7 | the memory manager: segments, the near and far heaps, purging and compaction |
| ID_US_1.C, ID_US_A.ASM | 755, 101 | 4 | US_RndT and its table (asm), the text printing |
| WL_ASM.ASM | 67 | | CheckIs386 |
| WL_MENU.C, WL_INTER.C, WL_MAIN.C, WL_DEBUG.C, WL_PLAY.C | | 2 | the mouse by `_AX`/`geninterrupt`, the VR helmet's interrupt and `peek`, the debug keys |

Two more things are the machine's and are easy to miss:

- **Floating point.** BuildTables and CalcProjection (WL_MAIN.C) make the trig and projection tables with `tan`,
  `sin` and `atan`; SetupScaling takes `viewwidth*1.5`. Six places in the game logic call `atan2` at run time, to aim
  projectiles and the death cam (T_Launch, T_SchabbThrow, T_GiftThrow, T_FakeFire, A_StartDeathCam, and
  WL_GAME.C's Died). **oocc has no floating point** (its guide: "float and double have no arithmetic"), so on the
  card the tables have to be made on the host and `atan2` replaced by integer code that gives id's answers.
- **Real time.** The demos run in fixed steps of 4 tics, but the timer interrupt keeps running under them, and the
  sound it plays is read by the logic (below, "Pacing").

## 1. Keeping 16-bit `int` on the host

id's code is written for `int` 16 bits, `long` 32, signed `char`, byte-packed structs and `int`-sized enums
(Borland C++ 3.0). oocc has `int` 16, `long` 32, unsigned `char` (signed with `-j`), byte-packed structs, and
**byte-sized enums where the values fit**. The host (64-bit, arm64 or x86_64) has `int` 32, and on arm64 unsigned
`char` by default.

Where the host's widths change what id's code does:

- **Sizes.** id reads and writes `int`s and enums by `sizeof`: ReadConfig reads CONFIG.WL6 field by field
  (`read(file,&viewsize,sizeof(viewsize))`), the map and file headers are structs of `unsigned`, saved games are
  `sizeof` of structs. With a 32-bit `int` every one of them reads the wrong bytes.
- **Wrapping.** Arithmetic that overflows 16 bits wraps on the 286 and on the card, and doesn't on the host:
  `rndindex`, angles, `unsigned` counters, products like `a*b/c` whose product passes 32,767.
- **Promotion.** On the host an `unsigned short` promotes to a signed `int`, so `u - 1 < 0` can be true there and
  never on the card; a negative 16-bit value compared with an `unsigned` changes meaning.
- **`char`.** The demo's moves are read through `char far *demoptr` (PollControls: `controlx = *demoptr++`), signed
  on Borland. On oocc's unsigned `char` and the arm64 host's, a move left is 255, not -1.
- **Enums.** `boolean` is an enum. On oocc it is one byte; on Borland two. ReadConfig reads four booleans with
  `sizeof` before `viewsize`, so on oocc as it is, **the view size the demos need would be read from the wrong
  bytes**. The host must make the same mistake to catch it: `-fshort-enums`.

**How the host keeps them:** a native build with the widths made 16-bit at build time, and an audit for what that
can't fix (the owner's decision 1 on issue 6, of the four ways weighed there):

- **Build-time rewriting, not committed:** a `tools/` script copies id's files into `build/host/src/`, replacing the
  tokens `int`, bare `unsigned` and `unsigned int` with `int16_t` and `uint16_t`, and `long` and `unsigned long`
  with `int32_t` and `uint32_t` (the host's `long` is 64 bits, and id reads `long`s by `sizeof`: the map headers,
  MAPHEAD's offsets, `fixed`), leaving `char` and the system headers alone (`tools/host16.py`; the owner's decision
  2 of the second round on issue 6, 2026-12-23). id's files stay as they are; the rewrite is mechanical and checked
  by a test that it changed only those tokens. `sizeof`, structs and stores are then 16-bit, as on the card.
- **The compiler flags match oocc's choices:** `-funsigned-char`, as oocc's plain `char` (the owner's decision 2 on
  issue 6: id's code is changed where it needs a sign); `-fshort-enums`, as oocc's enums; `#pragma pack(1)`, as oocc
  and Borland pack.
- **Promotion, the part rewriting can't fix,** is found by an audit: a clang syntax-tree pass (DOOM's
  `tools/audit16/ast16.py` in reverse) that lists every expression whose operands are 16-bit and whose value is
  used at more than 16 bits before it is stored: compared, divided, shifted right, widened to `long`, used as an
  index or passed as a wider argument. Each listed line is reviewed once (a reviewed list, as DOOM's oocheck has)
  and, where the two machines could differ, gets a cast to its 16-bit type in id's code, marked `/* OO-2: */`.
  The cast costs nothing on the card ([audit16.md](audit16.md)).
- **The sanitizer runs:** the host build was also run on the four demos under AddressSanitizer and
  UndefinedBehaviorSanitizer, and under clang's `-fsanitize=implicit-integer-truncation` (`tools/audit16/wraps.sh`),
  which reports every store that wraps. A wrap is fine (the card wraps too); it shows where the audit must look
  hardest. They are run by hand, not by `make audit16` ([audit16.md](audit16.md#the-sanitizer-runs)).
- **oocc's own warnings** on the card build (`-W +port32` and the rest, as DOOM's `make oocheck`) cover what
  the card's compiler sees: a constant that doesn't fit, a narrowing it can see.

This keeps a native build, which can be debugged and is fast enough to run all four demos in every test, and its
16-bit behaviour is checked by the goldens on everything the demos reach and by the audit everywhere else.

## 2. What is replaced, for the host and the OO-2

id's x86 assembly is replaced by C, which is its reference (CLAUDE.md). The replacements go in one platform layer,
shared by the host and the card where the code is the same, and split only at the hardware:

- **`src/port/`, shared:** the C that replaces id's asm and Borland's library, used by both builds.
  - **The ray cast** (AsmRefresh, WL_DR_A): S1's C (`spikes/raycast/ray.c`), taken into the port. S1 matched the card
    against the host; now it is also matched against id's asm, through the goldens (FL_VISABLE, the pickups) and,
    for a sharper check, a per-step CRC of `spotvis` and `wallheight` that the reference writes under a define, as
    TABLES.BIN is written. On the card it is 65816 assembly from W6 (`src/oo2/cast816.s`), with this C as its
    reference (`-oocasttest`: [BUILD.md](BUILD.md)); the host runs the C.
  - **The arithmetic in WL_DRAW.C's asm:** FixedByFrac (sign and magnitude), TransformActor's `idiv` with its
    quotient and remainder, CalcHeight's divide. The reference patch already has each one in C (S4) and the goldens
    pass with them, so they are the starting point. On the card FixedByFrac, the divide and CalcHeight are 65816
    assembly from W6 (`src/oo2/cast816.s`), with these as their C references (`-oocasttest`: [BUILD.md](BUILD.md));
    the host runs the C.
  - **CAL_HuffExpand** and the VGA writes in C, also from the reference patch (S4 checked the decoders against a
    separate Python decoder over all of the data, 186 CRC-32s; S3 did the same on the card).
  - **US_RndT and `rndtable`:** C, with the table taken from ID_US_A.ASM by a `tools/` script at build time and a
    test that its 256 bytes are the asm's.
  - **The tables:** a host tool (`tools/mktables.c`, S1's `mktables.c` made from id's BuildTables and CalcProjection
    with id's `float` and `double`) writes `build/host/gen/tables.c` for every view size. The host and the card both
    use it; `make hostunit` checks view size 15's against the reference's TABLES.BIN entry by entry (the owner's
    decision on #6). SetupScaling's `viewwidth*1.5` is the integer `viewwidth*3/2`, exact for every view width.
  - **`atan2`:** one integer routine for both builds (a table of `atan` over an octant and a 32-bit divide), which
    must give the angle id's float code gives for every input. It is checked two ways: against the reference's own
    answers, logged under a define during the demos; and exhaustively on the host against id's float expression,
    over the deltas a level can produce.
  - **The memory manager (ID_MM)** over a plain heap: MM_GetPtr and the purge and lock levels keep their API; no
    segments, no compaction (MM_SortMem does nothing). The game's logic doesn't read the allocator, so this can't
    move a checksum; the purge levels decide only what is re-read.
  - **The page manager (ID_PM)** over the VSWAP file: pages read on demand into a cache. On the card this is W2's,
    over OODOS's memory; the host's version is the simple one.
  - **The checksums:** the reference's `oo2ref_golden.c`, shared as it is, so the host and the reference write the
    same bytes. It numbers states by the name-sorted list `mkstates.py` makes, which works on any compiler's
    preprocessed output.
- **`src/host/`, the host only:** the headless devices.
  - **Video (ID_VL, ID_VH, the drawing in WL_DRAW and WL_SCALE):** for W1, the calls that put pixels on the screen do
    nothing. The renderer's logic still runs: the ray cast, DrawScaleds' visibility and its pickups, TransformActor.
    W5 and W6 give the host a frame buffer, for the card's pixel tests. From W6 (issue 15) WL_SCALE.C is built too,
    without its compiled code: SetupScaling keeps id's directory and its heights, and the host draws each post and
    each run in C by the compiled scalers' rule (`src/host/view.c`), held to id's own frames (docs/BUILD.md, "The
    reference's frames").
  - **Input (ID_IN):** no key is down and no mouse or joystick is present, so IN_CheckAck never ends a demo; the
    demos' moves come from the demo buffer, in id's own PollControls.
  - **Sound (ID_SD):** see "Pacing" below. The hardware writes (`alOut`, the SB's DMA) do nothing; everything
    the logic can see is kept.
- **`src/oo2/`, the card only:** the same interfaces over OODOS and OOGS, in W2 onwards.

id's files are changed in place, and only as far as the build needs: an `asm` block becomes a call to the C in
`src/port/`, and a Borland call a call to the compat layer, each marked `/* OO-2: why */`. Files that are entirely
the machine's (ID_MM.C, ID_PM.C, ID_VL.C, ID_IN.C, ID_SD.C and the .ASM files: the Makefile's
`HOSTID` lists the rest) are left out of the build and replaced, as DOOM leaves out i_video.c.

## 3. Pacing the headless run

**The clock is virtual.** On the host nothing interrupts. The timer interrupt becomes a C function, `sd_tick()`,
that does what ID_SD_A.ASM's service does at its rate: with AdLib music on (the owner's CONFIG.WL6: AdLib sound,
AdLib music, SoundBlaster digitised sound), the timer runs at 700 Hz; each interrupt steps the music, every 5th
steps the AdLib sound effect (140 Hz), and every 10th adds one to TimeCount (70 Hz). id's busy waits
(ten loops on TimeCount, such as `while (TimeCount<lasttimecount+DEMOTICS);` in PollControls, and the waits for the
vertical blank, the sound to finish and a key) each get a call to the platform's `pl_idle()` in the loop, one line
each. On the host,
`pl_idle()` calls `sd_tick()` once, so time moves only while id's code waits. On the card it waits for OOGS's clock.

**What it models:**

- **Tics.** In a demo each step waits for 4 tics and then sets `TimeCount = lasttimecount + DEMOTICS`, so the logic
  sees exactly 4 tics a step whatever the drawing cost.
- **Input:** the demo buffer, read by id's code (above).
- **The sound the logic reads.** UpdateFace returns early, before its two `US_RndT()` calls, while
  `SD_SoundPlaying() == GETGATLINGSND` (S4, question 1). In the registered game's sound table that sound is an
  AdLib effect, never digitised, so it plays at the 140 Hz service rate and ends when its length runs out. Whether
  it is still playing when UpdateFace looks decides the random index from then on.

**The problem.** The chaingun's sound starts in the draw pass (GetBonus, from DrawScaleds), part way through a
step, and the interrupt keeps counting while the reference draws. So when it ends, counted in steps, depends on how
long the reference's frames took in DOSBox-X: real time that the 4-tic steps hide. If a frame takes more than
4 tics, the next step doesn't wait, and the sound runs on further still. The host's frames take no virtual time. It
will match the reference only if, for every chaingun pickup in the four demos, the sound's end doesn't fall within
the draw time of the step. Nothing else in the logic reads the sound or the real time, as far as S4 and this survey
found: SD_SoundPlaying's other callers only start a sound (ClipMove) or lock memory (MM_SortMem), and the priority
check in SD_PlaySound decides only which sound plays.

**What was found, and the rule.** `make timing` ([reference/README.md](../reference/README.md#the-timing-log)) found
that the sound's timing reaches the logic: in demo 1 the chaingun is picked up at step 1110, and its sound (304
samples, 152 tics, exactly 38 steps) ends in the reference 5 interrupts after UpdateFace looks at step 1148, and
exactly on that look in a model where a step's drawing takes no time. So the port times each sound in game tics (the
owner's decision "1a" on issue 6, 2026-12-23):

- **The sound in game tics.** A sound asked for in a step whose tic is T (`lasttimecount`) starts on tic T + 1 and
  plays 2 samples a tic, so a sound of `len` samples is playing while `TimeCount < T + 1 + ceil(len/2)` and over
  once `TimeCount >= T + 1 + ceil(len/2)`. `tools/ref/timing.py` replays the log by this rule: it agrees with the
  reference at every UpdateFace look in all four demos (the chaingun's sound ends between steps 1148 and 1149, as in
  the reference), so **id's goldens stay as they are**. UpdateFace's look is the only place a demo's logic reads the
  sound (ClipMove's `!SD_SoundPlaying ()` only starts HITWALLSND, PlaySoundLocGlobal's use of SD_PlaySound's answer
  only places a sound, MM_SortMem's only locks memory). The rule and the reference still differ on 23 priority
  decisions about other sounds (which sound is heard: HITWALLSND starting or not, and the like, among them demo 3's
  at step 532; its one at step 473 goes); none involves the chaingun's sound, and none reaches the logic.
- **The demos hold the sound rule only to a window.** The host's sound end can move from 1 tic earlier to 2 tics
  later than the rule puts it without changing any of the four demos. The window is held only by demo 1's chaingun
  sound, the one place the logic reads a sound. `tools/ref/timing.py` checks the rule against the reference's own
  log.
- **The digitised sounds' end, `ceil(len/100)` tics, is the port's own choice.** id's digitised sounds play at
  7 kHz, and the port ends each one after that many tics. No logic reads it: GETGATLINGSND's digitised
  replacement leaves the AdLib sound's SoundNumber, which UpdateFace reads.
