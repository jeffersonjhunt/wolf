# Building

```
export OO2SDK=~/oo2-sdk/oo2-sdk-0.9.0-linux-arm64    # the SDK, below
make data                                            # the game data into private/, checked (below)
make goldens                                         # the reference's checksums, which the demos' test needs (Docker)
make test                                            # build, make the card, and run its tests headless
```

Before a pull request, the gate (`sh tools/rungate.sh`: `make clean`, then every check) runs once, at the
branch's end, as a job on the fleet's Actions runner ([below](#on-the-runner)); what a changed path needs of it is
in [../CLAUDE.md](../CLAUDE.md), "What verify means here".

| Target | What it does |
| --- | --- |
| `make` | `build/WOLF3D.816`, its map and its labels: id's files, `src/port/` and `src/oo2/` compiled by oocc (below, "The program"), each file's code put in a code bank of its own by `tools/oo2link.py`, and linked with the SDK's `oogs.lib` |
| `make data` | fetches the game data into `private/` and checks it (below); fetches nothing if `private/` already matches |
| `make card` | `build/wolf.img`: the SDK's OODOS card, with the port's volume and id's settings on it (below) |
| `make run` | boots that card in the emulator: type `WOLF3D` at the prompt (Ctrl-] then q to quit) |
| `make test` | runs `test/wolf.test` on the card, headless, with `oo2-test` (transcript in `build/test.log`), and compares the card's ready line and data sums with the host build's (`tools/cardcheck.py`, `tools/sumcheck.py`); then `test/crc.test` (transcript in `build/crc.log`), the CRC's 65816 assembly against its C reference on the card (below); then `test/cast.test` (transcript in `build/cast.log`), the ray cast's 65816 assembly against its C reference on the card (below); then the screens' tests, `test/screens.test`, `test/menu.test` and `test/help.test` (transcripts in `build/screens.log`, `build/menu.log` and `build/help.log`), and compares each card's screens with the host build's, by their CRCs and pictures in every pixel (`tools/screencheck.py`); then `test/level.test` (transcript in `build/level.log`), and compares the card's level state with the host build's (`tools/levelcheck.py`); then `test/demos.test` (transcript in `build/demos.log`), demo 0 in full, and compares the card's golden checksums and each frame's CRC with the host build's, line by line (`tools/democheck.py`), and the first frame in every pixel (`tools/screencheck.py`) |
| `make goldens` | the golden reference: id's code as imported, built for DOS and run in DOSBox-X in a container; its checksums and tables go to `build/goldens/` and are checked against `reference/goldens.sha256` ([../reference/README.md](../reference/README.md)); a run whose inputs are unchanged is taken from the reference cache (below). Needs Docker and the game data, no SDK |
| `make host`, `make hostunit`, `make hosttest` | the host build, and its tests against the goldens ([host.md](host.md)); `hostunit` also checks the golden checksums' buffered way, the card's, against the reference's (below, "The demos"); `hosttest` also holds the host's screens to the reference's (below, "The reference's screens") |
| `make oocheck` | id's files and `src/port/` compiled with the SDK's oocc (`cc65 -t oodos -O -W +port32`), as the card compiles them: fails on any error, on a warning of lost bits (a shift past the width, a constant overflowing, a pointer made an int or an int a pointer, a comparison always true or false, a format that doesn't fit), and on a port32 warning (a 32-bit value narrowed, or 16-bit arithmetic widened) that `tools/oocheck/reviewed.txt` doesn't give a reason for, or a reason no warning matches; and on a bare `sizeof` of an array moved off the data bank (`sizeof(actorat)`: below). id's files are built without `--warnings-as-errors` (the owner's decision 6 on issue 11), the port's and the card's (`src/port/`, `src/oo2/`) with it |
| `make enumcheck` | oocc and the host compiler agree on the size and signedness of each of id's enum types (`tools/enumcheck.py`) |
| `make golddump` | the reference again (or from the cache, below), with each step's bytes, into `build/golddump/`, which `make hosttest` needs to say what differs. Needs Docker and the game data |
| `make refshots` | the reference again (or from the cache, below), with its screens: id's own VGA code in DOSBox-X draws each screen the screens' tests reach, kept in `build/refshots/` and checked against `reference/shots.sha256`, which `make hosttest` needs (below, "The reference's screens"). Needs Docker and the game data |
| `make refframes` | the reference again (or from the cache, below), with its 3D frames: id's own renderer in DOSBox-X draws every frame of demo 0, each kept as its CRC-32 (the first whole) in `build/refframes/` and checked against `reference/frames.sha256`, which `make hosttest` needs (below, "The reference's frames"). Needs Docker and the game data |
| `make audit16` | the 16-bit audit of id's files as the host compiles them, against its reviewed list (Docker; [audit16.md](audit16.md)) |
| `make timing`, `make atanref` | the reference built with its timing log, and its own atan2 against the port's (the Makefile's header; neither is in the gate) |
| `make clean` | removes `build/`; the reference cache stays (below) |
| `make refcache-clean` | empties the reference cache (below) |

Every build target first checks that `OO2SDK` is the version, the kit and the card [../README.md](../README.md) pins
(its `share/oo2/sdk.conf`), and stops if it isn't. `make data` and `make clean` need no SDK. After switching SDKs,
run `make clean`: the new SDK's files may be older than what the old one built.

**Heavy runs go to the runner,** not to a shared machine: the gate, a timed run, a milestone's long card runs
([below](#on-the-runner)).

The golden reference (`make goldens`, [../reference/README.md](../reference/README.md), from spike S4) builds id's
code for DOS with gcc-ia16 and runs it in DOSBox-X, all inside a container image `reference/Dockerfile` defines
(Debian 13): nothing is installed on the host. The image's first build needs the ia16 toolchain's four package
files in `private/ia16/`: they are supplied, like the game data, because their archive no longer publishes these
versions ([../reference/README.md](../reference/README.md#the-image) names them, their SHA-256s and where they came
from). In a job on the runner the builder image is that machine, and the run is made in place.

**The reference cache** (issue 70; [../reference/README.md](../reference/README.md#the-cache)): `make goldens`,
`golddump`, `refshots`, `refframes` and `timing` take a run's outputs from `~/.cache/wolf-ref` when its key, the whole
of what the run is given, is unchanged, and make the run, and store it, when it isn't. Each run says which, at its
end: `refcache: build/<run> cached KEY` or `ran KEY`. The targets' checks against `reference/`'s SHA-256s run
either way. `make REFCACHE=off ...` makes the runs again and replaces their entries; `make refcache-clean` empties
the cache. A job on the runner has no cache: there every run is made.

## On the runner

The gate, and every heavy run, is a job on the fleet's Actions runner (the owner, 2026-12-29, issue 72). A job is a
fresh clone of one commit, as root, in this repository's own builder image, under the build host's gate lock. The
workflow is `.gitea/workflows/gate.yaml`, written by the sdlc skill's `forge.py gate init`; its runbook is
[../tools/builder/README.md](../tools/builder/README.md). The hosts, the registry and the logins are settings on the
forge, never here.

- **The gate** is `sh tools/rungate.sh`: `make clean`, then the gate's targets. From the worktree at the commit to
  gate, pushed:

  ```
  forge.py gate start wolf --ref <branch> --sha "$(git rev-parse HEAD)"                              # the whole gate
  forge.py gate start wolf --ref <branch> --sha "$(git rev-parse HEAD)" --args "hosttest oocheck"    # these
  forge.py gate wait wolf <run> --limit 1500      # 0 passed, 1 ended and did not pass, 4 still going
  forge.py gate show wolf <run> --tail 80
  ```

  - **The names** are the gate's make targets (`goldens golddump refshots refframes host hostunit hosttest oocheck
    enumcheck audit16 test`), `reference` (the first four) and `all` (every target, as no name). A name that is
    none of these is an error before anything runs. Which names a changed path needs is CLAUDE.md's map, read at a
    desk: a job's clone has no history.
  - **What a name needs of the reference is added,** and the log says so: `goldens` for `hostunit` and `test`, all
    four runs for `hosttest`. A job keeps nothing from an earlier run, so they are made each time.
  - A run of the gate marks the commit (`gate`), and the mark says the names.
  - The log's `time start` and `time end` lines are the gate's time (its budget is CLAUDE.md's).
- **A timed run, a long card run, `make timing` or `make atanref`** is a command of its own, `--cmd "make timing"`:
  a try, with no mark. A job keeps no file: what the run prints is in its log (`gate show`).
- **A job shares its build host with one other** (gate scaffold 4, issue 77): its command holds the host's lock
  shared, and each job is capped at 12 cores and 14 GB (`nproc` still says 24; nothing here sizes itself by it). **A
  figure the host's clock gives is taken on a quiet host:** the whole run with `--quiet-host`
  (`forge.py gate start wolf ... --cmd "..." --quiet-host`), or one step inside a command with `/gate/gate-quiet
  CMD`, which refuses outside a job ([../tools/builder/README.md](../tools/builder/README.md), "A quiet host for a
  timed step").
  - **By the host's clock:** the gate's own `time start` and `time end`, its record and the 25-minute budget's
    measure, taken on a shared host as every gate is; and any wall-clock time of a host tool, DOSBox-X's or a
    container's run. Nothing else is timed so today.
  - **By the emulators' own clocks, which a busy host doesn't move, so no quiet host:** every figure the card
    prints (oo2-test's cycles and the machine's `tm_ms`: the demos' and speed lines, the cast and CRC tests'
    times, the screens' and levels' times), and `make timing`'s log, which counts DOSBox-X's timer interrupts at
    fixed cycles (`reference/dosbox.conf`). `make atanref` times nothing.
  - The bounds `oo2-test` is given (`--timeout`) are the host's time, with room for a busy host: not measures.
- **A job's time limit is 90 minutes,** the wait for the host's lock (30 at most) included.

**The builder image** ([../tools/builder/Dockerfile](../tools/builder/Dockerfile)) holds everything a job needs, each
outside download pinned and made when the image is built. A job has no Docker:

- **it is the reference's machine:** `reference/Dockerfile`'s base and instructions, line for line, but for where
  the ia16 toolchain's four files come from (`make hostunit`'s `test/host/buildertest.py` fails when the two
  drift). Here they are fetched with the game data, and checked against the same SHA-256s by the same lines. So in a job `tools/ref/goldens.sh` makes each of the
  reference's runs in place: the same input folder, copied to the image's own `/w` and `/data`, the same list of
  variables, the same `tools/ref/inside.sh`, as the user `wolfref`, who can write only the run's output folder. The
  image's variable `WOLF_REF_USER` says so. What a job cannot give is the desk container's isolation: the run keeps
  the job's network, and can read the rest of the image. The checks against `reference/`'s SHA-256s are the same
  on both paths, and are the proof that it is the same machine;
- **id's code as imported,** which a clone of one commit does not hold: id's repository at the commit
  THIRD-PARTY.md names, less the seven files the import left out, as a git tree whose name must be
  `reference/REF`'s (`WOLF_REF_GIT`);
- **the audit's compiler,** clang 14, as `tools/audit16/Dockerfile` has it: `make audit16` runs the pass in place
  (`WOLF_AUDIT_HERE`);
- the host toolchain, `make`, Python and git, and **the SDK** at the version pinned below, for x86_64, fetched as
  below and checked against its SHA-256 (`OO2SDK`);
- **the game data** ("The game data", below), in `WOLF_DATA_DIR`: a checkout with no `private` gets a link to it.

A change to the Dockerfile, to `tools/builder/gate-data.sh`, `tools/wl6data.py`, `tools/data.md5` or
`reference/REF` makes a new image, built by the next run. The image is for x86_64 only (gcc-ia16 has no other
build). To try at a desk that the rest of it builds, without the game data and without the ia16 toolchain (the
step says so; the reference's runs cannot be made in such an image):

```
mkdir -p /tmp/ctx/tools/builder /tmp/ctx/reference && cp tools/builder/gate-data.sh /tmp/ctx/tools/builder/ \
    && cp tools/wl6data.py tools/data.md5 /tmp/ctx/tools/ && cp reference/REF /tmp/ctx/reference/
docker build --platform linux/amd64 --build-arg PRIVATE_DATA=skip -t wolf-builder:try -f tools/builder/Dockerfile /tmp/ctx
```

## The OO-2 SDK

- **Version 0.9.0** (OODOS 2.14.1's card, oocc 1.14.0, kit `oo2/0.15`), pinned in [../README.md](../README.md) (issue
  63, the owner's "as recommended on all four, pin SDK 0.9.0 first", 2026-12-27; 0.7.0 before it, issue 53, the
  owner's "as recommended", 2026-12-26; 0.4.0 before that, the owner, 2026-12-23). Nothing is built from the
  OOCS repos' sources. The runner's hosts are x86_64, so the gate's builder image holds the `linux-x86_64` build of
  the same version ("On the runner", above).
- Install it outside the repo, as DOOM and stax do:
  ```
  mkdir -p ~/oo2-sdk && cd ~/oo2-sdk
  V=0.9.0 P=linux-arm64          # or linux-x86_64, macos-universal
  U=https://assets.oneoffendeavors.com/oo-2/sdk/$V
  curl -fLO $U/oo2-sdk-$V-$P.tar.gz && curl -fLO $U/oo2-sdk-$V-$P.tar.gz.sha256
  sha256sum -c oo2-sdk-$V-$P.tar.gz.sha256 && tar -xzf oo2-sdk-$V-$P.tar.gz
  export OO2SDK=~/oo2-sdk/oo2-sdk-$V-$P
  ```
- The Makefile takes `OO2SDK` and calls its tools by full path. Read the SDK's development guide for the tools
  themselves (oocs's `docs/oo2-development.md`; the SDK's `README.txt` says where it is published).
- Moving to a newer SDK is its own unit, as DOOM's move to 0.3.0 was.
- The spikes (`spikes/`) stay as they were merged: they were built and measured on SDK 0.3.0, and their numbers are
  that SDK's.

### OOGS comes with the SDK

The port links OOGS, the OO-2's graphics, sound, input and timing library, as the pinned SDK carries it: from 0.4.0
the SDK ships `include/gs.h` with `include/gs/*.h` and `lib/oogs.lib`, built from the oogs commit its `VERSION.txt`
names. 0.4.0 had oogs `99c1a668`: G1 the core and G2 drawing. 0.7.0 has oogs `2c82d69f`, which adds G3 (transfers by
DMA: `gst_upload` moves a large rectangle by OODOS's `VID_WRITE`, and `gst_fload` loads a surface from a file), G4
(sound, `gs/gsn.h`) and G5 (scaled columns and sprite runs, `gs/gsr.h`). 0.9.0 has oogs `6310c63c`, whose code is
in a library bank of its own, `LIBCODE2` (oogs issue 21), so that OOGS and oocc's C library no longer share one 64 KB
bank. The port doesn't build oogs and pins no oogs commit of its own: a newer OOGS comes with a newer SDK. A program
includes `<gs.h>` and names `oogs.lib` after its sources, as `os.lib` is named (oocs `docs/oo2-development.md`,
"Building"). OOGS's calls are in oogs's `docs/reference.md`, `docs/drawing.md` and `docs/transfers.md`.

## The program

`build/WOLF3D.816` is id's code, the port's shared layer and the card's own (W2, issue 11):

- **id's 15 files** (the host build's list; `ID_VH.C` from W5), as they are in `wolf3d/`, each compiled by oocc after `src/port/borland.h`
  (by a two-line wrapper: oocc has no `-include`), without `--warnings-as-errors`; `make oocheck` decides which
  warnings fail. They are compiled through links in `build/oo/src/`: oocc looks for a quoted include beside its
  file first, and on a file system that ignores case a lower-case name (`WL_MENU.C`'s `"wl_def.h"`) can stay bound
  to a file an editor's save has replaced.
- **`src/port/`, shared with the host build:** the replacements for id's assembly and Borland's library; the
  headless 3D view, input and sound model with the virtual clock (the owner's decision 8 on issue 11, until W6, W7
  and W8 put OOGS in their place; the screen is W5's, below); id's memory manager over the heap (oocc's `malloc`, which takes its memory from
  OODOS and keeps a block within one bank: at most 65,529 bytes, and the host keeps the same limit); the page
  manager, whose 4 KB pages are slots cut from blocks of 15 at a bank's start (`mem_alloc` on the card); the tables'
  reader (`WOLFTAB.BIN`, below); `findfirst`; the ready line; the data sums (`sums.c`, below); and the screen's seam
  (`id_vl.c`, below).
- **`src/oo2/`, the card's own:** the start (`main.c`: OODOS 2.14 or later, the bundle, the settings folder, OOGS,
  the stack's report), the POSIX file calls over OODOS's (`posix.c`, DOOM's) and id's big transfers over
  `fs_read` and `fs_write` (below), the folder's names for `findfirst`,
  `printf` and `puts` copied to COM1 (`oosay.c`, DOOM's), and the screen on OOGS (`screen.c`, below). Built with
  `--warnings-as-errors`.
- **The code banks:** `tools/oo2link.py` (DOOM's, with the libraries as an argument) packs the files' code into
  `CODE` to `CODE14`, largest first, keeping room in the first bank for crt0 and `os.lib`'s code; oodos.lib is in
  `LIBCODE` and, from SDK 0.9.0, OOGS in `LIBCODE2`. It prints each bank's fill and the data's size.
- **The data bank** (RODATA, DATA and BSS, at most 65,535 bytes) keeps id's small arrays. The large ones are off it
  (the owner's decision 2 on issue 11): `actorat`, `objlist` and `statobjlist` are blocks InitGame allocates, and
  `redshifts` and `whiteshifts` blocks InitRedShifts allocates, each reached by a pointer, with id's indexing
  unchanged; `make oocheck` fails on a bare `sizeof` of any of them. `tilemap` and `spotvis` stay.
- **The card tests' text is off it** (W6, issue 15: the owner's decisions on the plan in comment 10200). oocc puts
  every string literal in RODATA, and 1.14 has no way to place constant data in another bank (`__far` on an object is
  refused; `#pragma rodata-name`'s data is still read through DBR). So `tools/oo2link.py --fartext` moves the
  literals of the files the Makefile's `OO2FARTEXT` names (`casttest`, `drawtest` and `crctest`: 3,700 bytes on SDK
  0.9.0) from RODATA to the end of each file's code, in its code bank, at the link; the C is unchanged. A literal
  moves only if every use of it and of its aliases is a 24-bit address (`ldx #^(S)` beside `lda #.loword(S)`, or a
  `.faraddr`), as printf and every library call takes it; any other use, a read through DBR, fails the link, by the
  file and its line. A pair whose first line carries a branch label (`Lxxxx: ldx #^(S)`) is refused today: such
  pairs occur in other files (WL_MENU, main and others), not in the three listed, and the pull request that adds such
  a file to `OO2FARTEXT` allows the label on the pair's first line only, never on its second (review F2 on issue
  15). A bank that holds moved text keeps its last byte free (oocc's ABI 9.3). `make hostunit` tests
  the step (`test/host/oo2linktest.py`). The data bank had 375 bytes free on 0.9.0 before the move and has 4,075
  after it (a record, not pinned).
- **`WOLFTAB.BIN`,** in the bundle: the tables id made with float and double (BuildTables' `finetangent` and
  `sintable`, CalcProjection's results for every view width) and the port's atan2's separators. `tools/mktables.c`
  and `tools/mkatan.py` make them as C, which the unit tests test, and `tools/mktabfile.c`, linked with that C, puts
  them in the file. Both builds read it at start into a block (`src/port/tables.c`), so the host build's check of
  its tables against the reference's (`make hostunit`) checks the file too.
- **The stack** is `STACK` bytes in the Makefile, in bank 0's shared pool; the program paints it at start and prints
  its deepest use at its end (`stack: N bytes below main, of S`), as DOOM does. It is 3,072 (the owner's decision 6
  on issue 13): the deepest use, plus the 576 bytes the program doesn't paint, plus at least 1 KB, rounded up to 512
  (the Makefile says why). The deepest use was 1,040 bytes below `main` on SDK 0.4.0, in id's start-up (W3) and
  again over all four demos' play (W4); on 0.7.0 it is 1,176, in the screens' test (1,144 in the menu's, the help's
  and the demos'), so 1,176 + 576 + 1,024 = 2,776, and 3,072 stands (issue 53).
- **Where things are found:** the program is `WOLF:/WOLF3D.APP/COMMAND.816`, a path OODOS gives a program from
  2.14 (`PROC_PATH`, by the SDK's `proc_path`). SDK 0.4.0's `argv[0]` was `""`; 0.7.0's is the program's path, but
  the program still asks OODOS for it. The program makes
  its folder, the bundle, the current folder, so id's bare names find the data, and an older OODOS, which can't
  give the path, is refused with a line that says so. id's `CONFIG.WL6` is in
  `SYSTEM:/Data/WOLF3D/` (`OO2_SETTINGS`), which the program makes if it isn't there.
- **Big reads are DMA from end to end** (the owner's "Big reads" on issue 11). `CA_FarRead` and `CA_FarWrite`,
  which every page, chunk, map and save goes through, and `_dos_write` and the tables' reader, make one call of up
  to 65,535 bytes to the platform's `OO2_FileRead` or `OO2_FileWrite` (`src/port/oo2port.h`). On the card that
  call is OODOS's `fs_read` or `fs_write` itself. FS_READ moves the sectors from the SD card into the kernel's
  sector cache on DMA channel 0, and from the cache into the buffer on channel 3, so the CPU copies none of them.
  The calls don't go through POSIX `read` and `write`, whose `int` answer is negative past 32,767 bytes. The
  64,000-byte title picture is one `fs_read`. On the host the same calls are `read` and `write`.
- **The pictures are expanded at build time** (S3's decision on issue 11). `tools/mkvgaexp.py` writes
  `build/VGAXHEAD.WL6` and `build/VGAXGRPH.WL6`, which are id's `VGAHEAD` and `VGAGRAPH` with the Huffman taken
  out: each chunk is laid out as `CAL_ExpandGrChunk` leaves it, except that the pictures and the tile8s are in rows,
  not in id's four planes (W5, the owner's decision 5 on its plan, issue 14): a picture's `w × h` bytes are its rows
  of pixels, as the card's linear pages hold them. The card's `CA_CacheGrChunk` (under `OO2_RAWGRAPHICS`) reads a
  chunk straight into its block. The tile8 chunk holds 35 of id's 72 tiles, so it is expanded only as far as its own
  bytes go, and the rest of its block stays zero, on both builds. The host build keeps id's Huffman over `VGAGRAPH`,
  then deplanes the chunk in the same way by one marked hook in `CAL_ExpandGrChunk` (`OO2_DeplaneChunk`,
  `src/host/screen.c`), and the data sums check the tool against it. The tool fails on a picture whose width isn't
  a multiple of 4 or whose size isn't its width times its height, and on a part of a tile8.
- **The screen** (W5, issue 14, the owner's decisions 2 to 8 on its plan). Each of id's three pages and its latches
  is a surface of the port's own: the pages 320×240 of 8 bits at a pitch of 320, id's 320×200 in their first 200
  rows, and the latches 320×200. The page shown is OOGS's 256-wide bitmap layer, doubled to 640×480 and scrolled by
  220 rows (`vscroll`), so id's 200 rows are centred with 40 black screen rows above and below. `src/port/id_vl.c`
  replaces id's `ID_VL.C`, `ID_VL_A.ASM` and `ID_VH_A.ASM`: it keeps id's offsets (`bufferofs`, `displayofs`,
  `ylookup`, 80 bytes a row) and maps them to a surface and a pixel, 4 to a byte of id's (a page is
  `SCREENSIZE`); it keeps id's palette as id set it, 6 bits a channel, and gives the card each entry rounded to 12
  bits by `(v·15 + 31) / 63`, id's own palette and its 6 red and 3 white shifts once only, at `InitRedShifts`'
  end (`OO2_KeepPalettes`, W6), so a shift in play is only the 512 bytes to the card; its fades are OOGS's `gsd_fade` at id's step counts; it packs the latches' pictures
  into their surface and finds each by its offset; and `VH_UpdateScreen` copies the marked update blocks as runs
  along each row of blocks. `ID_VH.C` stays id's, with its inline assembly (the text and the fizzle) in C, each change
  marked. Under `id_vl.c` is a small platform interface (`src/port/oo2port.h`, "The screen"): on the card OOGS
  (`src/oo2/screen.c`: `gst_upload`, by DMA from SDK 0.7.0, `gsl_fill` for a bar of 1,200 pixels or more and the
  CPU below it, `gsl_copy`, `gsd_layer`, `gsd_vsync`, `gsd_palette` and `gsd_fade`), and on the host four surfaces
  in memory (`src/host/screen.c`). id's palette is `GAMEPAL.OBJ`'s 768 bytes, and the sign-on picture `SIGNON.OBJ`'s
  64,000, written by `tools/omfdata.py` into `build/` (`build/host/gen/gamepal.c` for both builds, and
  `build/SIGNON.BIN`, a file of the bundle and of the host's run folders: SIGNON.OBJ's picture is too big for the
  card's data bank). `SignonScreen` draws it as id did, by `VL_MemToScreen`, from `OO2_Signon` (one marked line),
  whose block `MML_UseSpace` lets go, where id gave the picture's memory back (W5's second pull request, the
  owner's decision 11). `peekb (0xa000, offset)` reads the screen: the pixel of the plane `VL_VGAReadMap` chose, so
  `FinishSignon`'s bar takes its colour from the sign-on's top left, as on id's VGA.
  `CA_CacheScreen` draws through `VL_MemToScreen`, so `OO2_VGAMemory` is never given a screen and still stops the
  program (S1's note on issue 14).
- **With no option, `WOLF3D` runs id's attract loop** (W5, the owner's decision 8): the sign-on, the PG-13 screen,
  the title, the credits, the high scores and demo 0, on the virtual clock (below), forever. Run by hand, the screens
  pass as fast as they are drawn and faded.
- **The screens** (`-ooscreens N`, with `-ooshot I...`, `-ookey I K` or `-oohelp`, on both builds; W5, the owner's
  decisions 9 and 10). The program
  runs the attract loop and counts each screen it shows by id's `VL_FadeIn`, to N (1 to 32), then ends. For each it
  prints `wolf: screen I CHUNK PAGE PALETTE`: the last picture chunk drawn (`GFXV_WL6.H`'s number), a CRC-32 of the
  page shown (its 64,000 palette indexes) and one of id's palette as set (768 bytes). The card also prints each
  screen's time, a record never compared: `wolf: screen I time: drawn D ms, faded F ms` (from the fade out before it
  to its fade in, and the fade in itself). At a screen named by `-ooshot`, the host writes `SHOTi.BIN` (the page,
  then the palette), and the card prints `wolf: shot I` and holds the screen for 2 seconds of the machine's time,
  for `oo2-test`'s `screen` step. With `-ookey I K`, scan code K is pressed once screen I is shown: the next
  `IN_CheckAck` finds it in `LastScan`, as if the keyboard's interrupt had put it there (`src/port/input.c`), which
  is id's own way from the title into the menu (`-ookey 2 57`, the space bar). With `-oohelp` (and `-ooscreens 1`)
  the program shows id's `HelpScreens` once its start-up is done, in place of the attract loop, and the help's first
  page is screen 1. The sign-on is never faded in: it is screen 0 (label 0, `SIGNON` to `tools/screencheck.py`),
  counted at `FinishSignon`'s wait for a key, once its bar and "Press a key" are drawn, and `-ooshot 0` keeps it.
  `-ooscreens` goes alone: not with `-oosums`, `-oolevel` or `-oodemos`.
- **With `-oosums` the card stops once id's start-up is done** (W2). id's main runs `CheckForEpisodes`, then `InitGame` in full:
  the memory and page managers, the sound model, the cache manager's start (the headers, the picture table and the
  start font), `ReadConfig`, the tables and the view, the red shifts. Then the platform's `OO2_Started` prints the
  ready line (`src/port/ready.c`) and ends, before the title screen. The host build does the same with
  `-ooready`.
- **The data sums** (`-oosums`, on both builds: `src/port/sums.c`): after the ready line, the program reads all of
  the game's data through id's own calls. That is every VSWAP chunk by `PM_GetPage` (walls, sprites, sounds), every
  map by `CA_CacheMap`, every graphics chunk by `CA_CacheGrChunk`, every audio chunk by `CA_CacheAudioChunk`, and
  the settings' globals as start-up leaves them (after `ReadConfig`'s fix-ups and the `SD_Set*Mode` calls, the values
  the ready line also shows). It prints a CRC-32 of each, one `wolf: sum` line apiece, then a `wolf: sums` line with
  the count of each kind. The card also prints the machine time the sums took and the memory it holds, a record
  that is never compared.
- **The level mode** (`-oolevel E M` or `-oolevel all`, on both builds: `src/port/level.c`; W3, the owner's
  decisions on issue 12). After the ready line, the program starts a game as the menu does, `NewGame (gd_hard, E)`
  on map M, and runs id's own `GameLoop`, headless. Two marked hooks in id's code print the level's state: one in
  `GameLoop` once the level is set up (`OO2_Loaded`), one in `PlayLoop` after each tic, where the goldens take
  their step (`OO2_Tic`). Both do nothing without the option. The tic is `PlayLoop`'s first pass with no input:
  `CalcTics` waits on the shared virtual clock, so `tics` is 1 on both builds, then the doors, the push wall, each
  actor and the cast run. The state is one `wolf: level` line for each piece (the map planes, `tilemap`,
  `actorat`, `spotvis`, the actors, statics and doors, the areas, `gamestate`, the play loop's globals, and which
  chunks and pages are in memory): a CRC-32 of every field, each written at a fixed width, with pointers as
  numbers (an actor as its index, a state as its number in id's states sorted by name), so the two builds' layouts
  don't matter. On E1M1 each actor, static and door has a line of its own too. `-oolevel all` is E1M1 at load and
  a tic later, then each of the other 59 maps at load, set up one after another by the calls `GameLoop` makes
  between levels that change the state (`StopMusic`, `ClearMemory`, `SetupGameLevel`, `StartMusic`,
  `PM_CheckMainMem`). It skips the intermission, `DrawPlayScreen`, `PreloadGraphics` and `DrawLevel`, and runs no
  tic or cast on those maps. A map's state at load depends on the one before it in the same run (a door's `ticcount`, the push wall,
  a dressing's `itemnumber`), the same on both builds. At load there is also a `golden` line, the golden
  checksums' own fields, which `make hostunit` compares with demo 0's step 0 on E4M8 (`-oolevel 3 7`). The card
  also prints the machine time of each part, a record never compared.
- **The demos** (`-oodemos N`, on both builds; W4, the owner's decisions on issue 13). id's `DemoLoop` plays the
  first N of id's four demos (1 to 4), in id's order, in one run, as the reference does: demos 1 to 3 start from what
  the demos before them left. `ThreeDRefresh` draws the 3D view (W6): on the host in C (`src/host/view.c`), on the
  card through OOGS's G5 (`src/oo2/view.c`, below), and the play screen around it is drawn (W5), at the view size
  from `CONFIG.WL6` (15, 240 columns). Both builds are built with `OO2_GOLDEN`, so id's
  golden blocks are compiled, but on the card `DemoLoop`'s runs only with the option (`oo2_demos`), and without it
  the card is as it was. The checksums are the reference's own code, `reference/oo2ref_golden.c`, built with
  `OO2_GOLDBUF`, which the reference never sets: the same fields in the same order, stored into a buffer as they are
  gathered, one CRC over the buffer (`OO2_CrcOf`: on the card `src/oo2/crc816.s`, below), and each state's number by a binary search over the states
  sorted by address. `make hostunit` checks that this gives the reference's numbers: the binary search for every
  state, for NULL and for an address that is none (`wolf3d -oostates`), then the four demos' lines and records by
  the host build against the same build without `OO2_GOLDBUF` (`build/host/wolf3d-plain`), which makes them as the
  reference does. The host writes `GOLDEN.TXT` (and `GOLDEN.BIN`, each step's record); the card prints each line on
  COM1 as `wolf: golden D S CRC`, and each demo's end as `wolf: golden D end S playstate P` (`src/oo2/demos.c`).
  The card also prints each demo's time, a record never compared: `wolf: demo D steps S: logic, poll, cast,
  gather, crc, line, total`, in ms of the machine's clock (gather is the fields into the buffer, crc the CRC over it
  and the line's making, up to `OO2_GoldenGathered` and `OO2_GoldenLine`), and the tics a second of the logic alone and with the cast
  (4 a step). One marked hook in id's `PlayLoop`, `OO2_Phase`, just before `ThreeDRefresh`, ends the logic's part;
  `pl_idle` says when `PollControls`' wait on the virtual clock is over. With `-oodump D S` too, the card prints
  step S of demo D's record in hex after its line (`wolf: dump ...`), which `tools/democheck.py` compares with the
  host's, field by field.
- **The CRC** of the sums, the level and the demos is zlib's, by a table in 16-bit halves, so the 65816 does no
  32-bit arithmetic for each byte (`src/port/crc.c`). On the card `OO2_CrcOf`, the demos' one CRC a step and the
  sums' and the level's of a whole piece, is 65816 assembly (`src/oo2/crc816.s`; W4, the owner's decision 3 on
  issue 13), with the same table made by the assembler and kept in its code bank; crc.c's
  is its C reference, named `OO2_CrcOfC` on the card, and the host build runs the C. `WOLF3D -oocrctest`
  (`src/oo2/crctest.c`) compares the two on the card: zlib's check value, every length to 300 bytes at four
  offsets, each byte value alone and first of two, random lengths past the largest record at random places, and
  buffers at a bank's start and ending at its second-last byte (no C object crosses a bank, oocc's ABI 9.3), the
  longest 65,535 bytes. It prints `wolf: crctest N cases, B bytes, 0 differ: pass`, or each difference and
  `wolf: FAIL`; it fails too on a compare of nothing or on CRCs that never vary. Then, a record never compared,
  each one's time a byte. `test/crc.test` runs it, in `make test`.
- **The ray cast,** id's `WL_DR_A.ASM`'s `AsmRefresh`, is 65816 assembly on the card (`src/oo2/cast816.s`; W6, the
  owner's decision 2 on its plan, issue 15): it traces each column's ray through `tilemap`, marks `spotvis`, and
  calls id's own C Hit routines (`WL_DRAW.C`), which work out the height and the post. `src/port/raycast.c`, S1's
  C, is its reference, named `OO2_CastRaysC` on the card, and the host build runs the C. `WOLF3D -oocasttest N`
  (`src/oo2/casttest.c`) compares the two on the card, once id's start-up is done, over the first N of S1's 1,000
  random views (its map and its seed, `spikes/raycast/`) at widths 320, 256, 240 and 160, then 8 fixed views of its
  push wall from each side, which the random views reach only after 984: column by column, everything the cast
  and the Hit routines leave (the steps, the tiles, the intercepts, `tilehit`, the height, the post being built and
  the state carried to the next column and frame), then each view's posts as `OO2_DrawPost` is given them,
  `spotvis` and `wallheight`; and one view in sixteen in one call too, each build's timed. It prints
  `wolf: casttest N views, C columns, P posts, S cells, 0 differ: pass`, or each difference and `wolf: FAIL`; it
  fails too on a compare of nothing, or if the C's results don't vary: each of the C's 32 routes taken (each kind of
  hit in each quadrant, the doors and the push wall passed, the angle's wraps), a wide post, `spotvis` marked. Then,
  a record never compared, the routes' counts and each width's time a frame by the assembly and by the C.
  `test/cast.test` runs it, in `make test`, with N 64 (the owner's decision 1 on the test audit, issue 66; 250
  before): 74 views, with 2 fixed views of shut doors after the push wall's, which hit each kind of door at angles 90
  to 180, the two routes the 64 random views don't reach. The whole test takes 171 s of the card's time, the
  arithmetic section and `DrawScaleds`'s sections below included: 41 s before the views and 11 s in them (issue
  66's pull request; 487 s with 250 views before it). The per-column `CalcHeight` compare and the draw sections'
  in-view compares run only in the timed views, one group of four in sixteen.
- **`CalcHeight`, `FixedByFrac` and the 8086's divide** (`OO2_IDiv`) are 65816 assembly on the card too, in
  `src/oo2/cast816.s` (W6's `CalcHeight` pull request, issue 15: the owner's decisions on its plan, comment 9752).
  id's Hit routines call the assembly `CalcHeight`, and every caller of `FixedByFrac` and `OO2_IDiv` (the view's
  set-up, `TransformActor`, `TransformTile`, and the game's own movement and sound) the assembly's. Their C
  references are on the card as `CalcHeightC` (`WL_DRAW.C`) and `FixedByFracC` and `OO2_IDivC`
  (`src/port/fixed.c`); the host runs the C. On the card `CalcHeightC` calls the assembly `FixedByFrac` and
  `OO2_IDiv`, which are compared on their own, so its compare checks `CalcHeight`'s own steps around them (the
  differences, the `mindist` clamp, `nx >> 8`, the divide's hand-over). `-oocasttest` compares them: first its
  arithmetic section, each pair of a set of edge values and 10,000 random cases of `FixedByFrac` and of the divide,
  then of `CalcHeight` at each width (`mindist`'s edges, negative and far `nx`, `nx >> 8` negative as an int, each
  with the width's `heightnumerator` and with one too big for the assembly's divide, and 2,500 random views, one in
  eight with a random `heightnumerator`), then in each view, after each of the assembly's columns, `CalcHeight`
  against `CalcHeightC` from what the column left. The assembly counts its own paths (`OO2_IDiv`'s divide and its
  hand-over to the C, `CalcHeight`'s calls, clamp and divides handed to the C): in the arithmetic each count must
  be what the inputs mean, and each path must be taken, both sides where both must occur. In the views the counts
  are a record: S1's views never clamp `CalcHeight` nor hand its divide to the C, so only the arithmetic's edges
  take those paths. It fails too if a kind's results never vary, and it prints `wolf: casttest arithmetic: ...`
  with the counts.
- **`DrawScaleds`'s steps and `ThreeDRefresh`'s clear** are 65816 assembly on the card too, in `src/oo2/cast816.s`
  (W6, issue 15: the owner's decisions on the plan in comment 9959). Each is a function of id's lines in
  `WL_DRAW.C`, which id's C calls, and on the card that function, named with a `C` after it, is the assembly's
  reference; the host runs the C. `OO2_Transform` is `TransformActor`'s and `TransformTile`'s shared arithmetic
  (newx, newy, the screen x and the height, from the point less the view and the object's size); `OO2_SeenNear` the
  actors' test of their tile and its eight neighbours; `OO2_NextStatic` the statics' loop's skips of the deleted and
  the unseen; `OO2_Farthest` the sort's search for the farthest object not yet drawn, id's `<` keeping the first of
  equal heights; and `OO2_ClearSpotvis` the `memset` of `spotvis`, with 16-bit stores (the host keeps the
  `memset`). `-oocasttest` compares them in sections of its own (`src/oo2/drawtest.c`), before its views and then in
  each: `OO2_Transform` at `mindist`'s edges, 64 tiles away and at the edges of 32 bits, at both sizes and each
  width, then 10,000 random cases (one in eight with a random `scale`, `centerx` or `heightnumerator`), then at
  every tile each view's `spotvis` marks; `OO2_SeenNear` at every tile with all its neighbours in the map, over
  random patterns and over one group of four views in sixteen; `OO2_NextStatic` through random lists of up to 400
  statics, a quarter deleted; `OO2_Farthest` through id's whole sort of lists of 0 to 50 objects, with ties, equal
  heights, and heights past 32000 and negative; and the clear, every byte and the bytes beside. The assembly counts
  its paths (`oo2_dpaths`): each count must be the test's own reckoning from the inputs and none may be 0. It fails
  too on a compare of nothing or results that never vary, and it prints `wolf: casttest draw: ...` with the counts
  and, a record, its time before the views and in them.

## The card

`make card` builds `build/wolf.img` from the SDK's OODOS card:

- **`build/WOLF.OOF`,** an 8 MB OOFS volume of the port's own (as spike S3 and DOOM's `GAMES.OOF`), put beside
  `SYSTEM.OOF`. At boot the card's `Startup` mounts it read-only as `WOLF:` and makes it the current folder.
- On it **`WOLF3D.APP`,** the bundle (spec.md, "What it is"; a folder flagged as one, as DOOM's `DOOM.APP`): the
  program as `COMMAND.816`, its manifest `INFO` (`src/oo2/INFO`: `NAME`, `CREATOR`, `REQUIRES` and `COMMAND`),
  `WOLFTAB.BIN`, `SIGNON.BIN` (the sign-on picture, above), and the data files. These are the eight `.WL6` files, except that in place of `VGAGRAPH`, `VGAHEAD`
  and `VGADICT` the bundle has `VGAXGRPH` and `VGAXHEAD`, the pictures expanded (above). The folder's type is `APPL` and its creator `wolf`, a private code, all
  lower case, until the owner's registration of `WOLF` reaches an SDK (the owner's decisions 4 and 5 on issue 11).
  Typing `WOLF3D` runs it: the shell finds `WOLF3D.APP` in the current folder, and the program finds its bundle by
  its own path.
- `oofs bundle` is not part of the build: its check wants `COMMAND`'s name as the program's file (`WOLF3D.816`),
  where OOFS's spec and OODOS run `COMMAND.816`, so it reports that one problem, on SDK 0.4.0 and on 0.7.0 alike. The
  owner files it on oofs.
- **id's settings,** `CONFIG.WL6`, in `SYSTEM:/Data/WOLF3D/`, outside the bundle (spec.md, "Saves and settings").

The data is checked against `tools/data.md5` before the volume is made: a missing or wrong file stops the build. The
card carries the game data, so it is for the owner's own testing, never published.

## The test

`test/wolf.test` boots the card, waits for the screen's `WOLF:/>` prompt, and types `WOLF3D -oosums`. It waits for
the program's OOGS line and then its stack's report, which comes after the ready line and the sums. A `wolf: FAIL`
line fails the test, after a line that says why. The reasons are: OODOS older than 2.14, the bundle not found,
OOGS not starting, or the program ending before id's start-up, the sums and the shutdown were done (a `Quit`,
whose message reaches COM1 too). A stack that overflowed fails the test too, and so does a line that never comes.

The ready line says what id's start-up read and made: the data's extension, the view size and the view it gave, the
sound, music and digitised sound modes, the mouse and joystick settings and a CRC of the keys and buttons, a CRC of
the high scores (all from `CONFIG.WL6`), the page file's header, the digitised sounds' count, the projection's scale
and a CRC of the tables. `make test` runs the host build the same way (`-oosums`, in `build/host/ready/`). Then
`tools/cardcheck.py` fails if the card's ready line is not the host's, and names the fields that differ.

`tools/sumcheck.py` compares the two lists of sums entry by entry. It names each entry that differs, is missing
from the card, is extra, or appears twice. It also fails if a kind has no entries, if a `wolf: sums` count doesn't
match the entries, or if every one of the host's CRCs is the same. The host reads the pictures from `VGAGRAPH` by
id's Huffman, and the card reads them from the expanded files, so the compare is also the check of
`tools/mkvgaexp.py`.

`test/screens.test` boots the card again and types `WOLF3D -ooscreens 5 -ooshot 0 2 5`: the sign-on, the PG-13
screen, the title, the credits, the high scores and the play screen with the status bar, and pictures of the sign-on
(its bar's colour read back by `peekb`), the title and the status bar.
`test/menu.test` types `WOLF3D -ookey 2 57 -ooscreens 3 -ooshot 3`: the space bar at the title, then the main
menu, and its picture. `test/help.test` types `WOLF3D -oohelp -ooscreens 1 -ooshot 1`: the help's first page
(the card's first run of `CA_CacheMarks` over the expanded pictures), and its picture. Each test's `# screens:`
line names each screen's picture. `make test` runs the host build with what each test types, in
`build/host/<test>/`. `tools/screencheck.py list` compares the two lists of screens, entry by entry: an entry that
differs, is missing, is extra or appears twice fails, and so does a screen whose chunk isn't the one the test names,
on either side, a `wolf: FAIL` line, and a list whose pages' CRCs are all the same (a compare of nothing).
`tools/screencheck.py shot` compares each picture with the host's `SHOTi.BIN` in every pixel: each of the 64,000
pixels, through the card's rounding, at all four of its screen pixels (the layer doubles it) in rows 40 to 439, and
the rows above and below must be entry 0's colour. It names the first differences, then prints the pixels compared,
how many differ and the colours seen, and it fails on a host picture of fewer than 8 colours or a card picture that
isn't 640×480. The pictures (`build/shot-<test>I.ppm`) are made from the game data and stay in `build/`.

### The reference's screens

The card's screens are checked against the host's, and both are drawn by the port's `src/port/id_vl.c`. So the
host's are held to id's own (W5's second pull request, the owner's decision 9; review V1 on issue 14): `make
refshots` builds the reference again with `-DOO2REF_SHOTS` ([../reference/README.md](../reference/README.md), "The
screens") and runs it in DOSBox-X once for each screens' test, with what the test types less `-ooshot`. id's own
VGA code draws each screen, and at the end of each `VL_FadeIn`, as the port counts them, the reference keeps the
page the CRTC shows, read back from the VGA's four planes, and the DAC's palette, as `SHOTi.BIN` in
`build/refshots/<test>/`: every screen, the sign-on (screen 0) too, not only the shots. Their
SHA-256s must be `reference/shots.sha256`'s.

`make hosttest` then runs each test's line on the host with every screen kept (`-ooshot 0` to N), in
`build/host/ref/<test>/`, and `tools/screencheck.py ref` compares the two: each screen's page and palette CRCs
with the reference's (every screen), and the two files in every one of the 64,000 pixels and the 768 bytes of the
palette, the first differences named by place and entry. A screen one side has and the other doesn't fails, and so
do a reference picture of fewer than 8 colours and pages that are all the same (a compare of nothing). On the
sign-on alone, the 35 lights id's `IntroScreen` draws from the machine it runs on (its main memory, EMS and XMS
columns and the boxes for the mouse, joysticks and sound cards, by its own `VWB_Bar` calls) are left out and counted:
DOSBox-X's machine has a mouse, XMS and more memory than the OO-2 gives id's manager (the owner's decision on issue
14; a sign-on lit from what the OO-2 has is issue 56). Every other pixel of it, `FinishSignon`'s bar in `peekb`'s
colour included, must be id's, and the card's sign-on must be the host's in every pixel. `make
hosttest` fails if `build/refshots/` is missing or older than its inputs (run `make refshots`).

### The reference's frames

From W6 (issue 15) the host draws the 3D view: id's `WL_DRAW.C` and `WL_SCALE.C`, with S1's C ray cast, and its
posts and runs drawn in C by the compiled scalers' rule (`src/host/view.c`), the rule the card's G5 draws by.
So the host's frames are held to id's own (the owner's decision 4 on W6's plan): `make refframes` builds the
reference again with `-DOO2REF_FRAMES` ([../reference/README.md](../reference/README.md), "The frames") and plays
demo 0 in DOSBox-X. At each frame, once the view and the weapon are drawn and before the fizzle and the flip, the
reference writes the view's CRC-32 to `build/refframes/FRAMES.TXT`, and keeps the first frame whole, FRAME0.BIN.
Their SHA-256s must be `reference/frames.sha256`'s, and those files no more (a frame's file the reference keeps
that no SHA-256 pins fails).

`make hosttest`'s run of the four demos writes the same lines (`reference/oo2ref_frames.c`, compiled into the host
build), and `tools/framecheck.py` compares its frames of demo 0 with the reference's, line by line: the same
demo, frame, step and CRC, none missing and none extra, and FRAME0.BIN in every pixel. It names the first frames
that differ, with their steps; `-ooframe D F` on both sides keeps such a frame whole. It fails as a compare of
nothing on fewer than 2 frames, on frames that all have the same CRC, and on a first frame of fewer than 8
colours. `make hosttest` fails if `build/refframes/` is missing or older than its inputs (run `make refframes`).

The gate compares demo 0's frames only. At milestones all four demos' frames are compared by hand, as the long
card runs are (below, "The test"): run the reference with all four, `OO2REF_DEMOS=4 tools/ref/goldens.sh $(cat
reference/REF) build/refframes4 -DOO2REF_FRAMES` (`frames.sha256` pins demo 0's run only, so
it is not checked), then `python3 -I tools/framecheck.py build/refframes4 build/host/run` after `make hosttest`,
whose run plays the four demos; the result goes on the milestone.

`test/level.test` boots the card again and types `WOLF3D -oolevel 0 0`, then waits for the stack's report as
`test/wolf.test` does. `make test` runs the host build the same way, in `build/host/level/`, with what the test
types. `tools/cardcheck.py`
compares the two ready lines, and `tools/levelcheck.py` the level lines, entry by entry, keyed by map, phase,
piece and record, with sumcheck's rules: an entry that differs, is missing, is extra or appears twice fails, and
so does a `wolf: levels` count that doesn't match. It also fails if the host has no E1M1 line at load or at the
tic for a piece or a kind of record, if E1M1's tic lines are its load lines in the actors, `gamestate`, the
globals or `spotvis` (the tic changed nothing), if no actor's state or `ticcount` differs between the two (no
actor thought: the cast alone changes the clock, `spotvis` and the view), or if a kind of record's CRCs are all
the same. With `-oolevel all` it also fails if a piece's CRCs at load are the same on every one of maps 1 to 59
(E1M1 left out, so its own load and tic can't make the two values). `spotvis`, `pages` and `grcached` are left out
of that, being the same on those maps by what the loop does: the first two are what E1M1's tic left, as only the
cast marks `spotvis` and asks for wall pages, and no level load caches a graphics chunk. They are still compared
entry by entry.

`test/demos.test` boots the card again and types `WOLF3D -oodemos 1 -ooframeshot`, then waits for the stack's
report. `make test` runs the host build with what the test types, in `build/host/demos/`. `tools/cardcheck.py` compares the ready
lines, and `tools/democheck.py` writes the card's golden lines back as a `GOLDEN.TXT` (`build/demos.txt`, CR LF) and
compares it with the host's, line by line. At the first line that differs it fails, naming the demo, the step and
both lines, and the `-oodump D S` that would print the card's record of it; a line the card is missing is named
as missing. It fails too on more or fewer lines than the host's, on a demo with no step line or no end line on
either side (a compare of nothing), on a `wolf: FAIL` line, on a stack that overflowed, and when there is no stack
line at all. The card's lines must also be the first lines of the reference's own `build/goldens/GOLDEN.TXT`, for
any N, so `make goldens` must have been run (review D3 on issue 13): a missing file fails, and the first card line
that isn't the goldens' is named. With all four demos it also checks the card's file against the goldens' hash
(`reference/goldens.sha256`), so the card is tied straight to id's program. A record from `-oodump` is compared
with the host's `GOLDEN.BIN` record of that step, and each field that differs is named with both values:

```
democheck: demo 0 step 25 actor 57 hitpoints: the host's 50, the card's 49
```

To ask for a record, copy `test/demos.test` to `build/`, add `-oodump D S` to its `WOLF3D` line, run it with
`oo2-test` as the Makefile does, and give its transcript to `tools/democheck.py` with the host's run folder.

**The card's 3D view** (W6's third pull request, issue 15) is drawn by G5 (`gs/gsr.h`, `src/oo2/view.c`): one
texture over the machine's memory from $010000, a set for each of the three pages opened at the view's first frame
there (and again when the view size changes), a frame's wall posts in one `gsr_cols`, the sprites' runs and then
the weapon's in `gsr_runs`. A refusal from any of G5's calls stops the program with `wolf: FAIL`, naming the call
and OOGS's error. For G5, no column may leave its 64 KB bank: the page manager puts its pages 64 bytes into each
bank it is given (`OO2_PAGEPAD`, `src/port/id_pm.c`), so a sprite's corrected top, at most 63 bytes before its page,
stays in it; the host stops on a run whose column would leave its bank in that layout (`src/host/view.c`), so
`make hosttest`'s four demos check it for every sprite they draw.

In the demos the card prints each frame's line, `wolf: frame D F S CRC`: the demo, the frame, the step after it and
the CRC-32 of the view's indexes, the fields of the host's `FRAMES.TXT` (the reference's, above, "The reference's
frames"). `tools/democheck.py` compares them with the host's, line by line: at the first that differs it fails,
naming the frame, its step and both CRCs (`-ooframe D F` keeps the host's whole); it fails too on a frame missing or
extra, on no `FRAMES.TXT`, and on frames whose CRCs are all the same. With `-ooframeshot` both builds keep demo 0's
first frame, once drawn, as shot 0: the card holds it on its screen for the test's picture
(`build/shot-frame0.ppm`), and `tools/screencheck.py` compares it with the host's `SHOT0.BIN` in every pixel, the
palette and the page shown with it.

In the demos both builds also give a line for each palette set (W6's fourth pull request, the owner's decision 7 on
W6's plan): the card prints `wolf: palette D S CRC`, the CRC-32 of the 256 12-bit words it sent, which for id's
palette and its shifts are kept from `InitRedShifts` (`OO2_KeepPalettes`, `src/port/id_vl.c`); the host writes
`PALETTE.TXT`, the CRC of `VL_SetPalette`'s rounding made again for the line. `tools/democheck.py` compares them as it
compares the frames, so the card's kept palettes are held to the rounding entry for entry; demo 0 sets 88, of 7
palettes.

At each demo's end the card prints its speed line, a record never compared, by the machine's clock (cycles at 10,230
a ms):

```
wolf: speed 0 frames 691 (view 240 x 120): cast 94218, walls 17531 (133870 posts, 165840 columns), sprites 63601 ...
```

Each part is summed over the demo's frames (`src/oo2/view.c`, `src/oo2/demos.c`): `cast`, from the logic's end to
`WallRefresh`'s, less the clear (`OO2_Walls`, a marked line in `ThreeDRefresh`, parts the two); `walls`, the
frame's `gsr_cols`; `sprites`, `DrawScaleds` with its `gsr_runs` (`G5`) apart; `weapon`, `DrawPlayerWeapon` to the
frame's end; `clear`, the two fills; `show`, the flip, with its wait for the display's blank (`vsync`) apart;
`other`, the rest of the cast phase (the fizzle, the flip's bookkeeping); `logic`, with `VL_SetPalette`'s sets
apart; `poll`; and `test`, the test's own costs: the golden checksums' gather, CRC and line, the frame's CRC and the
palette lines. The frames a second are given with them and without them (`without the test's`), and the cycles a
wall column, a sprite run, the weapon and a frame drawn (the clear, the walls, the sprites' G5 and the weapon). With
`-oodemos` the card also prints, once, what each part of a palette set costs, 64 of each (`wolf: palettes kept`).
The demo's own record (`wolf: demo D steps ...`) counts the drawing and the frame's CRC in its `cast`.

**Other view sizes** (`-ooview N [S]`, on both builds; W6's fourth pull request, the owner's decision 6 on W6's
plan): view size N from frame S of each demo (0 if S is left out), as id's menu changes it (`NewViewSize`, then the
border on each page, but at 20, past the menu's 19, where id's border would be drawn off the screen;
`src/port/video.c`), up to four times a run. At any size but the demos' own 15 the game isn't id's (the logic reads
the view's width), so such a run is held to the other build only. By hand, outside the gate, `make demoview
VIEW="N [S N S ...]"` plays `test/demos.test`'s demos with them on the card and the host (`build/host/demoview/`),
and `tools/democheck.py` compares the golden lines, frames and palettes, with the goldens too at `VIEW=15` (which
needs `make goldens`), then prints the card's speed line. W6's speed report is `make demoview` at 10, 15 and 20, and
`VIEW="10 200 20 400"` for a change of size within a demo, both ways, on one runner:

    forge.py gate start wolf --ref BRANCH --sha SHA --runner R --cmd "make demoview VIEW=10"
    forge.py gate start wolf --ref BRANCH --sha SHA --runner R --cmd "sh tools/rungate.sh goldens && make demoview VIEW=15"

**All four demos, at a milestone** (the owner's decision 4 on issue 13): change `-oodemos 1` in `test/demos.test` to
`-oodemos 4` and run `make test`. The host plays the same, and the card's bound goes from 900 s to 5,400 s. Demos 1
to 3 can't be played alone: each starts from what the demos before it left. Put the change back afterwards, and
report the result on the milestone.

**Every map, at a milestone** (the owner's decision on issue 12): change `-oolevel 0 0` in `test/level.test` to
`-oolevel all` and run `make test`. The Makefile reads the option from the test, so the host runs the same, and the
card's bound goes from 300 s to 900 s. The card then sets up each of the other 59 maps after E1M1 and prints each
at load: about 4 minutes of the card's time, which is why it isn't in `make test` itself. Put the change back
afterwards, and report the result on the milestone.

**All 1,000 of the cast test's random views, at a milestone** (the owner's decision on review F3 on issue 15):
change `-oocasttest 64` in `test/cast.test` to `-oocasttest 1000` and run `make test`. The card's bound goes from
1,200 s to 3,900 s: the run was about 22 minutes of the card's time before `DrawScaleds`'s sections; their part in
the views now runs only in the timed views (11 s in 8 of them), so about 24 minutes, an estimate until the next
milestone's run. Put the change back afterwards, and report the result on the milestone.

## The game data

The port needs Wolfenstein 3D's data files, from the owner's copy of the registered game (`.WL6`). The set is `VSWAP` (walls, sprites and digitised sounds),
`GAMEMAPS` and `MAPHEAD` (the levels), `VGAGRAPH`, `VGAHEAD` and `VGADICT` (pictures and fonts), and `AUDIOT` and
`AUDIOHED` (the AdLib and PC speaker sounds and the music), each with the set's extension, and id's settings file
`CONFIG.WL6`, whose view size and sound mode the goldens (spike S4) depend on. `WOLF3D.EXE` is not part of the
port's data.

It is never in git. Put your own copy in `private/`, or let `make data` fetch it from where a private settings file
says. Either way each file's size and MD5 are checked against [../tools/data.md5](../tools/data.md5):

```
set -a; . <your private settings file>; set +a      # WOLF_DATA_URI=s3://.../WOLF3D/, never committed
make data                                           # fetches each file not in private/ or not matching, then checks
```

- `WOLF_DATA_URI` is a folder: `s3://...` (fetched with the `aws` command, as DOOM's `make wad` does) or a local
  folder. It is never printed.
- A file already in `private/` at its size and MD5 is not fetched again; with all nine in place `make data` fetches
  nothing and needs no `WOLF_DATA_URI`.
- Each file is fetched to `NAME.part`, checked, and only then put in place: **a file that doesn't match is refused**
  and deleted, and `make data` fails.

`tools/wl6data.py check private` checks the data without fetching (`make card` runs it). The OOCS team keeps the
data in its private assets bucket, beside an `index.md` that lists each file's size, MD5 and SHA-256 and who uses
it; the bucket's name is in the team's private settings, not here.

**On the runner** the data is in the builder image: its build fetches the same files from where the repository's
setting `GATE_DATA` says, with a read-only key, both given to that one step as secrets and kept in no layer
(`tools/builder/gate-data.sh`), and checks each against `tools/data.md5` with `tools/wl6data.py`, as `make data`
does: a missing or wrong file fails the image's build. The setting is two entries, each a folder's address, a tab
and a destination: `data/` for the game data's folder, and `ia16/` for the folder that holds the ia16 toolchain's
four package files ([../reference/README.md](../reference/README.md#the-image)), of which only those four are
taken. The image stays in the fleet's registry, and is as private as the data.

`private/` and the data files' extensions are gitignored. In a worktree, `private` is one symlink to the main
checkout's. A card image made with the data on it is for the owner's own testing, and is never published.

**Tests and the data:** a test that needs the data and doesn't find it **fails** with a message saying so. It never
skips (CLAUDE.md).
