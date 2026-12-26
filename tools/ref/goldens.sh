#!/bin/sh
# goldens.sh REF OUT [EXTRA]: the golden reference (reference/README.md). Builds WOLFREF.EXE from id's code as imported,
# unchanged (REF, the git tree of wolf3d/ in W1's first commit: reference/REF), with reference/oo2ref.patch, in the
# reference image; plays id's four demos with it in DOSBox-X, headless; and leaves in OUT:
#
#     GOLDEN.TXT   one checksum a logic step of each demo, and each demo's end (reference/oo2ref_golden.c)
#     TABLES.BIN   the trig and projection tables at the demos' view size (reference/oo2ref_tables.c)
#     WOLFREF.EXE, WOLFREF.MAP, OUT.TXT (the program's text), run/ (the DOS folder it ran in)
#
# EXTRA, if given, is added to the reference's compiler flags: make timing's -DOO2REF_TIMING, which also leaves
# TIMING.BIN (reference/oo2ref_timing.c). The goldens are built without it.
# With OO2REF_RUNS in the environment (make refshots, EXTRA -DOO2REF_SHOTS) it plays no demos: it runs the
# screens' runs that OO2REF_RUNS names instead, and leaves each screen's SHOTi.BIN (tools/ref/inside.sh).
# With EXTRA -DOO2REF_FRAMES (make refframes) it plays the first OO2REF_DEMOS demos (1 if not given) and leaves
# FRAMES.TXT and FRAME0.BIN too (reference/oo2ref_frames.c).
#
# OUT must be under the worktree (the container sees the worktree at /w). It is made from the game data, so it is
# under build/ and never committed. Run it from the worktree's root; make goldens does, and then checks OUT
# against reference/goldens.sha256.
set -eu
REF=$1 OUT=$2 EXTRA=${3-}
here=$(pwd)
case "$OUT" in /*) echo "goldens: OUT must be a path under the worktree, relative to it" >&2; exit 1;; esac
data=$(cd "$here/private" 2>/dev/null && pwd -P) || { echo "goldens: $here/private is missing: the game data is needed (docs/BUILD.md)" >&2; exit 1; }
for f in AUDIOHED.WL6 AUDIOT.WL6 CONFIG.WL6 GAMEMAPS.WL6 MAPHEAD.WL6 VGADICT.WL6 VGAGRAPH.WL6 VGAHEAD.WL6 VSWAP.WL6; do
  [ -f "$data/$f" ] || { echo "goldens: private/$f is missing: the game data is needed (docs/BUILD.md)" >&2; exit 1; }
done
# id's code as imported: REF must be the tree of wolf3d/ in W1's first commit, as id released it.
[ "$(git cat-file -t "$REF" 2>/dev/null)" = tree ] || { echo "goldens: $REF is not a git tree in this clone" >&2; exit 1; }
rm -rf "$OUT" && mkdir -p "$OUT"
git archive --format=tar "$REF" > "$OUT/wolf3d.tar"
# The image is named by its Dockerfile's hash, so worktrees with different Dockerfiles never share one, and it is built
# only when missing: one loaded from the saved copy (reference/README.md, "The image") is used as it is. gcc-ia16's
# packages are amd64 only: on another host the image runs under the container runtime's emulation.
img=wolf-ref:$(sha256sum reference/Dockerfile | cut -c1-12)
docker image inspect "$img" >/dev/null 2>&1 || docker build -q --platform linux/amd64 -t "$img" reference > /dev/null
host () { case "$1" in "$HOME"/workspace/*) if command -v hostpath >/dev/null; then hostpath "$1"; return; fi;; esac; echo "$1"; }
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -e OO2REF_EXTRA="$EXTRA" -e OO2REF_RUNS="${OO2REF_RUNS-}" -e OO2REF_DEMOS="${OO2REF_DEMOS-}" -e SDL_VIDEODRIVER=dummy -e SDL_AUDIODRIVER=dummy -v "$(host "$here"):/w" -v "$(host "$data"):/data:ro" -w /w \
  "$img" sh tools/ref/inside.sh "$OUT"
rm -f "$OUT/wolf3d.tar"
