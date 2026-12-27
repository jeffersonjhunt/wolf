# Wolfenstein 3D as an OO-2 requirements engine

Wolfenstein 3D is a smaller, older workload than DOOM, deterministic and well understood. Its frame is one ray a
column through a tile map, then a scaled column a wall slice and a scaled sprite an actor, with no floor or ceiling
textures and no lighting. This document lists what the cards and the machine could add for it, and what each would
gain. The gains start as estimates; P1's profile replaces them with measurements (PLAN, Phase B). **Nothing here is
decided by this repo:** each need goes on this repo's issue for it and stops for the owner, who files or updates the
issue in the other repo.

The feature names (V1, V4, V6, O1, O3) are the OOGS work packet's (oocs issue 33, the owner's decisions of
2026-12-21), not DOOM's `docs/requirements.md` numbering, which is its own.

## How a requirement is proven

As DOOM's: measure the software baseline on fixed scenes; model the feature in the emulator (ooe-6502), where a new
card command is days of work rather than an RTL change; use it behind its feature bit, keeping the software path;
measure again. Only a feature that proved itself goes on to the card's spec and its hardware.

## Where the frame goes (to be replaced by measurement)

| Part of the frame | What it does | Who could take it |
| --- | --- | --- |
| **The ray cast** | one ray a view column (320 at full view) stepping through the 64×64 tile map, a divide a column for the height. In software, 65816 assembly from W6 (`src/oo2/cast816.s`) calling id's C Hit routines: `AsmRefresh` took 164.6 ms a frame over demo 0 at view size 15 (240 columns), against 221.8 ms in C (W6's second pull request, issue 15: measured by the card's clock, `tm_ms`, around each `AsmRefresh` call in two timing builds at `9e0ae0f`, one calling the assembly and one the C, neither committed; comment 9642 on issue 15 gives the run); most of what was left was id's C after the trace. **With `CalcHeight`, `FixedByFrac` and the divide in assembly too** (W6's `CalcHeight` pull request, issue 15), the cast takes 120.9 ms a frame over demo 0 at size 15, against 165.0 ms before them in the same measure: a timing build, not committed, that runs each frame's walls again, timed by `tm_ms` and summed over the 691 frames, whole and in parts. Of the 120.9 ms, the trace is 53.6, `CalcHeight` 47.7 (2,033 cycles a ray, from 3,931), `ScalePost` 8.4 and the rest of the Hit routines 11.2 | the OO-AP's `RAYCAST` job: the whole frame in one job |
| **Wall columns** | a 64-texel column scaled to the wall's height, a pixel at a time | the video card's scaled-column command (V4) |
| **Sprites** | rotate each actor into view, project it, clip it by the walls' heights, draw its scaled columns. In software (W6's `DrawScaleds` pull request, issue 15: the plan in comment 9959), the transforms' arithmetic, the actors' nine-tile test, the statics' loop, the sort's search and the `spotvis` clear are 65816 assembly (`src/oo2/cast816.s`); over demo 0 at view size 15, measured as the plan was (a timing build, not committed, `tm_ms` around each part in play and each part run again alone after each frame, summed over the 691 frames), the statics' loop takes 8.6 ms a frame (12.4 before: `TransformTile` 5.1, 5,600 cycles a call, from 7,300; the loop itself 3.0, from 5.0), the actors' 7.8 (11.1: the nine-tile test 4.6, 322 cycles an actor, from 600; `TransformActor` 2.8, 5,700 cycles a call, from 7,400), the sort 1.2 (4.6) and the clear 1.5 (3.0); `ScaleShape` is still id's C, 21.7 ms. The demo's record gives the frame's cast, walls and all, as 180.9 ms a frame, from 192.8 | projection on the OO-AP (`VFXMUL`, `VFXRECIP`); the columns by V4 |
| **Floor and ceiling** | two solid colours | a card FILL, today |
| **2D: status bar, menus, fades** | copies and palette writes, a few a frame | today's card commands and the palette |
| **Moving the frame** | 320×200 bytes into the card's memory | by DMA from a RAM bank (O1) instead of aperture stores |
| **Pacing** | the flip and the frame clock | the vertical blank as an event (O3) |
| **Game logic** | 70 tics a second, tile-based movement and sight checks, little math | stays on the 65816 |

## The video card (oo-2)

| # | Issue | Feature | What the port gains |
| --- | --- | --- | --- |
| **V1** | oo-2 issue 39 | The card's memory to 32 MB | Every wall page, sprite and picture resident on the card for the whole game, loaded once, so V4 can draw from card memory with no per-frame upload. |
| **V4** | oo-2 issue 42 | **The scaled-column command:** one command a wall or sprite column, a texture column scaled to a height | The wall and sprite drawing leaves the CPU: a few bytes of command a column instead of up to 200 pixel stores. Named for this game in ooap's plan. The largest single gain expected. |
| **V6** | oo-2 issue 41 | **The auto-stride pixel port** (and the colormap port, which this game doesn't need) | A faster software column loop before V4: each store writes a pixel and steps down a column. Estimated at about half the cycles a column pixel (oo-2 issue 41's estimate). **Not in the port's plan:** its unit, X2, was dropped by the owner's decision of 2026-12-25, as likely no gain over generated scalers (issue 8). |

## OODOS

| # | Issue | Feature | What the port gains |
| --- | --- | --- | --- |
| **O1** | oodos issue 198 (closed) | **RECT_WRITE and RECT_READ from program memory, by DMA:** `VID_WRITE` and `VID_READ`, the video group's interface 6, in OODOS 2.14 (SDK 0.4.0's `os.h`) | The software renderer draws into a RAM bank at full CPU speed with a linear layout, and sends the frame by DMA. |
| **O3** | oodos issue 199 | **Vertical blank, line and collision interrupts as events** (OODOS 2.16) | Frame pacing and the flip at vertical blank without polling. |

## The OO-AP

| # | Where | Feature | What the port gains |
| --- | --- | --- | --- |
| **AP1** | ooap `docs/design.md`, "Game workloads" | **The `RAYCAST` job:** the tile map and door table in vector memory, the player's position and angle in registers; out, per column, the wall height, the tile, the texture column, the side and the distance | The ray cast, the heights and the sprite clipping distances leave the CPU: one job a frame. The host copies the door positions in each tic. |
| **AP2** | the same | **Sprite projection** as one `VFXMUL` + `VFXRECIP` job over all actors | The actors' transforms leave the CPU. |

The OO-AP must be fitted and reachable on the OO-2 for either (oo-2 issue 1, OODOS's device group `$15`).

## Sound

| # | Where | Feature | What the port gains |
| --- | --- | --- | --- |
| **A1** | the sound card's firmware | **An FM synthesiser** (OPL2-compatible), as DOOM's requirement A4 | The AdLib effects and music played live from the game data, small and with the original's sound, instead of rendered at build time. |

## The compiler (oocc)

| # | Where | Feature | What the port gains |
| --- | --- | --- | --- |
| **C1** | oocc (wolf issue 6; answered: SDK 0.6.0, issue 63) | **An option that makes every enum `int`-sized** (two bytes, signed as `int`), whatever its values, as Borland C++ 3.0 made them. Today an oocc enum is one byte where its values fit one (cc65's rule). | id's code reads and writes enums by `sizeof`, and holds them in structs that are read from files: ReadConfig reads four `boolean`s (an enum) from CONFIG.WL6 before the view size, so with one-byte enums the view size the demos need comes from the wrong bytes, and every saved game and actor struct changes layout. With the option, id's structs and files have Borland's layout with no change to id's code and no audit of each struct; until it lands, the port fixes ReadConfig and WriteConfig with 16-bit temporaries (the owner, 2026-12-23, decision 4 on #6). Every C program ported from a 16-bit DOS compiler gains. DOOM's requirement C5 is about the same property of oocc's enums. **Answered:** oocc has had `--int-enums` since SDK 0.6.0 (found on issue 63, 2026-12-27): with it an enum is two bytes and signed where its values fit `int`, and `long`, with a warning, where they don't. The port doesn't use it, so the ReadConfig fix, `make enumcheck` and the host build's `-fshort-enums` stand; adopting it would be a unit of its own, if the owner wants it (the owner, 2026-12-27, on issue 63: "as recommended on both"). |
| **C2** | oocc (not yet filed: issue 15, the need written ready to file) | **Constant data outside the data bank:** `__far` on a static `const` object, or string literals in a segment of their own, read by long addressing. Today oocc puts every literal and `const` object in RODATA, in the one data bank; 1.13 and 1.14 refuse `__far` on an object, and `#pragma rodata-name`'s data is still read through DBR (`lda a:$0000,y`), a silent wrong read. | The data bank is the port's tightest limit: 375 bytes were free on SDK 0.9.0, and G5's library alone overflowed it by 514. The port moves the card tests' 3,700 bytes of literals at the link (`tools/oo2link.py --fartext`, W6, issue 15), which depends on the shape of oocc's output. With this, the port's text and tables (the menus' 4,119 bytes, id's states' 5,336) could leave the data bank in C, and the link step could go. |

## The library (OOGS)

The port is one of OOGS's first clients (oogs's design: games first, Wolfenstein 3D then DOOM). OOGS's G1 (core,
display, surfaces, input and timing) and G2 (drawing) are what W5 needs, and G5 (Wolfenstein 3D rendering: scaled
columns in software, OO-AP ray casting when present) is the library's side of W6, X3 and X4. The port is
OOGS's test bed and starts on it (the owner, 2026-12-23): a need the port finds in OOGS goes on this repo's issue for
it, and the port waits for OOGS rather than writing its own copy.

| # | Issue | Feature | What the port gains |
| --- | --- | --- | --- |
| **L1** | oogs issue 21 (done: SDK 0.9.0, issue 63) | **oogs.lib's code in a library bank of its own,** LIBCODE2, so that OOGS and oocc's C library no longer share one 64 KB bank | G5 on the card. Today the port's LIBCODE holds 61,584 of its 65,536 bytes (SDK 0.7.0, W5's OOGS calls with oocc's library), and a call to `gsr_cols` or `gsr_runs` brings in 12,693 more: `gsr.o` (6,709 bytes, `gsr_open` to `gsr_runs` in one module), `gsr_col.o` (2,000, the column walks it imports) and `gsr_ref.o` (3,984). `gsr.o` imports no `gsr_col_ref` or `gsr_run_ref`, but it does import four of `gsr_ref.o`'s helpers, `_gs__gsr_start` and `_gs__gsr_bound` (the posts' centring and clipping) and `_gs__gsr_rtab` and `_gs__gsr_rbound` (the runs'), so the whole module links with them (`od65 --dump-imports`). The link overflows LIBCODE by 8,741 bytes (W6's plan, issue 15, comment 9432). Without `gsr_ref.o` it would still overflow by 4,757. **Done** in SDK 0.9.0 (oogs `6310c63c`): the port's LIBCODE holds 30,071 bytes and LIBCODE2 32,535; with G5's calls linked, LIBCODE2 holds 45,228 (issue 63). The data bank is then G5's limit: it overflows by 514 bytes until the tests' text moves out of it (issue 15, comment 10200). |
