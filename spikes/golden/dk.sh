#!/bin/sh
# dk.sh CMD...: run CMD in the wolf-golden image, with the worktree at /w and the game data (the worktree's
# private/, which is usually a link to a folder outside it) at /data (spikes/golden/README.md).
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
data=$(cd "$here/private" 2>/dev/null && pwd -P) || { echo "dk: $here/private is missing: the game data is needed" >&2; exit 1; }
host () { case "$1" in "$HOME"/workspace/*) if command -v hostpath >/dev/null; then hostpath "$1"; return; fi;; esac; echo "$1"; }
exec docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -e SDL_VIDEODRIVER=dummy -e SDL_AUDIODRIVER=dummy -v "$(host "$here"):/w" -v "$(host "$data"):/data:ro" -w /w \
  wolf-golden:dev "$@"
