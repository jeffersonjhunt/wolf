# The golden reference

The oracle for the port (spec.md, "Verification", 1): id's Wolfenstein 3D as imported into `wolf3d/`, changed only
by [oo2ref.patch](oo2ref.patch), built for DOS with gcc-ia16 and GNU as, and run headless in DOSBox-X, all in a
container image ([Dockerfile](Dockerfile)). It plays id's four demos and writes one checksum per logic step. Spike
S4 made it, and its README ([../spikes/golden/README.md](../spikes/golden/README.md)) has what was found on the way:
every change to id's code and why, where gcc-ia16 differs from Borland underneath, what of the renderer the logic
reads, and the view size and sound mode the demos depend on. This folder is that build, moved into the repo (W1, #6).

```sh
make goldens
```

`make goldens` ([../tools/ref/goldens.sh](../tools/ref/goldens.sh)):

1. takes id's code from git as it was imported: the tree named in [REF](REF), which is `wolf3d/`'s in W1's first
   commit: id's tree at commit `05167784`, every file byte for byte, less the installer and id's built programs,
   which the build doesn't use (THIRD-PARTY.md). Later changes to `wolf3d/` (the port's) can't move
   the goldens;
2. builds the image, named by the Dockerfile's hash (or uses it, if it is there: [below](#the-image)). gcc-ia16's
   packages are amd64 only, so on an arm64 host it runs under the container runtime's emulation; the runs are
   deterministic in cycles, so that can't change a result. The run's log starts with the versions of the key
   packages (gcc-ia16, binutils, libi86, newlib, DOSBox-X) and the system's name, as a record. In a job on the
   fleet's Actions runner there is no Docker: the gate's builder image is this machine, and the run is made in
   place ([below](#the-image));
3. gives the run its input folder, `build/refin/goldens/`, and nothing else of the worktree: this folder (less this
   README and the `.sha256` files), `tools/ref/inside.sh` and `tools/data.md5`, mounted read-only at `/w`, and the
   game data files `tools/data.md5` lists, from `private/`, read-only at `/data`. The run writes only to
   `build/goldens/`. A run whose key is in the reference cache is not made: its outputs come from the cache
   ([below](#the-cache));
4. in the container, applies oo2ref.patch, builds WOLFREF.EXE ([Makefile](Makefile)), and plays the four demos in
   DOSBox-X ([dosbox.conf](dosbox.conf)) with the game data;
5. leaves in `build/goldens/`: `GOLDEN.TXT` (the checksums), `TABLES.BIN` (below), `WOLFREF.EXE` and its map, and
   `OUT.TXT`, the program's text (from the cache: all but the program, its map and `run/`);
6. checks `GOLDEN.TXT` and `TABLES.BIN` against [goldens.sha256](goldens.sha256), and that TABLES.BIN is whole and
   at the demos' view size ([../tools/ref/tables.py](../tools/ref/tables.py)).

Everything in `build/goldens/` is made from the game data and is never committed; only the SHA-256s are. The
game data missing fails the build.

## What is here

| File | What it is |
|---|---|
| [REF](REF) | the git tree of id's code as imported |
| [oo2ref.patch](oo2ref.patch) | every change to id's files: each is `#ifdef OO2REF /* OO-2 reference: why */ … #else` with id's lines after it unchanged (S4's, plus the TABLES.BIN hook) |
| [Makefile](Makefile) | the build in the container: gcc-ia16, `-mcmodel=medium -march=i286`, as id's Borland build |
| [oo2ref.h](oo2ref.h), [oo2ref_lib.c](oo2ref_lib.c), [oo2ref_ca.h](oo2ref_ca.h), [oo2ref_sd.h](oo2ref_sd.h) | Borland's keywords and library over gcc-ia16's and libi86's, and id's inline-assembly helpers |
| `*.S` | id's .ASM files, translated instruction for instruction into GNU as, and ScalePost and ScaleLine |
| [omf2c.py](omf2c.py) | id's two OMF data objects (GAMEPAL, SIGNON) as assembly |
| [oo2ref_golden.c](oo2ref_golden.c), [mkstates.py](mkstates.py) | the checksums (S4's README, "(c) The checksums") |
| [oo2ref_tables.c](oo2ref_tables.c) | TABLES.BIN |
| [oo2ref_timing.c](oo2ref_timing.c) | the timing log, built only by `make timing` (below) |
| [oo2ref_shots.c](oo2ref_shots.c) | the screens, built only by `make refshots` (below) |
| [oo2ref_frames.c](oo2ref_frames.c) | the 3D frames, built only by `make refframes` (below), and into the host build |
| [Dockerfile](Dockerfile), [dosbox.conf](dosbox.conf) | the image, and the DOSBox-X machine: a 386 at a fixed 25,000 cycles, SB16 with OPL2, XMS, no EMS |
| [goldens.sha256](goldens.sha256) | the SHA-256s of GOLDEN.TXT and TABLES.BIN |
| [shots.sha256](shots.sha256) | the SHA-256s of the screens `make refshots` keeps |
| [frames.sha256](frames.sha256) | the SHA-256s of the frames' file and the first frame `make refframes` keeps |

The spike's other tools stay in `spikes/golden/`: the run of the original WOLF3D.EXE with video capture, and the
last-frame comparison that showed the reference plays in sync with it. `make goldens` doesn't capture video.

## The image

The [Dockerfile](Dockerfile) is the reference's machine: Debian 13 (trixie) at a digest, every Debian package at
the archive's state of one moment (snapshot.debian.org at `SNAPSHOT`), and the ia16 toolchain, which Debian does not
carry.

**The ia16 toolchain is four package files that you supply,** like the game data. The Dockerfile downloads them
from nowhere: it is given a folder that holds them, checks each against a SHA-256 written in it, and installs
them. A missing file, or one that is not the file its sum names, fails the build.

| File | SHA-256 |
|---|---|
| `binutils-ia16-elf_2.39-20260423.22-ppa260423231~noble_amd64.deb` | `01112d3b45ac9ab04a750488caadb8c4855d99d95c7713c807dc34649c8c7c88` |
| `gcc-ia16-elf_6.3.0-20261122.18-ppa261123105~noble_amd64.deb` | `0a42b7f830d69cdc5735c36ca4464f1a2d147b321f878ba305a8c0033ae72228` |
| `libi86-ia16-elf_20260727-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261122191~noble_amd64.deb` | `d82268c65be8b8718abaa7440e9b5a19ce2dbb68d65725444bcae8f980ab0fb5` |
| `libnewlib-ia16-elf_2.4.0-20261211.23-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261211235~noble_amd64.deb` | `27270123c9fc75bbe4892ec41e15ae39aee72b8e6408c5d277ef624805e6f65f` |

- **Where they came from:** tkchia's `build-ia16` package archive on Launchpad (`ppa:tkchia/build-ia16`), its
  amd64 builds for the `noble` series, which install on Debian 13 as they are. They are built by tkchia's
  `build-ia16` scripts (on GitHub, `tkchia/build-ia16`) from his `gcc-ia16`, `binutils-ia16` and `newlib-ia16`
  repositories there and `libi86` (on GitLab and Codeberg). These are the versions the goldens were made with:
  gcc-ia16 6.3.0 of 2026-11-22, binutils 2.39 of 2026-04-23, newlib 2.4.0 of 2026-12-11, libi86 of 2026-07-27.
- **The archive no longer publishes these versions.** It keeps only its newest build of each package: three of
  the four were superseded on 2026-12-27 and were gone from it two days later. Someone without the files can
  take the archive's current builds or build the toolchain from the sources, and must then change the four names
  and sums in the Dockerfile (and in the builder's: below); the checks against the SHA-256s here then say whether
  that toolchain makes the same outputs.
- **Where to put them:** in `private/ia16/` (beside the game data, never committed), or in any folder named by
  `WOLF_IA16_DIR`. `make goldens` gives that folder to the image's build when the image is not there yet, which
  is this command:

  ```sh
  docker build --platform linux/amd64 --build-context ia16=private/ia16 -t wolf-ref:<hash> reference
  ```

- **The sums' authority:** they were taken from files whose every member matched what apt had installed, from the
  archive's signed index, in the image the goldens were last made in.
- **DOSBox-X is Debian 13's** (`2025.02.01`). The goldens were first made with `2024.03.01`; the newer one makes
  the same outputs (every check against the SHA-256s here, issue 72).
- **The gate's builder image is this machine** ([../tools/builder/Dockerfile](../tools/builder/Dockerfile)): the
  same base and these instructions line for line (`make hostunit`'s `test/host/buildertest.py`), with the gate's
  other tools added. The one line that differs is where the four files come from: its build fetches them, with
  the game data, from where the repository's private setting says, and checks them against the same sums by the
  same lines. A job on the runner makes the runs in place in it, as root stepping down to a user of the image's
  who can write only the run's output folder, from the same input folder copied to the same paths (`/w` and
  `/data`), with the same variables. A desk makes them in a container of this Dockerfile. The outputs' checks
  against the SHA-256s here are the same on both paths.
- **The builder image is kept in the fleet's registry** under a tag made from its Dockerfile, so a job does not
  build it again.

A change to the Dockerfile gives a new hash and a new image, here and (the same lines) in the builder's.

## The cache

Every run of [../tools/ref/goldens.sh](../tools/ref/goldens.sh) (`make goldens`, `golddump`, `refshots`, `refframes`
and `timing`) has a key (issue 70): the SHA-256 of a MANIFEST ([../tools/ref/refkey.sh](../tools/ref/refkey.sh)) of
the tree REF names, the image's Docker Id (not its tag; in the gate's builder image, where a container cannot read
its own Id, the SHA-256 of the list of every installed package and its version), the container's whole environment (one list, given both
to `docker run --env-file` and to the key: the run's flags, `OO2REF_RUNS`, `OO2REF_DEMOS` and the rest),
goldens.sh's and refkey.sh's own SHA-256s, and the SHA-256 and path of every file in the run's input folder, the
game data's included. The run is given that folder only, read-only, and no network (`--network none`), so it can
read nothing, from the file system or the network, that the key leaves out: a file it needs and isn't given fails
the run. (A run made in place in the gate's builder image is given the same folder and variables, but a job cannot
take its own network away, and the rest of the image is there to read: the key means what the run was given, and
that run is not held to reading nothing else. A job keeps no cache, so no entry is ever reused there.) `make hostunit` checks that a change to any of these changes the key
([../test/host/refkeytest.sh](../test/host/refkeytest.sh)).

- **An entry,** `${XDG_CACHE_HOME:-~/.cache}/wolf-ref/<key>/` (the folder mode 700): the run's outputs less
  WOLFREF.EXE, its map and `run/` (`files/`), their `SHA256SUMS`, the `MANIFEST` and the run's text (`LOG`). It is
  made from the game data, so it is as private as `build/`: never committed, published or put on a card. It is
  written whole in a folder of its own and then renamed into place. The newest six entries are kept.
- **When an entry is stored:** when the run ends well (`exit 0`), before the Makefile's checks against the `.sha256`
  files here. So a run that made a wrong output is stored, and every later gate with the same key fails the same
  check the same way, its run labelled `cached`. The remedy is one run with `REFCACHE=off`, which makes it again and
  replaces the entry (or `make refcache-clean`). A hit says so: its `cached` line is followed by `refcache: a check of
  build/<run> that fails below checks this cached run: REFCACHE=off makes it again`.
- **A hit:** the image must still be there (the key names it by its Id). The entry's `MANIFEST` must be the key's and
  its files exactly its `SHA256SUMS`', or the run fails, naming the entry: it is never made in place of a bad one.
  Then the outputs are copied into `build/<run>/`, the run's text is shown again, and it says `refcache:
  build/<run> cached KEY`. The Makefile's checks against the `.sha256` files here run as after a made run.
- **What a hit doesn't show:** that the image, gcc-ia16 and DOSBox-X still make the run. A gate that hits proves the
  port against outputs made earlier from the same inputs. So the gate at each milestone makes every run again (`ran KEY`): on the runner
  every run does, and at a desk `REFCACHE=off` does, and replaces its entry. Nor does it check GOLDEN.BIN against anything but its entry, as a made run doesn't either.
- **Cleaning:** `make refcache-clean` empties it; deleting it is always safe.

## TABLES.BIN

Built with `-DOO2REF_TABLES` (as `make goldens` builds it), InitGame writes the tables right after
`NewViewSize (viewsize)`, so they are the ones BuildTables, SetViewSize and CalcProjection made at the demos' view
size, 15 (240 columns), with gcc-ia16's soft float. The port's host-made tables are checked against them entry by
entry (the owner's decision on #6; [../docs/host.md](../docs/host.md)).

The file is little-endian: `WOLFTABS`, a 16-bit version (1) and the number of records; then each record's name
(16 bytes, NUL-padded), the size of an entry (2 or 4), the number of entries, and the entries. The records:
`viewsize`, `viewwidth`, `viewheight`, `centerx`, `shootdelta`, `focallength`, `scale`, `heightnumerator`,
`minheightdiv`, `maxslope`, `mindist`, `pixelangle` (`viewwidth` entries), `finetangent` (900) and `sintable` (451:
id's 450 and the one past the end that BuildTables writes; oo2ref.patch makes room for it).
`python3 -I tools/ref/tables.py dump build/goldens/TABLES.BIN` prints every entry.

Writing it changes nothing the checksums cover: GOLDEN.TXT is the same with it as without (S4's SHA-256).

## The timing log

`make timing` builds the reference again with `-DOO2REF_TIMING` and plays the four demos into `build/timing/`
(the goldens' own build has no such define, so they stay as they are). [oo2ref_timing.c](oo2ref_timing.c) logs, by
ID_SD's count of timer interrupts (`HackCount`, 700 a second with AdLib music), each step's start and how late its
wait found `TimeCount`, the end of its drawing, each `SD_PlaySound` with what was playing and the priorities, each
AdLib sound's start and length and when the timer interrupt found it run out (a hook in `id_sd_a.S`'s DOFX), and
what UpdateFace found playing. The records stay in memory until each demo's end, so the log takes no disk time while
a demo plays. `make timing` checks that this run's GOLDEN.TXT and TABLES.BIN are the goldens', then
[../tools/ref/timing.py](../tools/ref/timing.py) replays the log's sounds in the host's model, where a step's logic
and drawing take no time (docs/host.md, section 3), and fails where the model and the reference disagree on
what the logic reads.

## The screens

`make refshots` builds the reference again with `-DOO2REF_SHOTS` and runs it once for each of the port's screens'
tests (`test/screens.test`, `test/menu.test`, `test/help.test`), each in a DOS folder of its own, with what the
test types less `-ooshot`: `WOLFREF -ooscreens N`, with `-ookey I K` or `-oohelp` (W5, issue 14: the owner's
decision 9 on its plan, and review V1). The goldens' own build has no such define, so they stay as they are.
[oo2ref_shots.c](oo2ref_shots.c) and five hooks in oo2ref.patch, each under `OO2REF_SHOTS`, do it:

- at DemoLoop's start the headless demos step aside, so id's own attract loop runs as released; with `-oohelp`,
  id's `HelpScreens` runs there instead;
- at the end of id's `VL_FadeIn`, a screen is shown, as the port counts them. For each of the first N the
  reference writes `SHOTi.BIN`: the page the CRTC shows (its start address read back from the CRTC), its 200 rows
  of 320 palette indexes read from the VGA's four planes (pixel x is plane x & 3, byte x >> 2 of the row's 80), then
  the DAC's 768 bytes, 6 bits each, read by id's own `VL_GetPalette`; the same file the host's `-ooshot` writes.
  After screen N it ends, by id's `Quit`;
- at `FinishSignon`'s wait for a key, the sign-on, its bar and "Press a key" drawn, is screen 0, as the port counts
  it: `SHOT0.BIN`, the same way. id's `IntroScreen` lights it from DOSBox-X's machine (a mouse, XMS, more memory),
  so the compare leaves those 35 lights out (`tools/screencheck.py`'s `LIGHTS`);
- the main menu counts the items `MainMenu` has, `quit + 1` (9: this build has no "Read This!"), as the port does
  (`WL_MENU.C`, marked). id's 10 made `DrawMenu` print a tenth item read past the array, which shows what the linker
  put there, so it differs from build to build (W5, issue 14, the owner's decision). The goldens' build keeps id's
  10: the demos never draw the menu;
- at the start of id's `IN_CheckAck`, `-ookey`'s scan code is put in `LastScan` once its screen is shown, as if the
  keyboard's interrupt had.

Each screen's line in the program's text (`OUT.TXT`) gives the CRTC's start and `displayofs`, as a record. `make
refshots` checks the files against [shots.sha256](shots.sha256), and `make hosttest` compares the host's screens
with them in every pixel ([../docs/BUILD.md](../docs/BUILD.md), "The reference's screens"). Everything in
`build/refshots/` is made from the game data and never committed; only the SHA-256s are.

## The frames

`make refframes` builds the reference again with `-DOO2REF_FRAMES` and plays demo 0 in DOSBox-X (W6's first pull
request, issue 15: the owner's decision 4 on its plan). id's own renderer draws it: WL_DR_A's ray cast and the
compiled scalers' ScalePost and ScaleLine, translated (`*.S`), into the VGA's planes. The goldens' own build has no
such define, so they and its WOLFREF.EXE stay as they are. [oo2ref_frames.c](oo2ref_frames.c) and two hooks in
oo2ref.patch, each under `OO2REF_FRAMES`, do it:

- in `ThreeDRefresh`, once the weapon is drawn and before the fizzle and the flip, the view (`viewwidth` by
  `viewheight`, in the page at `bufferofs`) is read back from the four planes, and its CRC-32 goes to FRAMES.TXT as
  `<demo> <frame> <step> <crc32>`, the step the golden checksum's next line will have. Demo 0's first frame is
  kept whole as FRAME0.BIN (the width and height as 16-bit words, then the palette indexes), and `-ooframe D F`
  keeps demo D's frame F too, as FRAMEd_f.BIN, to see where two runs differ;
- the headless DemoLoop plays the first `-oodemos N` of the four demos; `tools/ref/goldens.sh` passes
  `OO2REF_DEMOS` (1 for `make refframes`).

The host build compiles the same file (`src/host/view.c`'s `OO2_Frame`, from the port's hook in `WL_DRAW.C`),
reading its own page, so the lines are made the same way on both sides. `make refframes` checks the two files
against [frames.sha256](frames.sha256), and no more; `make hosttest` compares the host's frames of demo 0 with them
([../docs/BUILD.md](../docs/BUILD.md), "The reference's frames"). Everything in `build/refframes/` is made from
the game data and never committed; only the SHA-256s are.
