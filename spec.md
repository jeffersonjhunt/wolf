# Wolfenstein 3D for the OO-2: specification

What the port is, and how we know it works. Where [PLAN.md](PLAN.md) and this file disagree, this file wins and the
plan gets fixed. Nothing is ported yet: the items marked *open* are decisions for the owner, listed on this repo's
"Open questions for the owner" issue.

## What it is

- **The program:** an OODOS bundle (`WOLF3D.APP`, as DOOM's `DOOM.APP`) for OODOS 2.13 or later, built with the
  OO-2 SDK, holding the program and what it needs. It plays the game data from the card.
- **The game data:** *open:* the registered `.WL6` set or the shareware `.WL1` set, and which version (id's source
  release builds v1.4). The code should keep the other set working if it costs nothing.
- **Faithful game logic.** The same tics, the same random table and the same actor logic as id's code, so id's
  recorded demos play back exactly. This is the hard requirement, and it is how the port is tested.
- **The renderer** is id's own algorithm: one ray a view column through the 64×64 tile map, walls as scaled
  64-texel columns, doors and push walls, and scaled sprites clipped by the walls' heights, at 320×200 logical
  resolution. The view size can be set, as in id's game. Cutting features for speed is allowed only as a menu
  option, never in place of the real thing.
- **Sound:** the digitised effects on the sound card's ES5503; the AdLib (FM) effects and music either rendered at
  build time from the game data and played as samples and streams, as DOOM's music is, or played live if the sound
  card gains an FM synthesiser (requirements.md, A1). The PC speaker effects are out of scope.
- **Input:** a USB keyboard (id's default keys), the mouse, and a gamepad if one is fitted.
- **Out of scope for 1.0:** Spear of Destiny and its mission packs, user maps, and id's sign-on and order screens'
  DOS-only parts (memory reports, the hardware checks).

## The screen

- **The path:** *open:* through OOGS (its G1 core and G2 drawing, from oogs) once they are merged, or by direct
  `VID_` calls until then, moving onto OOGS when it lands. Either way the port asks the card's caps and keeps a
  software path.
- **The software frame buffer** follows DOOM's (DOOM's spec, "The screen"): an 8-bit layer of 320×240 doubled to
  640×480, with id's 320×200 inside it, and two frame buffers flipped at vertical blank. Wolfenstein 3D draws mostly
  columns, so the column-major tile layout DOOM uses suits it as well.
- **The palette:** id's 256-colour VGA palette (6 bits a channel), rounded to the card's 12 bits at build time until
  the card has a 24-bit palette. The fades (to black, to red when hit, the flash when a bonus is picked up) are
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

- **The target:** *open:* the frame rate the owner wants at full view (DOOM's is 30 frames a second on E1M1). It is
  reached by moving onto the OO-2's new capabilities (PLAN, Phase C). The software baseline (Phase A) reaches what it
  can, at a reduced view by default, and reports it.
- The game logic runs at id's 70 tics a second, whatever the frame rate.

## Verification

1. **Demo sync (the oracle).** A host build of the ported game logic, in plain C with no video or sound, plays id's
   recorded demos and writes one checksum per tic: the player's and every actor's position, angle, state and hit
   points, the doors and push walls, and the random index. The goldens come from a reference build of id's code
   as released, changed only to run headless; how that reference is built (id's code is 16-bit DOS C) is W1's first
   question. The OO-2 build plays the same demos and prints its checksums on COM1, and `oo2-test` compares them. If
   any tic differs, the run fails.
2. **Pixels.** `oo2-test`'s `pixel` and `screen` checks on fixed frames: the title, a menu, and a demo's first
   frame at a set view size. The reference images come from the host build's renderer. Every check samples points
   whose colours differ (CLAUDE.md, "What verify means here").
3. **Sound.** Tests can't hear. The game counts what it started (effects per id, songs) and prints the counts.
4. **Speed is measured, not pinned:** frames a second and the time spent in each part of a frame, reported in each
   unit's pull request.
5. **Acceptance:** the owner plays the first episode's first levels in the Mac app with sound, then accepts the
   port.
