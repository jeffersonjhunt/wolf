# S1: the ray cast in C

id's ray cast, `WL_DR_A.ASM`'s `AsmRefresh` with `WL_DRAW.C`'s helpers, written in C from its meaning and built with
oocc (`cl65 -t oodos -O`) for the card and with the host's `cc` for comparison. It casts on a synthetic 64 × 64 map,
so no game data is needed. A throwaway: W2 and W6 take the cast into the port from id's imported source, and this
spike's C is the reference they start from.

| File | What it is |
| --- | --- |
| `ray.c`, `ray.h` | the cast: `CastRays` (AsmRefresh), `MulPartial` (its `xpartialbyystep` and `ypartialbyxstep`), and WL_DRAW.C's `FixedByFrac`, `CalcHeight`, the six `Hit…` routines and `WallRefresh`. `ScalePost` records the post instead of drawing it |
| `mktables.c` | a host tool: id's `BuildTables` and `CalcProjection`, with id's `float` and `double` variables, writing `finetangent`, `sintable` and `pixelangle` and `heightnumerator` for view widths 320, 256, 240 and 160 into `build/tables.c` |
| `main.c` | the synthetic map, 1,000 seeded random views, a sum a view, and (on the card) the timings |
| `raycast.test` | the `oo2-test` script |
| `compare.py` | compares the card's views with the host's |
| `Makefile` | `make host`, `make card`, `make test`, `make ubsan` |

## How it keeps id's arithmetic

id's code is 16-bit: `int` 16 bits and `long` 32, as in oocc but not on the host. `ray.h` names the widths (`w16`,
`wu16`, `w32`, `wu32`), and every value the 8086 kept in a 16-bit register is stored in one of those before it is
used again, so the host's 32-bit `int` promotions don't change a result. In particular:

- **`MulPartial` and `FixedByFrac`** multiply as the 8086 does: the magnitude's high word times the fraction, plus the
  low word's product shifted down 16, modulo 2^32, then the sign put back. So a negative product **truncates toward
  zero**, not down. `FixedByFrac`'s second operand is sign and magnitude (sintable's form) and only its low word is
  used: a sine of exactly 1.0 (65,536) multiplies by 0, as in id's game.
- **The door's half step and the push wall's offset** are the 8086's `SAR`/`RCR` (floor), written as a shift of the
  unsigned value with the sign filled in, so nothing depends on how C shifts a negative `long`. The push wall's
  `step * pwallpos` is the low 32 bits of the product, as the two `MUL`s give it.
- **`CalcHeight`'s divide** is `IDIV` of `heightnumerator` by the 16-bit word at `nx+1` (`nx >> 8`), which truncates
  toward zero as C's `/` does. `mindist` keeps the quotient within 16 bits; the 8086 would fault otherwise.
- **The tile tests** are id's patched `JLE`/`JGE`: signed 16-bit compares of an intercept's tile with the next
  tile, the sense chosen by the step's sign. The map offsets are 16-bit `(tile << 6) + tile`.
- **The door's open test** is an unsigned compare of the intercept's fraction with `doorposition` (`JB`).
- **`xpartialup = TILEGLOBAL - xpartialdown`** is stored in 16 bits, so a focal point exactly on a tile edge gives 0,
  not 65,536. The views include such points.
- 32-bit adds and subtracts go through `wu32`, so the host build has no signed overflow. `make ubsan` runs the host
  build under the undefined-behaviour and address sanitisers and checks that its views are the same.

## The views

The map (`main.c`, `MakeMap`) is a 4 × 4 grid of rooms with 40 wall types, two pillars a room, a push wall, and an
opening in the middle of each wall between rooms: a gap, or one of 16 doors (vertical and horizontal, every lock
type), whose neighbours carry id's door-side flag (0x40) as `SpawnDoor` sets it.

Each view sets every door to closed, fully open or a random position, the push wall to a random `pwallpos` (0-63),
and puts the player in a random empty tile at a random angle. Most views keep the player 0x5800 from every tile edge,
as the game keeps it from walls; one in eight stands anywhere in a tile with eight empty neighbours, often exactly on
a tile edge or centre, and faces a multiple of 45° half the time. The views take turns at widths 320, 256, 240 (id's default view size, 15) and 160.
The seed is fixed (`SEED` in `main.c`), so the views are the same on every run and on both builds.

A view's sum (Fletcher's, over 16-bit words, no multiply) covers every column's wall height, texture offset, tile and
both intercepts, every post (`x`, width, texture offset, page, height), the index of every `spotvis` cell the rays
marked, and the state the cast carries to the next frame (`lastside`, `lastintercept`, `lasttilehit`). On the host,
`build/raycast -d N` prints view N's columns, posts and cells one a line, to find where two runs part.

## Run it

```sh
cd spikes/raycast
export OO2SDK=...                 # the SDK 0.3.0 folder (docs/BUILD.md)
make host                         # build/host.out: the host's views
make ubsan                        # optional: the same under the sanitisers
make card                         # build/raycast.img
<the gate script> build/gate.log make test   # the card run (build/card.log), then compare.py
```

`make test` runs the card in `oo2-test` and then `compare.py build/host.out build/card.log`, which passes only if both
ran the same 1,000 views, every sum matches, and the sums change from view to view.

## Results

2026-12-23, SDK 0.3.0 (oocc 1.10.0), `cl65 -t oodos -O`, in the emulator at the OO-2's 10.23 MHz.

- **The check passes:** `compare: PASS 1000 views match (widths 160, 240, 256, 320), 1000 distinct sums in a row,
  all a0d1ef52`. The views exercise every quadrant, doors open, shut and in between (about a fifth of the views show
  a door), the push wall (about one in forty), the door-side walls, wide posts, and focal points on tile edges.
- `make ubsan`: no undefined behaviour in the host build, and the same views.

**The timings** are machine time from `tm_ms` (10,230 cycles a millisecond), over many repetitions. They include the
spike's few stores a column to record its results, and the machine's interrupts.

| What | Cycles |
| --- | --- |
| **A ray**, averaged over the 1,000 random views (about 8 tiles passed a ray, the host counts) | **≈ 10,240-10,440** |
| A ray in a fixed view (a room, looking along it through a door) | ≈ 11,700 |
| One ray repeated 2,000 times, three columns of the fixed view | ≈ 10,070-11,560 |
| **A frame of 320 rays** (the random views' average; `WallRefresh`, no drawing) | **≈ 3.34 M** (326 ms) |
| A frame of 256 rays | ≈ 2.63 M (257 ms) |
| A frame of 240 rays (id's default view size) | ≈ 2.46 M (240 ms) |
| A frame of 160 rays | ≈ 1.65 M (161 ms) |
| Clearing `spotvis` (4 KB, `memset`), once a frame | ≈ 29,100 |
| `FixedByFrac` (two 16 × 16 multiplies in `long`) | ≈ 1,100 |
| `MulPartial` (the same, for the first intercepts; twice a ray) | ≈ 870 |
| `CalcHeight` (two `FixedByFrac` and the divide; once a ray) | ≈ 3,315 |
| its divide alone (`long` / `int`) | ≈ 700 |

The helpers' figures are less the same loop calling an empty function with the same arguments: the body only, not
the call. The repeated single rays take id's "wide post" path after the first (same wall, same texture column), so
column 0's height reads as 0 there (`wallheight[-1]`, finding 3); the timing is still the cast's.

**What it means.** In C the cast alone takes about a third of a second a frame at full width and a quarter at id's
default: about 3-4 frames a second before a single wall pixel is drawn. Of a ray's ~10,300 cycles, about 5,000 are
the five multiplies and the divide (two `MulPartial`, `CalcHeight`), and the rest is the tile stepping (about 8
tiles, a few hundred cycles each, in `long` adds and compares through oocc's runtime) and the `Hit` routine. At 30
frames a second the whole frame has about 340,000 cycles. So the cast must go to 65816 assembly (16-bit tile
stepping in registers, as the 8086 code does, and multiplies like DOOM's S1 at about 465 cycles with one operand a
fraction) and, in Phase C, to the OO-AP's `RAYCAST` job (requirements.md, AP1). These are estimates for W6 and P1
to measure, not results.

## Findings: what the cast leaves that the game reads

The cast is not only drawing. What it leaves is read by the game logic, so **demo sync depends on it** (spec,
"Verification", 1). From id's source (github.com/id-Software/wolf3d at `05167784`, read from a clone under `build/`, not committed):

1. **`spotvis` decides what is "seen", and the game acts on it.** `AsmRefresh` marks every tile a ray passes through
   (not the tile it stops at), including a door tile a ray passes because the door is open that far, and the push
   wall's tile when a ray passes beside it. `ThreeDRefresh` clears it each frame. `DrawScaleds` (WL_DRAW.C) then:
   - **picks up bonus items:** a static whose `visspot` is marked goes through `TransformTile`, and if it is within
     reach and in front, `GetBonus` runs, from the renderer;
   - **wakes actors:** an actor whose tile or any of its eight neighbours is marked (and open) gets `active = true`
     and `FL_VISABLE`. `DoActor` (WL_PLAY.C) skips an inactive actor outside the player's areas, so a guard thinks
     only once the cast has seen it;
   - **`FL_VISABLE` and `TransformActor`'s `viewx`** feed `GunAttack` and `KnifeAttack` (WL_AGENT.C: a target must be
     visible with `|viewx - centerx| < shootdelta`, `shootdelta = viewwidth/10`) and `T_Shoot` (WL_ACT2.C: an
     enemy's hit chance is lower if the player can see it).
2. **So the view width is part of the game state.** `pixelangle` (which rays are cast), `centerx`, `shootdelta` and
   `scale` all follow `viewwidth`, and `PlayDemo` doesn't set the view size: id's demos play at whatever size the
   config holds (default `viewsize` 15: 240 columns). W1's reference build and W4's headless run must both run the
   ray cast and `DrawScaleds`' visibility pass (no pixels) at the same, fixed view size, every frame. In a demo a
   frame is every `DEMOTICS` (4) tics.
3. **`wallheight`** (one word a column) is read only by drawing: `ScalePost` and the sprite clipper (`ScaleShape`,
   WL_SCALE.C). Two of its quirks are kept: a "wide" post copies the previous column's height
   (`wallheight[pixx] = wallheight[pixx-1]`), and at column 0 that reads the word before the array when a frame
   starts on the same door or push wall the last frame ended on (`lasttilehit` is never reset; see `ray.c`).
4. **State carries from frame to frame:** `lasttilehit`, `lastintercept` and the post being built (`postsource`,
   `postx`, `postwidth`). Only `lastside` is reset. The push wall routines never set `lastside`. The port keeps
   these as they are; the sums include them.
5. **The tables are floating point.** `BuildTables` and `CalcProjection` use `float` and `double` (and a `float`
   accumulator for the sine's angle, and `PI` = 3.141592657). oocc has no floating point, so the port makes them on
   the host (`mktables.c`). id's game made them with Borland's x87 code (80-bit intermediates); an entry that rounds
   differently would change heights, `pixelangle` and so `spotvis`. **W1 should compare these tables with the DOS
   game's** (dumped from memory under an emulator), entry by entry. Here, `sintable[90]` comes out 65,535; had it
   been 65,536, `FixedByFrac` would multiply by 0 at that angle (it ignores bits 16-30). id's sine loop also writes
   `sintable[450]`, one past the array's end.
6. **`tilemap` offsets are 16-bit and unchecked.** The cast relies on the map's border of walls; a ray that left the
   map would read outside `tilemap`. Every id map has a closed border.
