#!/bin/sh
# refkey.sh IN REF IMAGE ENV SCRIPT...: the reference cache's MANIFEST for one run of tools/ref/goldens.sh (#70), on
# stdout. Its SHA-256 is the run's key. IN is the run's input folder, the whole of what the run is given (goldens.sh's
# build/refin/<out>/: w/, mounted at /w, and data/, at /data); REF the git tree of id's code; IMAGE the reference
# image's Docker Id (in the gate's builder image, where the run is made in place, the SHA-256 of its package list); ENV the file of the container's environment, NAME=value a line, the same file goldens.sh gives
# docker run as --env-file, so every variable the run is given is in the key; each SCRIPT a file of this machine's
# that decides how the run is made (goldens.sh and this file). Every file under IN
# is in it, by its SHA-256 and its path; the run can read nothing else (goldens.sh). test/host/refkeytest.sh checks
# that a change to any of these changes the MANIFEST. Bump keyver when an entry's layout changes.
set -eu
[ $# -ge 5 ] || { echo "refkey: usage: refkey.sh IN REF IMAGE ENV SCRIPT..." >&2; exit 1; }
in=$1 ref=$2 image=$3 env=$4
shift 4
[ -d "$in/w" ] && [ -d "$in/data" ] || { echo "refkey: $in has no w/ and data/" >&2; exit 1; }
echo "keyver 1"
echo "ref $ref"
echo "image $image"
sed 's/^/env /' "$env"
for s in "$@"; do echo "script $(sha256sum < "$s" | cut -c1-64) $(basename "$s")"; done
(cd "$in" && find w data -type f | LC_ALL=C sort | while IFS= read -r f; do
  echo "file $(sha256sum < "$f" | cut -c1-64) $f"
done)
