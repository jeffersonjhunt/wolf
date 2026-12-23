#!/bin/sh
# build.sh OUTDIR: build the golden reference from clean, inside the wolf-golden image, from the worktree root:
# fetch id's source at the pinned commit, apply oo2ref.patch, build with gcc-ia16, and copy WOLFREF.EXE and its
# link map into OUTDIR. The build itself runs in the container's own (case-sensitive) /tmp, as id's includes need.
set -eu
out=$1
w=/tmp/golden-build
rm -rf "$w" && mkdir -p "$w"
spikes/golden/fetch.sh "$w/wolf3d"
make -f spikes/golden/ref/Makefile SRC="$w/wolf3d/WOLFSRC" OUT="$w/obj" > "$w/make.log" 2>&1 || { tail -40 "$w/make.log"; exit 1; }
mkdir -p "$out"
cp "$w/obj/WOLFREF.EXE" "$w/obj/WOLFREF.MAP" "$out/"
sha256sum "$out/WOLFREF.EXE"
