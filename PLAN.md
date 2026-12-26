# One Off Wolfenstein: plan

The work in order. Each unit is one branch in its own worktree, taken through the `sdlc` skill's phases
([CLAUDE.md](CLAUDE.md)), and merged by the owner before the next unit starts. "Done" means what the unit's
verification shows, not what was written. Where a unit says *measure*, the number goes in the unit's pull request;
it is reported, never pinned in a test. Where it says *ask*, stop and ask.

The spec is [spec.md](spec.md). Each unit has an issue on the OOCS board, which says where it stands, what it waits
on, and the owner's decisions (CLAUDE.md, "Where work is tracked"); issue 8 is the plan and its decisions of
2026-12-23. Where the port stands is on the board, not here.

## The shape of it

The port is the DOOM port's twin, smaller: a port, and **a requirements engine for the OO-2**
([docs/requirements.md](docs/requirements.md)). It runs in software first, and is measured. Then the measurements
say which features the cards and the machine should get next. Wolfenstein 3D's frame splits cleanly between the
three processors (ooap `docs/design.md`, "Game workloads"): the 65816 keeps input and the game, the OO-AP casts the
rays and projects the sprites, and the video card draws the scaled columns.

- **Phase A: software baseline (S1-S4, W0-W11).** A faithful port, playable, with sound, using only what the OO-2
  has today. Its target is the demos syncing and the game playable at a reduced view. Its other product is the
  per-frame profile.
- **Phase B: requirements (P1, P2).** The measurements turn requirements.md's list into numbers. The owner picks
  the features to pursue.
- **Phase C: accelerated (X-units).** The chosen features, as they land in the SDK (or in the emulator, for a
  feature being modelled), each used by the port behind its feature bit, with the demos still syncing.

```
Phase A   S1 S2 S3 ─> W0 ─┐
          S4 (goldens) ───┴─> W1 ─> W2 ─> W3 ─> W4 (demos sync, headless; logic measured)
                                           ├─> W5 video (G1, G2) ─> W6 renderer (G5) ─> W7 input ─> playable
                                           └─> W8 effects ─> W9 music ─> W10 menus/saves ─> W11 baseline
Phase B   P1 (profile the scenes) ─> P2 (requirements with numbers) ─> the owner picks
Phase C   X1 DMA frame (O1) ─> X3 scaled column (V4) ─> X4 OO-AP ray cast ─> X5 pacing (O3) ─> X6 release
```

**The port is OOGS's test bed, and the two progress in tandem** (the owner, 2026-12-23). The port draws, plays
sound, reads input and paces its frames through OOGS, and never keeps its own copy of something OOGS does;
`src/oo2/` holds only what OOGS doesn't cover (files, memory, the bundle). OOGS comes with the SDK: 0.4.0 carried its
G1 (core) and G2 (drawing) (the owner, 2026-12-23); 0.7.0 adds G3 (DMA transfers), G4 (sound) and G5 (scaled columns)
(issue 53). W1-W4 need no more of it than W0's link. Then:

| The port's unit | Needs from OOGS |
| --- | --- |
| W0 | the library linked as the pinned SDK carries it (`oogs.lib`, `gs.h`; SDK 0.4.0: oogs `99c1a668`) |
| W5 video and 2D | G1 (display, surfaces, transfers) and G2 (drawing) |
| W6 renderer | G5's software path (S2's scaled column is offered to it) |
| W7 input and loop | G1's input and frame clock |
| W8, W9 sound | G4 |
| X1, X3, X4 | G3 (DMA) and G5's hardware paths |

A need the port finds goes on this repo's issue for it, linked to the oogs issue; the owner files the oogs side, and
the port waits rather than writing a stopgap.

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

- **S4 — The golden reference.** id's code as released, built for DOS with gcc-ia16 (C) and a free assembler
  (JWasm or similar), changed only to run headless and print a checksum each tic, run in DOSBox-X, all in a container
  image (the owner, 2026-12-23: "as recommended, no Borland — use gcc-ia16"). It also finds out what of the renderer
  the game logic reads (which actors are visible, and their screen position, for the player's shots) and the view size
  the demos play at.
  - **Done:** the goldens are reproducible (two clean builds, the same checksums); each demo's last frame matches the
    original `WOLF3D.EXE`'s; and what the logic reads from the renderer is listed.

## W0 — Scaffold

- A `Makefile` modelled on oocs `examples/starter` and DOOM's: `OO2SDK` with the version pinned in the README (SDK
  0.4.0, the owner, 2026-12-23), OOGS linked as that SDK carries it (`oogs.lib`; nothing built from oogs's source),
  `cl65 -t oodos -O` with warnings as errors, `make data` (fetches the game data into `private/` and checks it),
  `make card`, `make run`, `make test` and `make clean`.
- `tools/` in `python3 -I`, standard library only where possible.
- A minimal program in `src/`: it starts OOGS and reads the caps, and checks each data file's size where the card puts
  it.
- `test/wolf.test`: boot, run the program, wait for its ready line.
- **Done:** `make clean test` passes from a fresh clone that has only the SDK and `private/`'s data.

## W1 — Import, the reference build and the host build

- **Commit 1:** id's source (`github.com/id-Software/wolf3d`) copied into its own folder **unchanged**, its licence
  beside it, and THIRD-PARTY.md updated. Every change after that shows as a diff against id's code.
- **The reference build:** S4's, which makes the goldens.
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

- id's demos play with no drawing, printing a checksum each tic on COM1, compared with the goldens. The part of the
  renderer that S4 found the logic reads still runs, at the goldens' view size.
- **Measure:** the logic's tics a second. If the logic can't hold id's rate, *ask*.
- **Done:** every demo matches the goldens, tic for tic, on the card.

## W5 — Video and the 2D screens

- The frame buffer, the flip, the palette and its fades, through OOGS's G1 and G2.
- The title, menus, status bar, intermission and end screens.
- **Done:** pixel checks on the title, the main menu and the status bar pass against the host build's images.

## W6 — The renderer

- The ray cast and the scaled columns from S1 and S2, the doors and push walls, the sprites and the weapon; the
  columns through OOGS's G5.
- The view size set as in id's game.
- **Measure:** frames a second, and the time in the ray cast, the walls, the sprites and the rest, at three view
  sizes.
- **Done:** a demo's first frame matches the host renderer's image at the sampled points, and a full demo drawn
  finishes. Its frames a second are reported.

## W7 — Input and the main loop

- Keys, the mouse and the gamepad through OOGS's input; tics at 70 a second from OOGS's clock, with id's catch-up.
- **Done:** an `oo2-test` script walks from the first level's start, opens the first door, and checks the player's
  position, which the game prints.
- **The game is playable** at this point. Make an image for the owner.

## W8 — Sound effects

- `tools/` turns the digitised sounds (in `VSWAP`) into a bank of samples and an effect table; the AdLib effects
  are rendered at build time, or wait for an FM synthesiser (spec, "Sound"). Played through OOGS's G4.
- **Done:** the effect counters a demo prints match the host build's.

## W9 — Music

- The AdLib music rendered at build time into streams, as DOOM's D9, or played live if the sound card gains FM.
- **Done:** every song starts at its level, and the counters show it. The owner listens in the Mac app.

## W10 — Menus, saves and settings

- Saves and the configuration file with id's names (`CONFIG.WL6`, `SAVEGAM0.WL6` to `SAVEGAM9.WL6`) in
  `SYSTEM:/Data/WOLF3D/` (the owner, 2026-12-23), outside the bundle so an update never loses a save.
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

There is no X2. It was the stride port (V6), and it was dropped from this plan by the owner's decision of 2026-12-25,
as likely no gain: generated scalers already store at about 5 cycles a row (issue 8). The other units keep their
numbers.

- **X1 — The frame by DMA (OODOS O1, oodos#198, OODOS 2.14):** render into a RAM bank and send the frame with
  `VID_WRITE` (the video group's interface 6, in OODOS 2.14 and SDK 0.4.0), in place of aperture stores.
- **X3 — The scaled-column command (oo-2#42, V4):** one card command a wall or sprite column; the CPU stops drawing
  walls.
- **X4 — The OO-AP's ray cast:** the `RAYCAST` job and the sprite projection on the OO-AP (ooap `docs/design.md`,
  "Game workloads"), when the OO-AP is fitted and the job is built.
- **X5 — Pacing by vertical blank (OODOS O3, oodos#199, OODOS 2.16):** the flip and the frame clock from the vertical
  blank event.
- **X6 — Release:** the owner plays the game with sound and music at 60 frames a second at full view, the goal, or
  at least 30 (the owner, 2026-12-23).
