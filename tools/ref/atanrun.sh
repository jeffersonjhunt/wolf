#!/bin/sh
# atanrun.sh OUT: the reference's own answers for id's aim (tools/ref/atanref.c), in the reference image. OUT, under
# the worktree, must hold NEAR.TXT (tools/mkatan.py OUT.c NEAR.TXT); ATAN.TXT is left beside it. Run from the
# worktree's root; make atanref does, under the gate.
set -eu
OUT=$1
here=$(pwd)
case "$OUT" in /*) echo "atanref: OUT must be a path under the worktree, relative to it" >&2; exit 1;; esac
[ -s "$OUT/NEAR.TXT" ] || { echo "atanref: no $OUT/NEAR.TXT" >&2; exit 1; }
img=wolf-ref:$(sha256sum reference/Dockerfile | cut -c1-12)
docker image inspect "$img" >/dev/null 2>&1 || docker build -q --platform linux/amd64 -t "$img" reference > /dev/null
host () { case "$1" in "$HOME"/workspace/*) if command -v hostpath >/dev/null; then hostpath "$1"; return; fi;; esac; echo "$1"; }
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -e SDL_VIDEODRIVER=dummy -e SDL_AUDIODRIVER=dummy -v "$(host "$here"):/w" -w /w \
  "$img" sh tools/ref/atanref.sh "$OUT"
