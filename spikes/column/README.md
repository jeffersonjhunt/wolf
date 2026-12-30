# S2: the scaled column

Wolfenstein 3D's wall slice: a 64-texel texture column scaled to a height, centred on the view and clipped to it.
It is built in C as the reference and in 65816 assembly, checked against the C on the OO-2, and timed there. The
textures are made by the test, so no game data is used.

| File | What it is |
| --- | --- |
| `col.h` | the interface (below) |
| `colgen.c` | `col_ref`, the C reference (id's `BuildCompScale`, as the pixels it draws), and `col_gen`/`col_init`, which generate a 65816 scaler for each height |
| `col.s` | `col_draw`, which calls a height's generated scaler; `col_loop`, the same column as a plain loop, kept only to compare speeds; `col_copy`, a block copy by `MVN` |
| `hostcheck.c` | on the host: `col_ref` against id's `BuildCompScale` as id wrote it, and every generated scaler, run in a model of its five instructions, against `col_ref` |
| `coltest.c`, `column.test`, `mktest.py` | the OO-2 program, its `oo2-test` script, and the pixel checks of the frame it leaves on the screen |

## id's column, exactly

From `WL_SCALE.C`'s `BuildCompScale` (id's release on GitHub). For height `h` and view height `vh`, the column's top
is row `(vh - h) / 2` (C's division), and texel `s` fills rows `(s·h) >> 6` to `((s+1)·h) >> 6`, less one, below the
top. Only rows 0 to `vh - 1` are written. That is id's `fix += step` loop, since `step = (h << 16) / 64` is exactly
`h · 1024`. Row `r` of the column therefore shows texel `(64r + 63) / h`.

- id builds a scaler only for even heights (`ScalePost` indexes `fullscalefarcall` by `wallheight >> 3`; scaler `i`
  is height `2i`). It clamps a taller wall to its tallest scaler, `maxscale`. So `col_draw` takes an odd height as
  the even one below it, 0 as 2, and anything over the set's `hmax` as `hmax`. `col_draw_c` does the same, so the two
  agree on every input.
- **For W6 and G5, not this spike:** above `viewheight / 2`, id builds only every third scaler and points the two
  after it at that one (`SetupScaling`'s `stepbytwo`), to save memory. That changes which height a wall is drawn
  at, so the pixels change too. It belongs in the renderer's mapping from `wallheight` to `h`, before `col_draw`. The
  OO-2 has the memory to build every even height, so the column itself doesn't need it.

## The assembly: generated scalers

As id did on x86, `col_init` writes one piece of code for each even height from 2 to `hmax`, for a given pitch and
view height. Each piece is a straight run with no loop and no branch:

```
LDY #s  (or INY when s follows the last)    ; once per texel that shows
LDA [r0],Y                                  ; the texel: r0 is the texture column
STA row*pitch,X                             ; once per row the texel fills
...
RTL
```

`col_draw` sets DBR to the destination's bank, X to its offset, and r0 to the texture. It then makes an RTL into the
height's code, whose own RTL comes back. With an 8-bit A this costs **5 cycles a row, plus 8-9 for each texel that
shows**: about 7 cycles a pixel when the column is taller than 64, and 14 when it is shorter. The clip is built into
the code: a column taller than the view stores only the view's rows. A destination column must not cross a bank
(X + offset ≤ `$FFFF`). That holds for a frame at a bank's start, and for the tile layer's slots, which DOOM's S2
already places so they never cross one.

`col_loop` is the alternative the brief allowed: a loop with id's exact stepping, as a quotient and remainder stepped
by 64 a row. It is 4-7 times slower (below), so the generated code is the one to keep. DOOM's 16.16 column loop
(DOOM S1: 58 cycles a pixel, unrolled) would land in the same place. The cost is the stepping, which the generated
code doesn't do at all.

## The check

- **`hostcheck`** (host): for every even height from 2 to 512, at view heights 200, 160, 152, 120, 64 and 2, and
  pitches 320 and 16, it compares `col_ref` with id's `BuildCompScale` written as id wrote it, and checks that nothing
  is stored outside the column or below the view. It then runs `col_gen`'s code in a model of its five
  instructions and compares that with `col_ref`. 6,144 comparisons; 304,472 pixels drawn, in all 64 texture colours.
- **`column.test`** (OO-2): 12 scenes of 320 columns. Three are all one height: far (24), mid (128) and close (400,
  clipped to the 200-row view). One has the edge heights side by side (2, 4, 62-66, 126-130, 198-204, 398, 400,
  476-480, and the ones that get normalised: 0, odd, 481 and up). Eight are seeded random scenes, where each column
  has a random height (in the view, any of id's, or any number at all) and a random texture column. For each scene:
  - `col_draw` and `col_loop` in RAM (linear, pitch 320) against `col_draw_c`, all 64,000 bytes;
  - `col_draw` straight into the card's tile layer (pitch 16) against `col_draw_c` into a RAM copy of that layout,
    all 64,000 view bytes;
  - `col_copy` of the RAM copy into the card, compared again.
  Each comparison also has to find exactly as many drawn (non-background) pixels as the scene's heights make, in at
  least 16 colours. A comparison that compares nothing fails.
- **The screen:** scene 0, drawn by `col_draw` into the tile layer, is left on the screen. `mktest.py` draws the same
  scene in Python, with id's formula, and `column.test` checks 96 of its pixels. Each sampled pixel differs in colour
  from all four of its neighbours, and the samples cover at least 16 colours. So a column drawn one row or one pixel
  out fails.
- Every texel of a texture column differs from the others: texel `t` of column `c` is `1 + (4t + 7c) mod 255`. So
  fetching the wrong texel shows, and no texel is the background's 0.

**Seen to fail** (each planted, caught, then removed):
- the generated code for height 202 fetching the next texel: `hostcheck` failed (12 mismatches). On the card,
  `col_draw` failed in the edge scene and all eight random scenes, both in RAM and in the card, while `col_loop`
  passed;
- `col_loop` stepping the remainder by 65 instead of 64: on the card, `col_loop` failed in all 12 scenes, while
  `col_draw` passed;
- the shown frame drawn one row low: the screen's pixel checks failed, while every comparison passed.

A plant that was not a fault: `col_loop`'s first texel above a clipped view taken as `(64r + 62) / h` instead of
`(64r + 63) / h`. With h even and r whole, `64r + 63` is odd, so no even h divides it, and the two quotients are always
equal. Nothing could catch it, and nothing should.

## Results (SDK 0.3.0, `cl65 -t oodos -O -Oi`, in the emulator at 10.23 MHz)

All results below are from `tm_ms` over 20 frames (C: 1 frame; loop: 4). A frame is 320 columns at a 200-row view.
The figures include `coltest.c`'s C loop and its call to each column, the way a renderer would call them. That loop's
cost alone, "320 calls of nothing", is 113,041 cycles a frame (353 a column). The aperture's figures move
by a millisecond between runs (an interrupt landing in the timed loop); the rest repeat exactly.

| Scene | Pixels | C reference | Scalers, RAM | Scalers, card (aperture) | Loop, RAM |
| --- | --- | --- | --- | --- | --- |
| far, h = 24 | 7,680 | 14.8 M cycles (1,921 a pixel) | 270,583 (35.2 a pixel) | 279,790 (36.4) | 984,637 (128.2) |
| mid, h = 128 | 40,960 | 30.7 M (750) | 533,494 (13.0) | 542,190 (13.2) | 2,736,525 (66.8) |
| close, h = 400 | 64,000 | 38.9 M (607) | 569,299 (8.8) | 578,506 (9.0) | 3,823,462 (59.7) |

- **The scalers alone,** without the test's 353 cycles of call a column, are about **20 cycles a pixel far, 10
  mid and 7 close**. That matches the instruction count: 5 a row, plus 8-9 a texel, plus about 90 a column for
  `col_draw` itself.
- **A full view of walls at mid distance is about 0.53 M cycles: 52 ms**, or about 19 frames a second for the walls
  alone. Close up it is 56 ms. Far away the call costs more than the pixels.
- **The C reference** costs 600-1,900 cycles a pixel. oocc's 16-bit code for id's loop is slow, but it is only the
  reference.
- **Making the scalers** (heights 2-480, view 200) takes 149,387 bytes of code in three blocks for each pitch, and
  about 6 s in C at start-up. See "Open" below.

### How the frame reaches the screen

- **Aperture stores (this test's screen):** the scalers store straight into the card's tile layer, through the
  aperture. Today's SDK (OODOS 2.13) can show that layer at 320 wide. This costs **about 1.6% more than the same
  stores into RAM** (542,190 against 533,494 cycles a frame at mid). Part of that is the test's own address
  arithmetic for the tile slots. DOOM's S2 found the same thing: under a cycle a pixel more.
- **A RAM buffer, then copied:** drawn into RAM in the tile layout, then copied into the card with `MVN`, 20 slots
  of 3,200 bytes. The copy costs **458,815 cycles a frame (45 ms), 7.1 cycles a byte.** That is as much as drawing
  the walls themselves. So until a DMA copy from program memory exists (OODOS O1, `RECT_WRITE`; PLAN's X1), draw
  straight into the aperture.
- **DOOM's screen as built** (D5) is a linear 320-wide frame at pitch 320, each frame at a bank's start. It needs
  OODOS 2.15's `VSF_BANK` and `VCF_WIDE`, which no SDK release carries yet. The scalers take the pitch as a
  parameter, and the linear RAM case above is exactly that layout. Drawing it in the aperture would cost what the
  tile layer does.

## The interface proposed for OOGS (G5's software column)

```c
struct colset;          /* the scalers for one pitch and one view height: id's SetupScaling */

int  col_init(struct colset *s, unsigned pitch, unsigned viewheight, unsigned maxheight);
void col_free(struct colset *s);

/* One wall column: dest is the column's top row in the view, tex its 64 texels, h its height
 * (even, 2..maxheight; others are normalised as id's ScalePost does). The clip is the set's view height. */
void col_draw(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);
void col_draw_c(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);   /* the reference */
```

- The pitch and the clip belong to the set, because the generated code depends on them, as id's did on the view
  size. A renderer makes one set when the view size changes, and passes it with each column.
- One column per call. id's `ScalePost` draws a *post*, several side-by-side columns with the same texture column
  and height. G5 can add `col_post(dest, tex, h, width, s)` later. That would loop here, or use 16-bit stores for
  pairs.
- Sprites (`ScaleShape`) reuse the same scalers, entered and left part-way through, by id's own method: a table of
  each texel's entry point, and an `RTL` patched in at the end of a run. `col_gen` can record the entry points
  when G5 needs them.
- When V4 (the card's scaled-column command) lands, `col_draw` becomes one card command behind the same call.

## Open

- **Start-up time:** making 2 × 149 KB of scalers in C takes about 6 s for each set. There are three fixes: write
  the generator's inner loop in assembly, make each height's scaler the first time it is drawn, or have `tools/`
  make the scalers on the host for each view size and load them as DOOM loads `FXTAB.BIN`. **Recommendation:** make
  each scaler the first time it is drawn. A view uses few heights each frame, and the cost spreads over the first
  frames.
- **The layout:** the brief named DOOM's tile layer, but DOOM's screen as built is linear at pitch 320 (OODOS 2.15,
  not in a released SDK). The column serves both, so this is W5's question, not the column's.

## Run it

```sh
cd spikes/column
export OO2SDK=...                                    # SDK 0.3.0
make host                                            # hostcheck
make card                                            # build, the card image, oo2-test
```

The spike ran `make card` under the fleet's gate tool, as `GATE=`; that tool is retired (2026-12-30), so `GATE`
stays empty.

`make card` builds `build/COLTEST.816` and `build/column.img`, writes `build/column.test` with `mktest.py`, runs
`oo2-test`, and greps the `column:` lines from the transcript.
