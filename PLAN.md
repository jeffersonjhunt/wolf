# Wolfenstein 3D for the OO-2: plan

The work in order. Each unit is one branch in its own worktree, taken through the `sdlc` skill's phases
([CLAUDE.md](CLAUDE.md)), and merged by the owner before the next unit starts. "Done" means what the unit's
verification shows, not what was written. Where a unit says *measure*, the number goes in the unit's pull request;
it is reported, never pinned in a test. Where it says *ask*, stop and ask.

The spec is [spec.md](spec.md). Each unit has an issue on the OOCS board, which says where it stands, what it waits
on, and the owner's decisions (CLAUDE.md, "Where work is tracked"). **Nothing is ported yet.**

## The shape of it

The port is the DOOM port's twin, smaller: a port, and **a requirements engine for the OO-2**
([docs/requirements.md](docs/requirements.md)). It runs in software first, and is measured. Then the measurements
say which features the cards and the machine should get next. Wolfenstein 3D's frame splits cleanly between the
three processors (ooap `docs/design.md`, "Game workloads"): the 65816 keeps input and the game, the OO-AP casts the
rays and projects the sprites, and the video card draws the scaled columns.

- **Phase A: software baseline (S1-S3, W0-W11).** A faithful port, playable, with sound, using only what the OO-2
  has today. Its target is the demos syncing and the game playable at a reduced view. Its other product is the
  per-frame profile.
- **Phase B: requirements (P1, P2).** The measurements turn requirements.md's list into numbers. The owner picks
  the features to pursue.
- **Phase C: accelerated (X-units).** The chosen features, as they land in the SDK (or in the emulator, for a
  feature being modelled), each used by the port behind its feature bit, with the demos still syncing.

```
Phase A   S1 S2 S3 ─> W0 ─> W1 ─> W2 ─> W3 ─> W4 (demos sync, headless; logic measured)
                                           ├─> W5 video ─> W6 renderer + profile ─> W7 input ─> playable
                                           └─> W8 effects ─> W9 music ─> W10 menus/saves ─> W11 baseline
Phase B   P1 (profile the scenes) ─> P2 (requirements with numbers) ─> the owner picks
Phase C   X1 DMA frame (O1) ─> X2 stride port (V6) ─> X3 scaled column (V4) ─> X4 OO-AP ray cast ─> X5 pacing (O3) ─> X6 release
```

**The graphics path is open** (the "Open questions for the owner" issue): W5 and W6 either build on OOGS's G1 core
and G2 drawing once they are merged in oogs, or call OODOS's `VID_` functions directly until then and move onto
OOGS as its own unit. Either way the port's video code sits behind one small layer of its own (`src/oo2/`), so the
move is one unit's work. OOGS's G5 (Wolfenstein 3D rendering) is the library's side of W6 and X3-X4; when it
exists, the port uses it rather than its own copy.

## Spikes (before W0, each a throwaway in `spikes/`, results recorded in the unit's issue)

DOOM's spikes already measured C's cost on the 65816, the column loop in assembly, the tile-layer frame buffer and
reading a large file from OOFS (DOOM's `docs/findings.md`). Read them first; the spikes here measure only what is
Wolfenstein 3D's own.

- **S1 — The ray cast in C.** id's ray cast (`WL_DR_A.ASM`'s `AsmRefresh`, with `WL_DRAW.C`'s helpers), written
  in C from its meaning, on a fixed tile map and view, built with oocc.
  - **Measure:** cycles a ray and a frame of 320 rays (the profiler, `tm_ms`).
  - **Done:** its wall heights and texture columns match a host build of the same C on 1,000 random views.
- **S2 — The scaled column.** A 64-texel column scaled to a height, into the tile-layer frame buffer, in C and in
  65816 assembly (id's compiled scalers, done as a loop or as generated 65816 code).
  - **Measure:** cycles a pixel and a full view of walls at three heights.
  - **Done:** each matches the C version's pixels.
- **S3 — Reading the game data.** `VSWAP`'s pages, a map from `GAMEMAPS` (its RLEW and Carmack compression), and a
  picture from `VGAGRAPH` (its Huffman compression), on the card.
  - **Measure:** the read and decompress time of a level's map and of a wall page.
  - **Done:** the decoded bytes' CRCs match the host's.

## W0 — Scaffold

- A `Makefile` modelled on oocs `examples/starter` and DOOM's: `OO2SDK` with the version pinned in the README,
  `cl65 -t oodos -O` with warnings as errors, `make data` (fetches the game data into `private/` and checks it),
  `make card`, `make run`, `make test` and `make clean`.
- `tools/` in `python3 -I`, standard library only where possible.
- `test/wolf.test`: boot, run the program, wait for its ready line.
- **Done:** `make clean test` passes from a fresh clone that has only the SDK and `private/`'s data.

## W1 — Import, the reference build and the host build

- **Commit 1:** id's source (`github.com/id-Software/wolf3d`) copied into its own folder **unchanged**, its licence
  beside it, and THIRD-PARTY.md updated. Every change after that shows as a diff against id's code.
- **The reference build:** id's code, changed only to run headless and print a checksum each tic. id's code is
  16-bit DOS C with x86 assembly, so *ask* with a recommendation: how the goldens are made (for example a reference
  I/O layer built with 16-bit `int` on the host, or the DOS build under an emulator).
- **The host build:** the port's code, built natively with oocc's widths (16-bit `int`), so the host tests what the
  card runs.
- **Done:** the host build matches the goldens on every tic of id's demos (spec, "Verification", 1).

## W2 — Memory, files and code layout on the OO-2

- id's memory manager and page manager over OODOS's memory and files; no `far` or `huge` pointers left.
- id's x86 assembly replaced by C references (the ray cast, the scalers, the low-level video and sound).
- Code banks and the data bank sized, as DOOM's `oo2link` does; the bundle on its own OOFS volume.
- **Done:** the program starts on the card and reads the data to the host's checksums.

## W3 — A level loads on the card

- The first level's map, actors and walls load to the host build's state.
- **Done:** a card test, made from the host build's output, matches the level's state at load and a tic later.

## W4 — Demos sync on the OO-2 (headless)

- id's demos play with no drawing, printing a checksum each tic on COM1, compared with the goldens.
- **Measure:** the logic's tics a second. If the logic can't hold id's rate, *ask*.
- **Done:** every demo matches the goldens, tic for tic, on the card.

## W5 — Video and the 2D screens

- The frame buffer, the flip, the palette and its fades, over OOGS or the `VID_` calls (the open question).
- The title, menus, status bar, intermission and end screens.
- **Done:** pixel checks on the title, the main menu and the status bar pass against the host build's images.

## W6 — The renderer

- The ray cast and the scaled columns from S1 and S2, the doors and push walls, the sprites and the weapon.
- The view size set as in id's game.
- **Measure:** frames a second, and the time in the ray cast, the walls, the sprites and the rest, at three view
  sizes.
- **Done:** a demo's first frame matches the host renderer's image at the sampled points, and a full demo drawn
  finishes. Its frames a second are reported.

## W7 — Input and the main loop

- Keys, the mouse and the gamepad from `in_read` events; tics from `tm_ms` at 70 a second, with id's catch-up.
- **Done:** an `oo2-test` script walks from the first level's start, opens the first door, and checks the player's
  position, which the game prints.
- **The game is playable** at this point. Make an image for the owner.

## W8 — Sound effects

- `tools/` turns the digitised sounds (in `VSWAP`) into a bank of samples and an effect table; the AdLib effects
  are rendered at build time, or wait for an FM synthesiser (spec, "Sound").
- **Done:** the effect counters a demo prints match the host build's.

## W9 — Music

- The AdLib music rendered at build time into streams, as DOOM's D9, or played live if the sound card gains FM.
- **Done:** every song starts at its level, and the counters show it. The owner listens in the Mac app.

## W10 — Menus, saves and settings

- Saves and the configuration file in the bundle's data folder (*ask* where).
- **Done:** a save made mid-level loads and plays on with the same checksums as the uninterrupted run.

## W11 — The software baseline

- The owner plays the first episode's first levels in the Mac app with sound (spec, "Verification", 5).
- A card image for the owner's own use only. **No public release that carries the game data.**

# Phase B: requirements

## P1 — The profile

- A build option that counts cycles per part of the frame: the ray cast, the wall columns, the sprites, the 2D, the
  flip, and the game logic per tic. Three fixed scenes: a level's start, a full demo, and a busy room loaded from a
  save.
- **Done:** each scene's profile is in `docs/profile.md`, and requirements.md's list gets its numbers.

## P2 — Requirements with numbers

- For each requirement: the cycles it would take off each scene, and its expected frames a second. Rank by gain.
- *Ask:* the owner picks which to pursue and in what order.
- **Done:** the owner's picks are recorded in requirements.md, quoted and dated.

# Phase C: accelerated

Each X-unit starts when its capability lands in the SDK (or in the emulator, for a feature being modelled). Each
uses the feature behind its feature bit, keeping the software path; passes the same demo-sync and pixel tests with
the feature on and off; and reports the profile before and after.

- **X1 — The frame by DMA (OODOS O1, oodos#198, OODOS 2.15):** render into a RAM bank and send the frame with
  RECT_WRITE, in place of aperture stores.
- **X2 — The stride port (oo-2#41, V6):** the column loop's stores through the card's auto-stride pixel port.
- **X3 — The scaled-column command (oo-2#42, V4):** one card command a wall or sprite column; the CPU stops drawing
  walls.
- **X4 — The OO-AP's ray cast:** the `RAYCAST` job and the sprite projection on the OO-AP (ooap `docs/design.md`,
  "Game workloads"), when the OO-AP is fitted and the job is built.
- **X5 — Pacing by vertical blank (OODOS O3, oodos#199, OODOS 2.16):** the flip and the frame clock from the vertical
  blank event.
- **X6 — Release:** the owner plays the game at the agreed frame rate, with sound and music.
