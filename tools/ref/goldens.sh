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
# The run is given only its input folder, build/refin/<OUT's name>/ (#70): w/, mounted read-only at /w, holds
# reference/ (less README.md and the committed .sha256 files), tools/ref/inside.sh and tools/data.md5; data/,
# mounted read-only at /data, holds the game data files tools/data.md5 lists. OUT, mounted at /w/OUT, is the only
# place it writes. Its environment is one list, build/refin/<OUT's name>/env, given both to docker run and to the
# key; and it has no network (--network none). So the run can read nothing, from the file system or the network,
# that is not in its key.
#
# The reference cache (#70; reference/README.md, "The cache"): the key is the SHA-256 of tools/ref/refkey.sh's
# MANIFEST of the input folder, REF, the image's Id, the container's environment (EXTRA, OO2REF_RUNS, OO2REF_DEMOS
# and the rest) and this script. An entry,
# ${XDG_CACHE_HOME:-~/.cache}/wolf-ref/<key>/, keeps OUT's files less WOLFREF.EXE, its map and run/ (files/), their
# SHA256SUMS, the MANIFEST and the run's text (LOG). With an entry for the key, its MANIFEST must be the key's and its
# files their SHA256SUMS', or this fails: it never runs in place of a bad entry. Then OUT is the entry's files, and
# the run is not made. REFCACHE=off makes the run, and replaces the entry. Either way it ends by saying
# "refcache: OUT cached KEY" or "refcache: OUT ran KEY". The newest six entries are kept. An entry is stored when the
# run ends well, before make's checks against reference/'s SHA-256s: a run that made a wrong output is stored, and
# fails those checks again on every hit until a run with REFCACHE=off (or make refcache-clean).
#
# OUT must be under the worktree, relative to it, and is made from the game data, so it is under build/ and never
# committed. Run it from the worktree's root; make goldens does, and then checks OUT against
# reference/goldens.sha256: on a cached run as on a made one.
set -eu
REF=$1 OUT=$2 EXTRA=${3-}
here=$(pwd)
case "$OUT" in /*|*..*) echo "goldens: OUT must be a path under the worktree, relative to it" >&2; exit 1;; esac
data=$(cd "$here/private" 2>/dev/null && pwd -P) || { echo "goldens: $here/private is missing: the game data is needed (docs/BUILD.md)" >&2; exit 1; }
for f in AUDIOHED.WL6 AUDIOT.WL6 CONFIG.WL6 GAMEMAPS.WL6 MAPHEAD.WL6 VGADICT.WL6 VGAGRAPH.WL6 VGAHEAD.WL6 VSWAP.WL6; do
  [ -f "$data/$f" ] || { echo "goldens: private/$f is missing: the game data is needed (docs/BUILD.md)" >&2; exit 1; }
done
# id's code as imported: REF must be the tree of wolf3d/ in W1's first commit, as id released it.
[ "$(git cat-file -t "$REF" 2>/dev/null)" = tree ] || { echo "goldens: $REF is not a git tree in this clone" >&2; exit 1; }
# The image is named by its Dockerfile's hash, so worktrees with different Dockerfiles never share one, and it is built
# only when missing: one loaded from the saved copy (reference/README.md, "The image") is used as it is. gcc-ia16's
# packages are amd64 only: on another host the image runs under the container runtime's emulation. A cached run
# needs it too: the key names the image by its Id.
img=wolf-ref:$(sha256sum reference/Dockerfile | cut -c1-12)
docker image inspect "$img" >/dev/null 2>&1 || docker build -q --platform linux/amd64 -t "$img" reference > /dev/null
imgid=$(docker image inspect --format '{{.Id}}' "$img")

# The input folder: everything the run is given, and nothing else.
in=build/refin/$(basename "$OUT")
rm -rf "$in" && mkdir -p "$in/w/reference" "$in/w/tools/ref" "$in/w/$OUT" "$in/data"
for f in reference/*; do
  case $f in reference/README.md|reference/*.sha256) ;; *) cp -R "$f" "$in/w/reference/";; esac
done
cp tools/ref/inside.sh "$in/w/tools/ref/"
cp tools/data.md5 "$in/w/tools/"
wl6=$(sed -n 's/^[0-9a-f]\{32\} *[0-9]* *\([A-Z0-9]*\.WL6\)$/\1/p' tools/data.md5)
[ -n "$wl6" ] || { echo "goldens: tools/data.md5 lists no files" >&2; exit 1; }
for f in $wl6; do cp "$data/$f" "$in/data/"; done

# The container's environment: one list, for docker run and for the key alike. A variable the run needs goes here.
printf '%s\n' HOME=/tmp "OO2REF_EXTRA=$EXTRA" "OO2REF_RUNS=${OO2REF_RUNS-}" "OO2REF_DEMOS=${OO2REF_DEMOS-}" \
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy > "$in/env"
manifest=$(sh tools/ref/refkey.sh "$in" "$REF" "$imgid" "$in/env" tools/ref/goldens.sh tools/ref/refkey.sh)
key=$(printf '%s\n' "$manifest" | sha256sum | cut -c1-64)
cache=${XDG_CACHE_HOME:-$HOME/.cache}/wolf-ref
entry=$cache/$key
rm -rf "$OUT" && mkdir -p "$OUT"

if [ "${REFCACHE-}" != off ] && [ -d "$entry" ]; then
  bad () { echo "refcache: the entry $entry $1: remove it (make refcache-clean) or run with REFCACHE=off" >&2; exit 1; }
  printf '%s\n' "$manifest" | cmp -s - "$entry/MANIFEST" || bad "has another MANIFEST than its key's"
  [ -f "$entry/SHA256SUMS" ] && [ -f "$entry/LOG" ] || bad "is not whole"
  [ "$(cut -c67- "$entry/SHA256SUMS" | LC_ALL=C sort)" = "$(cd "$entry/files" && find . -type f | LC_ALL=C sort)" ] ||
    bad "holds other files than its SHA256SUMS lists"
  (cd "$entry/files" && sha256sum --quiet -c ../SHA256SUMS) || bad "fails its SHA256SUMS"
  cp -R "$entry/files/." "$OUT/"
  touch "$entry"
  cat "$entry/LOG"
  echo "refcache: $OUT cached $key"
  echo "refcache: a check of $OUT that fails below checks this cached run: REFCACHE=off makes it again"
  exit 0
fi

git archive --format=tar "$REF" > "$OUT/wolf3d.tar"
host () { case "$1" in "$HOME"/workspace/*) if command -v hostpath >/dev/null; then hostpath "$1"; return; fi;; esac; echo "$1"; }
st=0
docker run --rm --platform linux/amd64 --network none --user "$(id -u):$(id -g)" --env-file "$in/env" \
  -v "$(host "$here/$in/w"):/w:ro" -v "$(host "$here/$OUT"):/w/$OUT" -v "$(host "$here/$in/data"):/data:ro" -w /w \
  "$img" sh tools/ref/inside.sh "$OUT" > "$in/LOG" 2>&1 || st=$?
cat "$in/LOG"
rm -f "$OUT/wolf3d.tar"
[ "$st" = 0 ] || exit "$st"

# Store the entry: whole in a folder of its own, then renamed into place, so an entry is never seen half made.
mkdir -p "$cache" && chmod 700 "$cache"
tmp=$cache/.tmp.$key.$$
rm -rf "$tmp" && mkdir -p "$tmp/files"
(cd "$OUT" && find . -type f ! -path './run/*' ! -name WOLFREF.EXE ! -name WOLFREF.MAP) | while IFS= read -r f; do
  mkdir -p "$tmp/files/$(dirname "$f")" && cp "$OUT/$f" "$tmp/files/$f"
done
(cd "$tmp/files" && find . -type f | LC_ALL=C sort | while IFS= read -r f; do sha256sum "$f"; done) > "$tmp/SHA256SUMS"
printf '%s\n' "$manifest" > "$tmp/MANIFEST"
cp "$in/LOG" "$tmp/LOG"
[ "${REFCACHE-}" != off ] || rm -rf "$entry"
mv -T "$tmp" "$entry" 2>/dev/null || rm -rf "$tmp"  # another run stored the same key first: its entry is the same
# The newest six entries are kept (a gate's four runs, make timing's, and one more).
ls -1dt "$cache"/[0-9a-f]*/ 2>/dev/null | tail -n +7 | while IFS= read -r d; do rm -rf "$d"; done
echo "refcache: $OUT ran $key"
