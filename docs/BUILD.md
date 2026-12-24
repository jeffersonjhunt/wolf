# Building

```
export OO2SDK=~/oo2-sdk/oo2-sdk-0.4.0-linux-arm64    # the SDK, below
make data                                            # the game data into private/, checked (below)
make clean test                                      # build, make the card, and run its test headless
```

| Target | What it does |
| --- | --- |
| `make` | `build/WOLF3D.816`, its map and its labels: id's files, `src/port/` and `src/oo2/` compiled by oocc (below, "The program"), each file's code put in a code bank of its own by `tools/oo2link.py`, and linked with the SDK's `oogs.lib` |
| `make data` | fetches the game data into `private/` and checks it (below); fetches nothing if `private/` already matches |
| `make card` | `build/wolf.img`: the SDK's OODOS card, with the port's volume and id's settings on it (below) |
| `make run` | boots that card in the emulator: type `WOLF3D` at the prompt (Ctrl-] then q to quit) |
| `make test` | runs `test/wolf.test` on the card, headless, with `oo2-test` (transcript in `build/test.log`), and compares the card's ready line with the host build's (`tools/cardcheck.py`) |
| `make goldens` | the golden reference: id's code as imported, built for DOS and run in DOSBox-X in a container; its checksums and tables go to `build/goldens/` and are checked against `reference/goldens.sha256` ([../reference/README.md](../reference/README.md)). Needs Docker and the game data, no SDK |
| `make host`, `make hosttest` | the host build, and its tests against the goldens ([w1-host-plan.md](w1-host-plan.md)) |
| `make oocheck` | id's files and `src/port/` compiled with the SDK's oocc (`cc65 -t oodos -O -W +port32`), as the card compiles them: fails on any error, on a warning of lost bits (a shift past the width, a constant overflowing, a pointer made an int or an int a pointer, a comparison always true or false, a format that doesn't fit), and on a port32 warning (a 32-bit value narrowed, or 16-bit arithmetic widened) that `tools/oocheck/reviewed.txt` doesn't give a reason for, or a reason no warning matches; and on a bare `sizeof` of an array moved off the data bank (`sizeof(actorat)`: below). id's files are built without `--warnings-as-errors` (the owner's decision 6 on issue 11), the port's and the card's (`src/port/`, `src/oo2/`) with it |
| `make enumcheck` | oocc and the host compiler agree on the size and signedness of each of id's enum types (`tools/enumcheck.py`) |
| `make clean` | removes `build/` |

Every build target first checks that `OO2SDK` is the version, the kit and the card [../README.md](../README.md) pins
(its `share/oo2/sdk.conf`), and stops if it isn't. `make data` and `make clean` need no SDK. After switching SDKs,
run `make clean`: the new SDK's files may be older than what the old one built.

**On a shared machine,** heavy runs take the machine's gate lock: `make test GATE="<oocs>/tools/gate.sh LOG"` runs
`oo2-test` under it (oocs `tools/gate.sh`; the output goes to `LOG`, which ends with `exit N`).

The golden reference (`make goldens`, [../reference/README.md](../reference/README.md), from spike S4) builds id's
code for DOS with gcc-ia16 and runs it in DOSBox-X, all inside a container image `reference/Dockerfile` defines:
nothing is installed on the host. It takes the gate lock as `make test` does: `make goldens GATE="..."`.

## The OO-2 SDK

- **Version 0.4.0** (OODOS 2.14's card, oocc 1.11.0, kit `oo2/0.15`), pinned in [../README.md](../README.md) (the
  owner, 2026-12-23). Nothing is built from the OOCS repos' sources.
- Install it outside the repo, as DOOM and stax do:
  ```
  mkdir -p ~/oo2-sdk && cd ~/oo2-sdk
  V=0.4.0 P=linux-arm64          # or linux-x86_64, macos-universal
  U=https://assets.oneoffendeavors.com/oo-2/sdk/$V
  curl -fLO $U/oo2-sdk-$V-$P.tar.gz && curl -fLO $U/oo2-sdk-$V-$P.tar.gz.sha256
  sha256sum -c oo2-sdk-$V-$P.tar.gz.sha256 && tar -xzf oo2-sdk-$V-$P.tar.gz
  export OO2SDK=~/oo2-sdk/oo2-sdk-$V-$P
  ```
- The Makefile takes `OO2SDK` and calls its tools by full path. Read oocs `docs/oo2-development.md` for the tools
  themselves.
- Moving to a newer SDK is its own unit, as DOOM's move to 0.3.0 was.
- The spikes (`spikes/`) stay as they were merged: they were built and measured on SDK 0.3.0, and their numbers are
  that SDK's.

### OOGS comes with the SDK

The port links OOGS, the OO-2's graphics, sound, input and timing library, as the pinned SDK carries it: from 0.4.0
the SDK ships `include/gs.h` with `include/gs/*.h` and `lib/oogs.lib`, built from the oogs commit its `VERSION.txt`
names (0.4.0: oogs `99c1a668`, G1 the core and G2 drawing). The port doesn't build oogs and pins no oogs commit of
its own: a newer OOGS comes with a newer SDK. A program includes `<gs.h>` and names `oogs.lib` after its sources, as
`os.lib` is named (oocs `docs/oo2-development.md`, "Building"). OOGS's calls are in oogs's `docs/reference.md` and
`docs/drawing.md`.

## The program

`build/WOLF3D.816` is id's code, the port's shared layer and the card's own (W2, issue 11):

- **id's 14 files** (the host build's list), as they are in `wolf3d/`, each compiled by oocc after `src/port/borland.h`
  (by a two-line wrapper: oocc has no `-include`), without `--warnings-as-errors`; `make oocheck` decides which
  warnings fail. They are compiled through links in `build/oo/src/`: oocc looks for a quoted include beside its
  file first, and on a file system that ignores case a lower-case name (`WL_MENU.C`'s `"wl_def.h"`) can stay bound
  to a file an editor's save has replaced.
- **`src/port/`, shared with the host build:** the replacements for id's assembly and Borland's library; the
  headless video, input and sound model with the virtual clock (the owner's decision 8 on issue 11, until W5, W7
  and W8 put OOGS in their place); id's memory manager over the heap (oocc's `malloc`, which takes its memory from
  OODOS and keeps a block within one bank: at most 65,529 bytes, and the host keeps the same limit); the page
  manager, whose 4 KB pages are slots cut from whole banks (`mem_alloc` on the card), 15 a bank; the tables' reader
  (`WOLFTAB.BIN`, below); `findfirst`; and the ready line.
- **`src/oo2/`, the card's own:** the start (`main.c`: OODOS 2.14 or later, the bundle, the settings folder, OOGS,
  the stack's report), the POSIX file calls over OODOS's (`posix.c`, DOOM's), the folder's names for `findfirst`,
  `printf` and `puts` copied to COM1 (`oosay.c`, DOOM's), and id's linked palette. Built with
  `--warnings-as-errors`.
- **The code banks:** `tools/oo2link.py` (DOOM's, with the libraries as an argument) packs the files' code into
  `CODE` to `CODE14`, largest first, keeping room in the first bank for crt0 and `os.lib`'s code; OOGS and oodos.lib
  are in `LIBCODE`. It prints each bank's fill and the data's size.
- **The data bank** (RODATA, DATA and BSS, at most 65,535 bytes) keeps id's small arrays. The large ones are off it
  (the owner's decision 2 on issue 11): `actorat`, `objlist` and `statobjlist` are blocks InitGame allocates, and
  `redshifts` and `whiteshifts` blocks InitRedShifts allocates, each reached by a pointer, with id's indexing
  unchanged; `make oocheck` fails on a bare `sizeof` of any of them. `tilemap` and `spotvis` stay.
- **`WOLFTAB.BIN`,** in the bundle: the tables id made with float and double (BuildTables' `finetangent` and
  `sintable`, CalcProjection's results for every view width) and the port's atan2's separators. `tools/mktables.c`
  and `tools/mkatan.py` make them as C, which the unit tests test, and `tools/mktabfile.c`, linked with that C, puts
  them in the file. Both builds read it at start into a block (`src/port/tables.c`), so the host build's check of
  its tables against the reference's (`make hostunit`) checks the file too.
- **The stack** is `STACK` bytes in the Makefile, in bank 0's shared pool; the program paints it at start and prints
  its deepest use at its end (`stack: N bytes below main, of S`), as DOOM does.
- **Where things are found:** the program is `WOLF:/WOLF3D.APP/COMMAND.816`, a path OODOS gives a program from
  2.14 (`PROC_PATH`, by the SDK's `proc_path`; SDK 0.4.0's `argv[0]` is only the name typed). The program makes
  its folder, the bundle, the current folder, so id's bare names find the data, and an older OODOS, which can't
  give the path, is refused with a line that says so. id's `CONFIG.WL6` is in
  `SYSTEM:/Data/WOLF3D/` (`OO2_SETTINGS`), which the program makes if it isn't there.
- **In W2 the card stops once id's start-up is done.** id's main runs `CheckForEpisodes`, then `InitGame` in full:
  the memory and page managers, the sound model, the cache manager's start (the headers and dictionaries, and the
  two small graphics chunks it decodes with id's Huffman: the picture table and the start font), `ReadConfig`, the
  tables and the view, the red shifts. Then the platform's `OO2_Started` prints the ready line (`src/port/ready.c`)
  and ends, before the title screen's first picture read. The host build does the same with `-ooready`.

## The card

`make card` builds `build/wolf.img` from the SDK's OODOS card:

- **`build/WOLF.OOF`,** an 8 MB OOFS volume of the port's own (as spike S3 and DOOM's `GAMES.OOF`), put beside
  `SYSTEM.OOF`. At boot the card's `Startup` mounts it read-only as `WOLF:` and makes it the current folder.
- On it **`WOLF3D.APP`,** the bundle (spec.md, "What it is"; a folder flagged as one, as DOOM's `DOOM.APP`): the
  program as `COMMAND.816`, its manifest `INFO` (`src/oo2/INFO`: `NAME`, `CREATOR`, `REQUIRES` and `COMMAND`),
  `WOLFTAB.BIN`, and the eight data files. The folder's type is `APPL` and its creator `wolf`, a private code, all
  lower case, until the owner's registration of `WOLF` reaches an SDK (the owner's decisions 4 and 5 on issue 11).
  Typing `WOLF3D` runs it: the shell finds `WOLF3D.APP` in the current folder, and the program finds its bundle by
  its own path.
- `oofs bundle` is not part of the build: SDK 0.4.0's check wants `COMMAND`'s name as the program's file
  (`WOLF3D.816`), where OOFS's spec and OODOS run `COMMAND.816`, so it reports that one problem. The owner files it
  on oofs.
- **id's settings,** `CONFIG.WL6`, in `SYSTEM:/Data/WOLF3D/`, outside the bundle (spec.md, "Saves and settings").

The data is checked against `tools/data.md5` before the volume is made: a missing or wrong file stops the build. The
card carries the game data, so it is for the owner's own testing, never published.

## The test

`test/wolf.test` boots the card, waits for the screen's `WOLF:/>` prompt, types `WOLF3D`, and waits for the
program's OOGS line, its `wolf: ready` line and its stack's report. A `wolf: FAIL` line fails the test, after a line
that says why: OODOS older than 2.14, the bundle not found, OOGS not starting, or the program ending before id's
start-up and shutdown were done (a `Quit`, whose message reaches COM1 too); so does a stack that overflowed, or a
line that never comes.

The ready line says what id's start-up read and made: the data's extension, the view size and the view it gave, the
sound, music and digitised sound modes, the mouse and joystick settings and a CRC of the keys and buttons, a CRC of
the high scores (all from `CONFIG.WL6`), the page file's header, the digitised sounds' count, the projection's scale
and a CRC of the tables. `make test` runs the host build to the same point (`-ooready`, in `build/host/ready/`), and
`tools/cardcheck.py` fails if the card's line is not the host's, naming the fields that differ.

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

`private/` and the data files' extensions are gitignored. In a worktree, `private` is one symlink to the main
checkout's. A card image made with the data on it is for the owner's own testing, and is never published.

**Tests and the data:** a test that needs the data and doesn't find it **fails** with a message saying so. It never
skips (CLAUDE.md).
