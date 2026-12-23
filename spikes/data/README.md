# S3: reading the game data

How the port reads Wolfenstein 3D's `.WL6` files on the OO-2: from a volume of their own, decoded as id's code
decodes them, checked against the host. Issue 4; PLAN.md, "Spikes".

| File | What it is |
| --- | --- |
| `s3data.c` | the OO-2 program (`cl65 -t oodos`): reads every VSWAP page, all 60 maps and every graphics chunk, prints a CRC-32 of each and the measured times |
| `wolfdata.py` | the host tool (`python3 -I`, standard library): the version check, the same decoding and CRCs, the `oo2-test` script, the comparison, and the checksums below |
| `Makefile` | `make check`, `make card`, `make test`, `make clean` |

The formats are id's, from its source release (`github.com/id-Software/wolf3d`, `WOLFSRC`), read but not copied
here: `ID_PM.C` (`PML_OpenPageFile`), `ID_SD.C` (`SDL_SetupDigi`), `ID_CA.C` (`CAL_SetupMapFile`, `CA_CacheMap`,
`CAL_CarmackExpand`, `CA_RLEWexpand`, `CAL_SetupGrFile`, `CA_CacheGrChunk`, `CAL_ExpandGrChunk`, `CAL_HuffExpand`),
and the counts in `GFXV_WL6.H`, `AUDIOWL6.H`, `ID_CA.H`, `WL_DEF.H` and `WL_MAIN.C`.

## How it reads

- **The volume:** the eight `.WL6` files (2.3 MB) go on `WOLF.OOF`, a 4 MB OOFS volume, put on the card's FAT side
  with `oo2-mkcard --file` and mounted read-only at boot as `WOLF:`, as DOOM's S3 does with its WAD.
- **VSWAP:** its header (the page count, the first sprite page, the first sound page), then each page's offset and
  length. Walls are stored as they are drawn (4,096 bytes, column by column); sprites and sounds as they are used.
  Nothing in VSWAP is compressed. The last page is the list of digitised sounds (a start page and a length each).
- **A map:** `MAPHEAD` gives the RLEW tag and the 100 header offsets; a 38-byte header in `GAMEMAPS` gives each
  plane's offset and stored length. A plane is a word (its Carmack-expanded length), then Carmack data; that
  expands to a word (the RLEW-expanded length, 8,192), then RLEW data, which expands to 64 × 64 words.
- **A picture:** `VGAHEAD` gives 150 three-byte offsets into `VGAGRAPH`, `VGADICT` the 255 Huffman nodes. A chunk is
  a 32-bit expanded length, then Huffman data, read a bit at a time from each byte's lowest bit, from node 254.
- Every buffer is within one bank (the two for the largest picture are `mem_alloc` blocks of 255 pages), and every
  read is at most 32 KB. The card's decoders are id's C with bounds checks: data that would take one outside its
  buffers is a `s3: FAIL`, not a crash.

## The data's version

The set is the one id's source release builds: **v1.4** of the registered `.WL6` set. Every count and offset that
id's source fixes matches (`make check`, `wolfdata.py check`):

| What | The data | id's source |
| --- | --- | --- |
| `VGAHEAD`'s length | 450 bytes = 150 × 3 | `NUMCHUNKS` 149, so (149 + 1) × 3 (`GFXV_WL6.H`, `ID_CA.C`'s `THREEBYTEGRSTARTS`) |
| `VGAHEAD`'s last offset | 276,096 = `VGAGRAPH`'s length | |
| The picture table (chunk 0) | 132 entries | `NUMPICS` 132 |
| Pictures whose expanded length is width × height | all 132 | |
| `AUDIOHED` | 289 offsets; the last = `AUDIOT`'s length, 320,209 | `NUMSNDCHUNKS` 288, plus one (`AUDIOWL6.H`) |
| `MAPHEAD` | 402 bytes: the tag (`$ABCD`) and 100 offsets, 60 of them maps | `NUMMAPS` 60 (`ID_CA.H`) |
| `GAMEMAPS` | `TED5v1.0`, Carmack then RLEW (`CARMACIZED`, `VERSION.H`); all 60 maps 64 × 64 | |
| VSWAP's sprite pages | 436 (pages 106 to 541) | 436: `WL_DEF.H`'s sprite enum without `SPEAR`, counted by the C compiler |
| VSWAP's digitised sounds | 46 (`SDL_SetupDigi`'s count) | 46: `WL_MAIN.C`'s `wolfdigimap` uses sounds 0 to 45 |
| VSWAP | 663 pages: 106 walls, all 4,096 bytes; the last page ends at the file's end | |

And `WOLF3D.EXE` is a build of the released source's configuration: `VERSION.H` defines `GOODTIMES`, which takes
"Read This!" out of the main menu, and the executable's main menu has no "Read This!" (New Game, Sound, Control,
Load Game, Save Game, Change View, View Scores, Back to Demo, Quit).

What the counts can't tell apart is two releases with the same layout: they show that this set is laid out as id's
v1.4 source expects, which is what the port needs, and every chunk, page and map decodes to its stated length.

### The data files

Sizes and checksums only (`wolfdata.py sums`):

| File | Bytes | MD5 | SHA-256 |
| --- | --- | --- | --- |
| `AUDIOHED.WL6` | 1,156 | `a41af25a2f193e7d4afbcc4301b3d1ce` | `16e21eab17af2062019cc85cc271f887191301d1aa6de04b1afac5998aad9d9c` |
| `AUDIOT.WL6` | 320,209 | `2385b488b18f8721633e5b2bdf054853` | `2cc23cb811df16e656f1fea25cd2629859c1ec9997d35bc3b1776594094b67ef` |
| `GAMEMAPS.WL6` | 150,652 | `a4e73706e100dc0cadfb02d23de46481` | `3df9f2ad54c601e79ab117c8175477b5d96571ba9e290cb9cd7d910abfeaae56` |
| `MAPHEAD.WL6` | 402 | `b8d2a78bc7c50da7ec9ab1d94f7975e1` | `289e04f47128a5ba19f9b3f912b4048e26dc16c6fa00205ead51efb1d8e23c69` |
| `VGADICT.WL6` | 1,024 | `ccad1a688ebafad9856eca085a20dfc4` | `4411cbdb446af98392cf685a583d3266e644edcff149807fab0ae5850c54586c` |
| `VGAGRAPH.WL6` | 276,096 | `f18b07d6ba988b8505415f7446235366` | `0f7a038b8523d729eb98fe0bc50a858c47a41569e07cbbbf5d8aca8ff4e9863e` |
| `VGAHEAD.WL6` | 450 | `9059afb104a51140bd0c127b73717197` | `a9823004be77b68813f0e4d9ac35947e2e2586271fbc2fb0685ff8ecb1deb3d5` |
| `VSWAP.WL6` | 1,545,400 | `a6d901dfb455dfac96db5e4705837cdb` | `49ba24e0b3916732cd065122de4fe6fb6e6a5009c353eafa407c0e3a5a503407` |
| `WOLF3D.EXE` | 259,310 | `8ed31fa77d893d8553279af131fdb296` | `996e1256a6e4984fc1592c5e06a9d80abb099481d443f2af88db725792c67fc0` |

## Something id's code does that the port must not copy

**The tile8 chunk (135) holds 35 tiles, not 72.** `CAL_ExpandGrChunk` expands it to `BLOCK * NUMTILE8` = 4,608 bytes,
but its 1,812 stored bytes give only 2,240 (35 tiles of 64): id's `CAL_HuffExpand` reads past the chunk into whatever
follows it in the buffer, so the other 37 tiles are garbage. The game only draws the first few. S3 expands the
chunk as far as its own bytes go, on both sides, and the port should do the same.

## The check

`wolfdata.py mktest` writes `build/s3.test`, which runs `S3DATA` on the card and waits for `s3: done` (any
`s3: FAIL` fails it). Then `wolfdata.py compare` takes the transcript's CRC lines and compares them, line by line,
with what the host decodes: 1 VSWAP summary, 663 pages, 60 maps (three planes each) and 149 graphics chunks, 873
lines. The script and the transcript carry CRCs from the data, so they are in `build/` and never committed. **Missing
data is an error, never a skip.**

## Result (2026-12-23, SDK 0.3.0, `cl65 -t oodos -O -Oi`, in the emulator at 10.23 MHz)

`make test` passes: `s3.test` runs to `s3: done` with no `s3: FAIL`, and `compare` finds all 873 lines the same as
the host's: 663 pages, 60 maps and 149 chunks.

The times are from `tm_ms`, over the runs shown, and turned into cycles at 10,230 a millisecond. With 1 ms ticks, a
figure averaged over 20 runs is good to about 500 cycles. They are a record, not a test.

| What | Cycles | Time |
| --- | --- | --- |
| E1L1 (map 0, 2,239 bytes stored): its header, three planes read and expanded (20 runs) | **1,372,354** | 134 ms |
| — its three planes' reads alone | 119,691 | 12 ms |
| — plane 0's Carmack and RLEW expansion alone | 652,162 | 64 ms |
| The largest map (57, E6L8, 4,227 bytes stored): the same (20 runs) | **1,970,298** | 193 ms |
| — its reads alone | 125,317 | 12 ms |
| — plane 0's expansion alone | 922,746 | 90 ms |
| A wall page: a seek and a 4,096-byte read (200 runs) | **45,625** | 4.5 ms, about 0.9 MB/s |
| The largest picture (chunk 87, `TITLEPIC`, 320 × 200): its 46,026 stored bytes read (5 runs) | 188,232 | 18 ms |
| — its Huffman expansion to 64,000 bytes, in C (5 runs) | **63,724,716** | **6.2 s**: 995 cycles a byte |

**What it means:**
- **A level's map is cheap:** under 0.2 s to load in C, once a level. It can stay as id's C.
- **A wall page is a read**, with nothing to expand: 4.5 ms for 4 KB. All 106 wall pages would take about 0.5 s.
- **The graphics' Huffman, in C, is far too slow:** 6.2 s for the title screen, about 170 cycles a bit of input.
  The pictures are drawn on the title, the menus, the status bar and the intermission, so they can't wait that long.
  **Recommendation for W2/W5:** expand `VGAGRAPH` at build time with a tool in `tools/`, into `build/` (never
  committed), and read the pictures as they are drawn: the title's 64,000 bytes would then be a read of about
  35 ms. A 65816 Huffman (with its C reference) is the other way, but the card gains nothing from expanding the same
  bytes every time it runs. DOOM's pages (its `mkpages.py`) are the model.

## The negative tests

Each was seen to fail, then taken out:
- **A byte of one decoded map changed on the card** (`s3data.c`: one bit of map 37's plane 1, at byte 4,000, flipped
  after expansion): `s3.test` still passes, and `compare` fails on exactly that line: `line 702: card 's3: map 37
  64x64 68E6C42D D6295BAF D8F49994', host '... F33378B2 ...'`, "1 of 873 lines differ".
- **A transcript missing its last ten chunks:** `compare` fails, "10 of 873 lines differ".
- **No game data:** `make check` and every `wolfdata.py` command fail with "no game data"; nothing skips.
- **id's constants changed in the version check** (`NUMCHUNKS` 150, `NUMDIGI` 45, `NUMPICS` 131, each alone):
  `check` reports the line that differs and fails.

`compare` also fails if the host's CRCs don't differ from each other, so a check that compares nothing can't pass.

## Run it

The data must be in `private/` ([docs/BUILD.md](../../docs/BUILD.md#the-game-data)); in a worktree, `private` is one
symlink to the main checkout's.

```sh
cd spikes/data
export OO2SDK=...                 # docs/BUILD.md
make check                        # the version check, on the host
make clean test                   # the card: about 1.6 G emulated cycles
python3 -I wolfdata.py sums ../../private
```

The card and the transcript carry the game data or what is made from it: they are private, never uploaded or shared.
