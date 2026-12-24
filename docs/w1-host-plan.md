# W1's host build: the plan

Issue 6. The host build is "the port's code, built natively with oocc's widths (16-bit `int`), so the host tests
what the card runs" ([PLAN.md](../PLAN.md), W1). It is done when it matches the goldens on every step of id's four
demos (`make goldens`, [reference/README.md](../reference/README.md)). This is the plan for it: nothing of it is
written yet. The owner's decisions on its questions are at the end (section 5).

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
**byte-sized enums where the values fit**. The host (arm64, 64-bit) has `int` 32 and unsigned `char` by default.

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

The options:

1. **Name the widths in id's code, by hand** (S1's way: `w16`, `wu16`, every value stored to its width before it is
   used again). Exact where it is done, but it means touching most of id's arithmetic, which breaks "id's code stays
   recognisable", and nothing finds the places missed.
2. **A forced-include header that redefines `int`** (`#define int short`). It gets the sizes right, but not bare
   `unsigned` (id's `word` and 198 other declarations), and it can't touch promotion. Fragile and incomplete.
3. **Compile with oocc and run in run816**, oocc's own 65816 runner with host file I/O (oocc's `spec/run816-hostio.md`).
   The widths are exact, because it is the card's compiler, but it is not a native build: no sanitizers, no
   debugger, much slower, and the same compiler's bugs on both sides, so it can't catch one.
4. **A native build with the widths made 16-bit at build time, and an audit for what that can't fix** (recommended):
   - **Build-time rewriting, not committed:** a `tools/` script copies id's files into `build/host/src/`, replacing the
     tokens `int`, bare `unsigned` and `unsigned int` with `int16_t` and `uint16_t`, and `long` and `unsigned long`
     with `int32_t` and `uint32_t` (the host's `long` is 64 bits, and id reads `long`s by `sizeof`: the map
     headers, MAPHEAD's offsets, `fixed`), leaving `char` and the system headers alone (`tools/host16.py`; see
     section 5, the decisions of 2026-12-23, second round). id's files stay as they are; the rewrite is mechanical and
     checked by a test that it changed only those tokens. `sizeof`, structs and stores are then 16-bit, as on the
     card.
   - **The compiler flags match oocc's choices:** `-funsigned-char`, as oocc's plain `char` (decision 2: id's code is
     changed where it needs a sign); `-fshort-enums`, as oocc's enums; `#pragma pack(1)`, as oocc and Borland pack.
   - **Promotion, the part rewriting can't fix,** is found by an audit: a clang syntax-tree pass (DOOM's
     `tools/audit16/ast16.py` in reverse) that lists every expression whose operands are 16-bit and whose value is
     used at more than 16 bits before it is stored: compared, divided, shifted right, widened to `long`, used as an
     index or passed as a wider argument. Each listed line is reviewed once (a reviewed list, as DOOM's oocheck has)
     and, where the two machines could differ, gets a cast to its 16-bit type in id's code, marked `/* OO-2: */`.
     The cast costs nothing on the card.
   - **The runtime check:** the demo runs are also built with `-fsanitize=implicit-conversion`, which reports every
     store that wraps. A wrap is fine (the card wraps too); it shows where the audit must look hardest.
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
    TABLES.BIN is written.
  - **The arithmetic in WL_DRAW.C's asm:** FixedByFrac (sign and magnitude), TransformActor's `idiv` with its
    quotient and remainder, CalcHeight's divide. The reference patch already has each one in C (S4) and the goldens
    pass with them, so they are the starting point.
  - **CAL_HuffExpand** and the VGA writes in C, also from the reference patch (S4 checked the decoders against a
    separate Python decoder over all of the data, 186 CRC-32s; S3 did the same on the card).
  - **US_RndT and `rndtable`:** C, with the table taken from ID_US_A.ASM by a `tools/` script at build time and a
    test that its 256 bytes are the asm's.
  - **The tables:** a host tool (`tools/mktables.c`, S1's `mktables.c` made from id's BuildTables and CalcProjection
    with id's `float` and `double`) writes `build/gen/tables.c` for every view size. The host and the card both use
    it; `make hosttest` checks view size 15's against the reference's TABLES.BIN entry by entry (the owner's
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
    W5 and W6 give the host a frame buffer, for the card's pixel tests.
  - **Input (ID_IN):** no key is down and no mouse or joystick is present, so IN_CheckAck never ends a demo; the
    demos' moves come from the demo buffer, in id's own PollControls.
  - **Sound (ID_SD):** see "Pacing" below. The hardware writes (`alOut`, the SB's DMA) do nothing; everything
    the logic can see is kept.
- **`src/oo2/`, the card only:** the same interfaces over OODOS and OOGS, in W2 onwards.

id's files are changed in place, and only as far as the build needs: an `asm` block becomes a call to the C in
`src/port/`, and a Borland call a call to the compat layer, each marked `/* OO-2: why */`. Files that are entirely
the machine's (ID_MM.C, ID_PM.C, ID_VL.C, ID_IN.C, and the .ASM files) are left out of the build and replaced, as
DOOM leaves out i_video.c.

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

**What to do about it, first:** find out, before writing the host. Under a define, the reference logs for each step
the interrupt count when the step's logic starts and how late the step's wait found TimeCount, and logs each
`SD_PlaySound (GETGATLINGSND)` and each early return in UpdateFace with its interrupt count. That says whether the
demos pick up the chaingun at all, and how close the sound's end comes to an edge.

- If the demos never pick it up, or the end is never near an edge, the zero-time model is exact for the goldens.
- If one is near an edge, the host needs a model of the reference's drawing time: the simplest is a fixed number of
  interrupts charged per step, taken from the log. That is a fit to DOSBox-X's 386 at 25,000 cycles, not id's game.
  The card meets the same problem in W4 with its own drawing time (question 3).

## 4. The steps, in order

Sizes are rough: S is a day or less, M a few days, L a week or more.

1. **(S) The reference's timing log** (section 3), under a define, in a separate run of `make goldens` so the goldens
   stay as they are. It decides how much of step 6 is needed.
2. **(S) `make host` builds nothing but the skeleton:** the build-time rewrite into `build/host/src/` and its test,
   the compat header (`far`, `huge`, `_seg`, `near`, `interrupt` to nothing; MK_FP, FP_SEG and FP_OFF for the few
   places that use them; Borland's library: `farmalloc`, `_fmemcpy`, `movedata`, `filelength`, `itoa`, `findfirst`,
   `getvect`/`setvect`, `inportb`/`outportb`, `peek`), and the link of id's logic files with stubs. Done when it
   links.
3. **(M) `src/port/`'s replacements:** the ray cast from S1, the WL_DRAW arithmetic and CAL_HuffExpand from the
   reference patch, US_RndT, the generated tables and their check against TABLES.BIN, `atan2` with its exhaustive
   test, and the memory and page managers. Each with its test against its reference. Done when the host loads
   demo 0's level and its step 0 matches the golden.
4. **(M) `src/host/`'s devices and the clock:** the headless video, input and sound, `sd_tick()` and the `pl_idle()`
   calls in id's waits. Done when all four demos run to their end.
5. **(M) The audit:** the clang pass, the sanitizer run, the reviewed list, and the casts it calls for. It can run
   alongside step 4.
6. **(S-M) `make hosttest`:** the four demos, each compared with the goldens step by step, failing at the first step
   that differs and saying which fields of the state differ (the reference's `OO2REF_GOLDEN_DUMP` bytes, written by
   both). Then the planted faults: one in the logic, one in the tables, one in the sound model, each caught.

About three to four weeks in all, most of it in steps 3 to 5.

**Where it could go wrong:**

- **The sound timing** (section 3): the one place where the reference's real time reaches the logic.
- **`atan2`:** the reference's answers come from newlib's soft-float `atan2`, rounded to a `float`, then scaled
  and truncated. An integer version has to agree at every boundary the game can reach; and the host build itself
  has to call the integer version, not the host's libm, or it would not be what the card runs.
- **Promotion differences the demos don't reach:** the goldens catch only what the demos exercise. The audit is the
  only check on the rest, and it is only as good as its review.
- **The reference's own differences from Borland** that the goldens hide: S4 fixed the ones that showed (ES saved,
  `volatile`, enum size, packing, the `sintable` overrun). The port must keep the same fixes: `sintable` one longer,
  and the overrun written.
- **Uninitialised or out-of-bounds reads** that Borland's layout made harmless (the `sintable` overrun was one). The
  host runs under AddressSanitizer as well, once, to find the others.
- **Byte-sized enums on oocc** (section 1): beyond ReadConfig, every struct holding an enum changes size on the
  card, saved games among them (W10). The host with `-fshort-enums` shows the same layout as the card.

## 5. The owner's decisions

The owner, 2026-12-23, on wolf issue 6: **"L1 yes, L2 yes, 1-6 as recommended"**. L1 and L2 were about the import
(THIRD-PARTY.md). For the six questions below, "as recommended" took the coordinator's recommendation, which
differs from this plan's own on question 2 only; each decision is given under its question.

1. **How the host keeps 16-bit `int`:** a native build with id's `int` and `unsigned` rewritten to 16-bit types at
   build time, oocc's `char` and enum choices as compiler flags, and a clang audit plus a sanitizer run for promotion
   (section 1, option 4), or one of the others?
   **Decided: option 4.** It keeps id's files as they are, and the host stays a native build that can be debugged and
   run in every test; run816 (option 3) stays in mind as a second check, but it shares the card's compiler and so
   can't catch that compiler's mistakes.
2. **Plain `char`:** build the port with oocc's `-j` (signed, as Borland's), or keep oocc's unsigned `char` and change
   id's code where it needs a sign?
   **Decided: oocc's unsigned `char` on the card, `-funsigned-char` on the host, and id's code changed where it needs
   a sign** (the demo's moves in PollControls, at least, read through `char far *demoptr`), each change marked
   `/* OO-2: */`, as DOOM did. DOOM found that the SDK's C library is built for an unsigned `char`, so oocc's `-j`
   can't be used. The audit (section 1) and the goldens find the places that need a sign: any `char` compared with,
   or widened into, a signed value.
3. **If the sound timing matters** (section 3, found by step 1): model the reference's drawing time on the host
   with a fixed charge a step, or time the sound in game tics in the port and the reference?
   **Decided: find out first (step 1); if it matters, time the sound in game tics in both the port and the reference
   (one change under a define in the reference patch), and make new goldens.** That keeps the demos in sync on the
   card whatever its drawing costs; the goldens are then one step away from id's exact behaviour, which the owner
   accepted.
4. **The enum size on oocc:** fix each `sizeof` read and write of an enum in id's code, or ask oocc for an option that
   makes enums `int`-sized?
   **Decided: ask oocc for the option, and fix ReadConfig and WriteConfig in id's code meanwhile.** The need is
   requirement C1 in [requirements.md](requirements.md) ("The compiler"), for the owner to file in oocc.
5. **The tables on the card:** made on the host for every view size and built into the program, or computed on the
   card by integer code?
   **Decided: made on the host** by `tools/mktables.c`. `pixelangle` for all of id's view sizes (4 to 19 in its menu,
   and 20) is about 6.5 KB, and `finetangent` and `sintable` 5.4 KB; the check against TABLES.BIN covers them, and the
   card has no floating point.
6. **How much of the renderer the W1 host draws:** nothing, or a frame buffer from the start?
   **Decided: nothing in W1.** The pixel calls are stubs and the renderer's logic runs; the frame buffer is W5's and
   W6's, and the goldens don't depend on pixels.

### What step 1 found, and the second round (2026-12-23)

`make timing` (step 1, [reference/README.md](../reference/README.md#the-timing-log)) found that the sound's timing
reaches the logic: in demo 1 the chaingun is picked up at step 1110, and its sound (304 samples, 152 tics, exactly
38 steps) ends in the reference 5 interrupts after UpdateFace looks at step 1148, and exactly on that look in a
model where a step's drawing takes no time. The owner, 2026-12-23, on wolf issue 6: **"1a, 2 and 3 as
recommended"**:

1. **(1a) The sound in game tics.** The port times each sound in game tics: a sound asked for in a step whose tic
   is T (`lasttimecount`) starts on tic T + 1 and plays 2 samples a tic, so a sound of `len` samples is playing while
   `TimeCount < T + 1 + ceil(len/2)` and over once `TimeCount >= T + 1 + ceil(len/2)`. `tools/ref/timing.py`
   replays the log by this rule: it agrees with the reference at every UpdateFace look in all four demos (the
   chaingun's sound ends between steps 1148 and 1149, as in the reference), so **id's goldens stay as they are**.
   UpdateFace's look is the only place a demo's logic reads the sound (ClipMove's `!SD_SoundPlaying ()` only
   starts HITWALLSND, PlaySoundLocGlobal's use of SD_PlaySound's answer only places a sound, MM_SortMem's only
   locks memory). The rule and the reference still differ on 23 priority decisions about other sounds (which sound
   is heard: HITWALLSND starting or not, and the like, among them demo 3's at step 532; its one at step 473 goes);
   none involves the chaingun's sound, and none reaches the logic.
2. **`long` is rewritten too:** `long` and `unsigned long` become `int32_t` and `uint32_t` in the build-time rewrite
   (section 1).
3. **`postsource`'s high word holds the page number** (WL_DRAW.C's Hit routines), not a segment, which the port
   has none of; ScalePost takes the page by `PM_GetPage`. **For W5 and W6**, whose ScalePost draws.

### What steps 4 to 6 found, and the review round (2026-12-23)

The owner, 2026-12-23, on wolf issue 6: **"as recommended"**:

1. **The demos hold the sound rule only to a window.** The host's sound end can move from 1 tic earlier to 2 tics
   later than rule 1a puts it without changing any of the four demos. The window is held only by demo 1's chaingun
   sound, the one place the logic reads a sound. Rule 1a stays as decided: `tools/ref/timing.py` checks it against
   the reference's own log. **The sound model's planted fault is the rate:** `T + 1 + len` in place of
   `T + 1 + ceil(len/2)`, which `make hosttest` catches at demo 1 step 1149.
2. **The digitised sounds' end, `ceil(len/100)` tics, is the port's own choice.** id's digitised sounds play at
   7 kHz, and the port ends each one after that many tics. No logic reads it: GETGATLINGSND's digitised
   replacement leaves the AdLib sound's SoundNumber, which UpdateFace reads.
3. **`make clean` stays a full clean:** it takes the goldens with it, and `make hostunit` and `make hosttest` then
   ask for `make goldens` and `make golddump` to be run, under the gate.
