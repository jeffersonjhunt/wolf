#!/bin/sh
# refkeytest.sh REFKEY: the reference cache's key (#70), tools/ref/refkey.sh, on a fixture input folder. The same
# inputs must give the same MANIFEST, and a change to any one of them (the tree, the image, the flags, OO2REF_RUNS,
# OO2REF_DEMOS, a script, a file of w/ or of data/, a file added) another. A key that missed one of them would let a
# changed run reuse an old run's outputs. Run by make hostunit.
set -eu
k=$1
t=$(mktemp -d "${TMPDIR:-/tmp}/refkeytest.XXXXXX")
trap 'rm -rf "$t"' EXIT
mkdir -p "$t/in/w/reference" "$t/in/w/tools" "$t/in/data"
echo patch > "$t/in/w/reference/oo2ref.patch"
echo md5 > "$t/in/w/tools/data.md5"
echo maps > "$t/in/data/GAMEMAPS.WL6"
echo one > "$t/s1"
echo two > "$t/s2"
key () { sh "$k" "$@" | sha256sum | cut -c1-64; }
base () { key "$t/in" tree0 sha256:img0 -DX 'a=-x 1' 1 "$t/s1" "$t/s2"; }
want=$(base)
[ "$(base)" = "$want" ] || { echo "refkeytest: the same inputs gave two keys"; exit 1; }
n=0
differs () {  # differs WHAT KEY: KEY must not be the base's
  [ "$2" != "$want" ] || { echo "refkeytest: a change to $1 left the key as it was"; exit 1; }
  n=$((n + 1))
}
differs "the tree"   "$(key "$t/in" tree1 sha256:img0 -DX 'a=-x 1' 1 "$t/s1" "$t/s2")"
differs "the image"  "$(key "$t/in" tree0 sha256:img1 -DX 'a=-x 1' 1 "$t/s1" "$t/s2")"
differs "the flags"  "$(key "$t/in" tree0 sha256:img0 -DY 'a=-x 1' 1 "$t/s1" "$t/s2")"
differs "the runs"   "$(key "$t/in" tree0 sha256:img0 -DX 'a=-x 2' 1 "$t/s1" "$t/s2")"
differs "the demos"  "$(key "$t/in" tree0 sha256:img0 -DX 'a=-x 1' 2 "$t/s1" "$t/s2")"
differs "a field moved" "$(key "$t/in" tree0 sha256:img0 '' '-DX a=-x 1' 1 "$t/s1" "$t/s2")"
echo uno > "$t/s1"; differs "a script" "$(base)"; echo one > "$t/s1"
for f in w/reference/oo2ref.patch w/tools/data.md5 data/GAMEMAPS.WL6; do
  cp "$t/in/$f" "$t/keep"; echo changed >> "$t/in/$f"
  differs "$f" "$(base)"
  cp "$t/keep" "$t/in/$f"
done
mv "$t/in/data/GAMEMAPS.WL6" "$t/in/data/MAPHEAD.WL6"; differs "a file's name" "$(base)"
mv "$t/in/data/MAPHEAD.WL6" "$t/in/data/GAMEMAPS.WL6"
echo new > "$t/in/w/reference/new.c"; differs "a file added" "$(base)"; rm "$t/in/w/reference/new.c"
[ "$(base)" = "$want" ] || { echo "refkeytest: the fixture as it was gave another key"; exit 1; }
echo "refkeytest: $n changes, each a key of its own"
