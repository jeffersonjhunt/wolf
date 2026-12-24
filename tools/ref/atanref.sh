#!/bin/sh
# atanref.sh OUT: inside the reference image (as tools/ref/inside.sh), from the worktree's root (/w): builds
# tools/ref/atanref.c for DOS with gcc-ia16 and newlib, and runs it in DOSBox-X on OUT/NEAR.TXT, leaving OUT/ATAN.TXT.
set -eu
out=$1
ia16-elf-gcc -mcmodel=small -march=i286 -Os -o "$out/ATANREF.EXE" tools/ref/atanref.c -lm
dosbox-x -conf reference/dosbox.conf -nogui -nomenu -time-limit 300 \
  -c "mount c /w/$out" -c "c:" -c "ATANREF.EXE < NEAR.TXT > ATAN.TXT" -c "exit" > "$out/dosbox.log" 2>&1 || true
[ -s "$out/ATAN.TXT" ] || { echo "atanref: the run wrote no ATAN.TXT" >&2; tail -5 "$out/dosbox.log" >&2; exit 1; }
echo "atanref: $(grep -c . "$out/ATAN.TXT") directions"
