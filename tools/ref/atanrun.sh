#!/bin/sh
# atanrun.sh OUT: the reference's own answers for id's aim (tools/ref/atanref.c), in the reference image (in the
# gate's builder image, in place). OUT, under
# the worktree, must hold NEAR.TXT (tools/mkatan.py OUT.c NEAR.TXT); ATAN.TXT is left beside it. Run from the
# worktree's root; make atanref does, under the gate.
set -eu
OUT=$1
here=$(pwd)
case "$OUT" in /*) echo "atanref: OUT must be a path under the worktree, relative to it" >&2; exit 1;; esac
[ -s "$OUT/NEAR.TXT" ] || { echo "atanref: no $OUT/NEAR.TXT" >&2; exit 1; }
if [ -n "${WOLF_REF_USER-}" ]; then
  # The gate's builder image is the reference's machine (tools/ref/goldens.sh says how a run is made in place):
  # the files atanref.sh reads, in the image's own /w, as the user the image names, who can write only /w/OUT.
  [ "$(id -u)" = 0 ] && [ -d /w ] && id "$WOLF_REF_USER" >/dev/null 2>&1 ||
    { echo "atanref: WOLF_REF_USER is set, but this is not root in the builder image" >&2; exit 1; }
  empty () { find /w -mindepth 1 -delete; }
  trap empty EXIT
  empty
  mkdir -p /w/tools/ref /w/reference "/w/$OUT"
  cp tools/ref/atanref.sh tools/ref/atanref.c /w/tools/ref/
  cp reference/dosbox.conf /w/reference/
  cp "$OUT/NEAR.TXT" "/w/$OUT/"
  chmod -R a+rX /w
  chown -R "$WOLF_REF_USER" "/w/$OUT"
  (cd /w && env -i PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin HOME=/tmp SDL_VIDEODRIVER=dummy \
    SDL_AUDIODRIVER=dummy setpriv --reuid "$WOLF_REF_USER" --regid "$WOLF_REF_USER" --clear-groups \
    sh tools/ref/atanref.sh "$OUT")
  cp "/w/$OUT/ATAN.TXT" "$OUT/"
  exit 0
fi
img=wolf-ref:$(sha256sum reference/Dockerfile | cut -c1-12)
if ! docker image inspect "$img" >/dev/null 2>&1; then
  # The image is built with the ia16 toolchain's four package files given to it in a folder (reference/README.md,
  # "The image"): their archive no longer publishes them, so the build downloads them from nowhere.
  ia16=${WOLF_IA16_DIR:-private/ia16}
  [ -d "$ia16" ] || { echo "atanref: the reference image is not built yet, and $ia16 is missing: put the ia16 toolchain's four package files there, or name their folder in WOLF_IA16_DIR (reference/README.md, The image)" >&2; exit 1; }
  docker build -q --platform linux/amd64 --build-context ia16="$ia16" -t "$img" reference > /dev/null
fi
host () { case "$1" in "$HOME"/workspace/*) if command -v hostpath >/dev/null; then hostpath "$1"; return; fi;; esac; echo "$1"; }
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -e SDL_VIDEODRIVER=dummy -e SDL_AUDIODRIVER=dummy -v "$(host "$here"):/w" -w /w \
  "$img" sh tools/ref/atanref.sh "$OUT"
