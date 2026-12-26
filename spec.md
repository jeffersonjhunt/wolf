# One Off Wolfenstein: specification

What the port is, and how we know it works. Where [PLAN.md](PLAN.md) and this file disagree, this file wins and the
plan gets fixed. Where the port stands is on the OOCS board, not here. The owner's decisions of 2026-12-23 are on
this repo's issues 1 ("Open questions for the owner") and 8 (the plan).

## What it is

- **The program:** One Off Wolfenstein, an OODOS bundle (`WOLF3D.APP`, as DOOM's `DOOM.APP`) for OODOS 2.14 or
  later, built with the OO-2 SDK and linked with OOGS, holding the program and what it needs. It plays the game data
  from the card. It finds its bundle by its own path (OODOS 2.14's `PROC_PATH`), and refuses an older
  OODOS with a message saying so (the owner, 2026-12-24, decision 3 on issue 11).
- **The game data:** the registered `.WL6` set, the owner's copy (the owner, 2026-12-23). Its version is confirmed
  against id's source in spike S3; id's source release builds v1.4.
- **Faithful game logic.** The same tics, the same random table and the same actor logic as id's code, so id's
  recorded demos play back exactly. This is the hard requirement, and it is how the port is tested. Some of what the
  logic reads may be set by the draw pass (which actors are visible, and where they are on screen, for the player's
  shots); spike S4 lists it, and the headless build keeps that part of the renderer.
- **The renderer** is id's own algorithm: one ray a view column through the 64×64 tile map, walls as scaled
  64-texel columns, doors and push walls, and scaled sprites clipped by the walls' heights, at 320×200 logical
  resolution. The view size can be set, as in id's game. Cutting features for speed is allowed only as a menu
  option, never in place of the real thing.
- **Sound:** the digitised effects on the sound card's ES5503; the AdLib (FM) effects and music either rendered at
  build time from the game data and played as samples and streams, as DOOM's music is, or played live if the sound
  card gains an FM synthesiser (requirements.md, A1). The PC speaker effects are out of scope.
- **Input:** a USB keyboard (id's default keys), the mouse, and a gamepad if one is fitted.
- **Saves and settings:** id's files (`CONFIG.WL6`, `SAVEGAM0.WL6` to `SAVEGAM9.WL6`) in `SYSTEM:/Data/WOLF3D/`,
  outside the bundle, so an update never loses a save (the owner, 2026-12-23, as DOOM's D10 plans for its saves).
- **Out of scope for 1.0:** Spear of Destiny and its mission packs, user maps, and id's sign-on and order screens'
  DOS-only parts (memory reports, the hardware checks).

## The screen

- **The path:** through OOGS (the owner, 2026-12-23): its G1 core and G2 drawing for the screen and the 2D, its G5
  for the scaled columns, G4 for sound, and its input and timing. The port is OOGS's test bed and the two progress in
  tandem. A need the port finds in OOGS goes on this repo's issue for it, and the port waits for OOGS rather than
  writing its own copy. OOGS reads the card's caps and keeps a software path.
- **The software frame buffer** follows DOOM's as DOOM was built (DOOM's spec, "The screen"): an 8-bit layer of
  320×240 doubled to 640×480, with id's 320×200 centred inside it, each page a linear surface of 320×240 shown as
  OOGS's 256-wide bitmap layer scrolled by 220 rows (the owner's decisions 2 and 3 on the W5 plan, issue 14). id's
  three pages and its latches are four surfaces of the port's, and a page is shown at vertical blank.
- **The palette:** id's 256-colour VGA palette (6 bits a channel), kept as id sets it and rounded to the card's 12
  bits at run time, each channel by one table of `(v·15 + 31) / 63`, until the card has a 24-bit palette. The fades (to black, to red when hit, the flash when a bonus is picked up) are
  palette writes.
- **The 2D screens** (the title, menus, the status bar, intermission and the end screens) are drawn into the same
  buffer by the port's version of id's `VW_`/`VL_` routines. Card commands (FILL, COPY) may replace copies where
  they measure faster.

## Rules of the platform

- **Integers:** id's code was written for 16-bit DOS, where `int` is 16 bits and `long` 32, as they are in oocc. So
  id's widths mostly hold as they are. A value id kept in a `long` (16.16 `fixed`, distances, the tic count) stays
  32-bit.
- **No segmented memory.** id's `far` and `huge` pointers, its memory manager (`ID_MM`) and its page manager
  (`ID_PM`, over `VSWAP`) become OODOS's memory (`mem_alloc` banks) and plain reads of the data files. No object
  over 64 KB; large tables go on the heap or in banks.
- **id's x86 assembly is replaced.** The ray caster (`WL_DR_A.ASM`), the compiled scalers that `WL_SCALE.C` writes
  as x86 code at run time, and the other assembly files each become C first (the reference), then 65816 assembly
  where it measures hot. Each assembly routine keeps its C version, and a test compares the two.
- **Nothing from the game data is committed** (README, "The game data"). Tools read it from `private/` and write
  into `build/`.
- **Requests, not patches:** when the port needs something from OODOS, a card, OOGS or the emulator, it writes a
  request on this repo's issue for the need and stops for the owner (CLAUDE.md, "Where things are").

## Speed

- **The target:** 60 frames a second at full view; 30 is acceptable (the owner, 2026-12-23: "Frame rate goal is
  always 60 but 30 is 'ok'"). It is reached by moving onto the OO-2's new capabilities (PLAN, Phase C): 60 almost
  certainly needs the card's scaled column (V4) and the OO-AP's ray cast. The software baseline (Phase A) reaches
  what it can, at a reduced view by default, and reports it.
- The game logic runs at id's 70 tics a second, whatever the frame rate.

## Verification

1. **Demo sync (the oracle).** A host build of the ported game logic, in plain C with no video or sound, plays id's
   recorded demos and writes one checksum per tic: the player's and every actor's position, angle, state and hit
   points, the doors and push walls, and the random index. The goldens come from a reference build of id's code as
   released, changed only to run headless: built for DOS with gcc-ia16 and a free assembler, run in DOSBox-X, and
   cross-checked against the original program by each demo's last frame (spike S4; the owner, 2026-12-23: "as
   recommended, no Borland — use gcc-ia16"). The OO-2 build plays the same demos and prints its checksums on COM1,
   and `oo2-test` compares them. If any tic differs, the run fails.
2. **Pixels.** `oo2-test`'s `pixel` and `screen` checks on fixed frames: the title, a menu, and a demo's first
   frame at a set view size. The reference images come from the host build's renderer, and the host's 2D screens
   are held in every pixel to id's own VGA code's, the reference build's screens read back from DOSBox-X's VGA (the
   owner's decision 9 on the W5 plan, issue 14). Every check samples points whose colours differ (CLAUDE.md, "What
   verify means here").
3. **Sound.** Tests can't hear. The game counts what it started (effects per id, songs) and prints the counts.
4. **Speed is measured, not pinned:** frames a second and the time spent in each part of a frame, reported in each
   unit's pull request.
5. **Acceptance:** the owner plays the first episode's first levels in the Mac app with sound, then accepts the
   port.
