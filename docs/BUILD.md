# Building

Nothing is built yet: W0 (PLAN.md) writes the Makefile. This page says what the build will need.

The port links OOGS (repo `oogs`), the OO-2's graphics, sound, input and timing library, at a pinned commit of its
`main` (oocs `docs/repos-and-pins.md`). W0 says how it is built and pinned.

The golden reference (spike S4, PLAN.md) builds id's code for DOS with gcc-ia16 and runs it in DOSBox-X, all inside a
container image the spike defines: nothing is installed on the host.

## The OO-2 SDK

- **Version 0.3.0** (OODOS 2.13's card, oocc 1.10), pinned in [../README.md](../README.md). Nothing is built from the
  OOCS repos' sources.
- Install it outside the repo, as DOOM and stax do:
  ```
  mkdir -p ~/oo2-sdk && cd ~/oo2-sdk
  V=0.3.0 P=linux-arm64          # or linux-x86_64, macos-universal
  U=https://assets.oneoffendeavors.com/oo-2/sdk/$V
  curl -fLO $U/oo2-sdk-$V-$P.tar.gz && curl -fLO $U/oo2-sdk-$V-$P.tar.gz.sha256
  sha256sum -c oo2-sdk-$V-$P.tar.gz.sha256 && tar -xzf oo2-sdk-$V-$P.tar.gz
  export OO2SDK=~/oo2-sdk/oo2-sdk-$V-$P
  ```
- The Makefile will take `OO2SDK` and call its tools by full path. Read oocs `docs/oo2-development.md` for the tools
  themselves.
- Moving to a newer SDK is its own unit, as DOOM's move to 0.3.0 was.

## The game data

The port needs Wolfenstein 3D's data files, from the owner's copy of the registered game (`.WL6`). The set is `VSWAP` (walls, sprites and digitised sounds),
`GAMEMAPS` and `MAPHEAD` (the levels), `VGAGRAPH`, `VGAHEAD` and `VGADICT` (pictures and fonts), and `AUDIOT` and
`AUDIOHED` (the AdLib and PC speaker sounds and the music), each with the set's extension.

It is never in git. Put your own copy in `private/`, or let `make data` (W0) fetch it from where a private settings
file says, and check each file's size and MD5 against a list in `tools/` (W0 records them):

```
set -a; . <your private settings file>; set +a      # WOLF_DATA_URI=s3://.../WOLF3D/, never committed
make data                                           # fetches each .WL6 into private/, then checks each file
```

`make data` refuses a file that doesn't match. The OOCS team keeps the data in its private assets bucket, beside an
`index.md` that lists each file's size, MD5 and SHA-256 and who uses it; the bucket's name is in the team's private settings, not here.

`private/` and the data files' extensions are gitignored. A card image made with the data on it is for the owner's
own testing, and is never published.

**Tests and the data:** a test that needs the data and doesn't find it **fails** with a message saying so. It never
skips (CLAUDE.md).
