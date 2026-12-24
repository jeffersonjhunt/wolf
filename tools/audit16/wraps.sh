#!/bin/sh
# wraps.sh RUN: inside the audit16 image, from the worktree's root, after make host: the host build again with clang's
# -fsanitize=implicit-integer-truncation, run on the four demos in RUN (a folder under build/ with the game data
# copied in), leaving RUN/wraps.txt: each place a store cut a value to fewer bits, once, as the sanitizer reports it.
# A wrap is not a fault (the card wraps too); it shows where the audit must look hardest (docs/w1-audit.md).
set -eu
run=$1
ids="WL_MAIN WL_TEXT WL_MENU WL_INTER WL_GAME WL_PLAY WL_DEBUG WL_DRAW WL_STATE WL_AGENT WL_ACT1 WL_ACT2 ID_CA ID_US_1"
srcs=""
for f in $ids; do srcs="$srcs build/host/src/$f.C"; done
clang -x c -std=gnu89 -O1 -g -fcommon -funsigned-char -fshort-enums -fwrapv -fno-strict-aliasing \
    -fno-delete-null-pointer-checks -DOO2_HOST -DOO2_GOLDEN -DOO2_TABLES -include src/port/borland.h \
    -Ibuild/host/src -Isrc/port -Isrc/host -idirafter build/host/shim -w \
    -fsanitize=implicit-integer-truncation -o /tmp/wolf3d-wraps $srcs src/port/*.c src/host/*.c \
    reference/oo2ref_golden.c reference/oo2ref_tables.c build/host/gen/*.c build/host/oo2ref_states.c
cd "$run"
UBSAN_OPTIONS=print_stacktrace=0 /tmp/wolf3d-wraps > wolf3d.out 2> wraps.log || true
grep 'runtime error' wraps.log | sed 's/^\([^ ]*\): runtime error: \(.*\)(\(.*\)/\1: \2/; s/value -\{0,1\}[0-9]* (/value (/; s/changed the value to -\{0,1\}[0-9]* (/changed the value to (/' \
    | sort -u > wraps.txt
echo "wraps: $(grep -c . wraps.txt) places"
