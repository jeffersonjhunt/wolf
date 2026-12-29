# The 16-bit audit

The host build gives id's `int` and `unsigned` the card's widths by rewriting them at build time ([the host
build, section 1](host.md#1-keeping-16-bit-int-on-the-host)). What the rewrite can't change is C's promotion. On the
host, a 16-bit value is widened to a 32-bit `int` before any arithmetic. On the card (oocc, `int` 16 bits) it isn't.

The two machines agree wherever a result is cut back to 16 bits before it is used. They can differ wherever it isn't.
The goldens check everything the four demos reach. This audit checks the rest, and it has three parts:

- the syntax-tree pass, with its reviewed list;
- the casts that pass called for;
- two sanitizer runs over the four demos.

Run it with `make audit16` (Docker at a desk; after `make host`). In a job on the runner the gate's builder image
holds the same compiler, and the pass runs in place (`tools/builder/Dockerfile`).

## The syntax-tree pass

`tools/audit16/ast16.py` reads clang's syntax tree of each of id's files, exactly as the host build compiles them
(`build/host/src`). The tree comes from the image `tools/audit16/Dockerfile` (Debian 12's clang 14, as DOOM's audit16, on the
Debian 13 base of the reference's machine: Debian 13's own clang 17, 18 and 19 each report one place more, in
`WL_DRAW.C`'s `TimeCount -= (tics-MAXTICS)`, so moving to one of them is a change to the reviewed list).
The pass works out each expression's type as oocc would see it:

- `int` is 16 bits, `long` is 32;
- an `unsigned int` is not promoted;
- `char` and the byte-sized enums promote to a 16-bit `int`.

It then reports two kinds of finding:

- **wide:** a `+`, `-`, `*` or `<<` of 16-bit values. The card does it in 16 bits and the host in 32. The value is then
  used without being cut to 16 bits: compared, divided, shifted right, widened to a `long`, used as an index or as a
  condition, or passed to a function. The two machines differ if the value overflows 16 bits.
- **sign:** a comparison, `/`, `%` or `>>` that the card does unsigned and the host does signed. On the card, one operand
  is an `unsigned int` and the other is a 16-bit signed value or a result that may be negative. The two machines differ
  if the signed side is negative.

Constant expressions are left out. A macro is reported where it is used.

What the pass doesn't see (the W1 review, 2026-12-23). None of these differs in id's 14 files today, but a change to
them isn't caught:
- **hex constants from 0x8000 to 0xFFFF** are typed as C gives them on a 32-bit `int` (signed `int`), where oocc gives
  them `unsigned int`; an expression they make unsigned on the card isn't reported;
- **compound `/=`, `%=` and `>>=`** get no sign check, only their plain forms do;
- **unary `-` and `~` on an `unsigned int`** aren't reported, though the card keeps the result to 16 bits unsigned and
  the host widens it to a signed 32-bit value;
- **constant expressions** are skipped, though oocc folds them at 16 bits: a constant that overflows 16 bits folds
  differently on the two machines.

`tools/audit16.py` compares the findings with `tools/audit16/reviewed.txt`. Each line of that list holds a finding: the
file, the line's text and what was found. Each finding is followed by why the two machines give the same answer there.

The audit fails on:
- a finding that isn't on the list;
- a review whose finding is gone, so that the list can't go stale.

The list is keyed by the line's text, not its number, so an edit elsewhere in the file doesn't move it.

### The first review (2026-12-23)

The pass found **273 findings in id's 14 logic files** (206 wide, 67 sign). After the casts below, 268 remain, on 212 distinct lines; a macro used
several times on one line counts once per use.

All 268 were reviewed as the same on both machines. The reasons, by kind:

- **Small values.**
  - Tile coordinates (0–63) a step apart, used as indexes.
  - Differences of tile coordinates.
  - Chunk and menu indexes.
  - `episode*10+map` (under 60).
  - `tics` products: `tics` is at most MAXTICS (10), so `tics<<10` and `tics*4096` stay under 40,961.
- **Non-negative mixes.** An unsigned `tilex` compared with an `int` tile coordinate, where both are 0–63.
- **Debug and menu code.** Coordinates and counts that are small and non-negative.

Each line's own reason is in the list.

Five places could differ in practice. Each now has a cast to its 16-bit type, marked `/* OO-2: */`. On the card the
cast costs nothing, and on the host it makes the value the card's:

- **`(centerx - ob->viewx)/8`** (WL_DRAW.C, CalcRotate) and **`abs (check->viewx-centerx)`** (WL_AGENT.C, twice: the
  knife's and the gun's aim). `viewx` is stored to 16 bits from a 32-bit projection and wraps on both machines, for an
  actor far to the side and close. The difference with `centerx` can then pass 16 bits on the card and not on the
  host. One residue remains: on the card, `abs (-32768)` is −32768 (oocc's 16-bit `abs`); the host's `abs` of the
  same 16-bit value is 32,768. That needs `viewx − centerx` to be exactly −32768.
- **`mousexmove*10` and `mouseymove*20`** (WL_PLAY.C, PollMouseMove). A large mouse movement in one tic overflows 16
  bits on the card.

## The sanitizer runs

- **AddressSanitizer and UndefinedBehaviorSanitizer** (gcc, `-fsanitize=address,undefined`, `-fwrapv` as built), over
  the four demos to their end. They found no memory error in id's code.
  - Twelve reports on `gamepal`, which id's ID_VH.H declares as one byte (`extern byte far gamepal`, used as
    `&gamepal`) and the port defines as the 768-byte palette (src/host/linked.c): the reads past its first byte are
    within the real object, as on the card. Harmless.
  - Four misaligned loads, all reads of id's byte-packed data, harmless on arm64 and absent on the card (the 65816
    has no alignment):
    - `GRFILEPOS` (ID_CA.C), a 32-bit read of VGAHEAD's 3-byte offsets;
    - the two RLEW and Carmack reads of 16-bit words (ID_CA.C);
    - the demo's length (WL_GAME.C).
  - Signed overflow is defined by `-fwrapv`, as it wraps on the card.
- **`-fsanitize=implicit-integer-truncation`** (clang; `tools/audit16/wraps.sh`), the stores that cut a value to fewer
  bits. The clang build's GOLDEN.TXT is the reference's too, a second compiler on the same code. It found 9 places,
  each one a wrap id meant, and the card wraps the same:
  - `count--` ending at 0xffff in the RLEW and Carmack loops (ID_CA.C);
  - `spot` going below ICONARROWS in T_Path (WL_ACT2.C);
  - TransformActor's and TransformTile's packed 32-bit `idiv` result taken to its 16-bit quotient (WL_DRAW.C);
  - `0x8000` to `int` in SignonScreen (WL_MAIN.C);
  - CheckLine's 16-bit `xfrac` and `yfrac` accumulating (WL_STATE.C);
  - the area number's byte in SpawnNewObj (WL_STATE.C).

## oocc's own warnings

Those are `make oocheck`'s, on the card's build of the logic ([BUILD.md](BUILD.md)).

## What the goldens don't cover

The per-step checksum (reference/oo2ref_golden.c) is the state the demos compare. It leaves out:
- the static objects (`statobjlist`);
- the tile map and `actorat`;
- `areaconnect` and `areabyplayer`;
- the actors' `speed`, `temp1` to `temp3` and `areanumber`;
- the player's weapon and face state (`gamestate.weapon`, `chosenweapon`, `weaponframe`, `faceframe`).

A difference there shows only when it reaches a field the checksum covers, a step or more later. Widening the
checksum would mean new goldens, which comes back to the owner.
