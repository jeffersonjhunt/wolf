#!/bin/sh
# The game data, fetched into the builder image when it is built, as docs/BUILD.md ("The game data") tells anyone
# to supply their own: from an address held in a private setting, then each file's size and MD5 against
# tools/data.md5. Run by one RUN of tools/builder/Dockerfile, which mounts the three settings as files under
# /run/secrets for that RUN alone:
#
#   sh gate-data.sh fetch|skip DEST
#
# THE GAME DATA IS NEVER PUBLISHED (CLAUDE.md), and its address names a private place: nothing here prints an
# address. The fetch's output is thrown away, there is no `set -x`, and a failure says which entry by its number
# in GATE_DATA and nothing more. The key is given to the client through this process's environment: it is in no
# argument, no file and no layer. GATE_DATA's text is read into a variable and written to no file. The client's
# own files and a file not yet checked are in a work folder, which a trap removes however this script ends.
#
# GATE_DATA is text in the fleet's list form, one entry a line. Blank lines and lines starting with `#` are
# skipped, anywhere (the first line is such a comment, with the data's version word):
#
#   <address><TAB><destination>
#
# Exactly one tab separates the two; spaces around each side are trimmed. A line with no tab, or more than one,
# is refused. An address ending in `/` is a folder. Here the list has ONE entry: the folder that holds the game
# data, with the destination `data/`. Anything else is refused: another destination, a second entry, an address
# that is one object.
#
# From that folder this takes the files tools/data.md5 lists and no others, by `make data`'s own fetch
# (wl6data.py, beside this file in the image with its list): each file is fetched to NAME.part, held to its size
# and MD5, and only then put in DEST. Then `wl6data.py check DEST` says, by name, that every file is there and
# right: a missing or wrong file fails the build. It prints names, sizes and MD5s, never an address.
#
# skip (a desk try: `docker build --build-arg PRIVATE_DATA=skip`) fetches nothing and says so; such an image has
# no game data, and a test that needs it fails until a copy is put in the checkout's private/.
set -eu
mode=${1:?fetch or skip} dest=${2:?the data folder}
here=$(dirname "$0")
fail() { echo "data: $*" >&2; exit 1; }

case $mode in
skip) echo "data: skipped (PRIVATE_DATA=skip): this image has no game data"; exit 0 ;;
fetch) ;;
*) fail "PRIVATE_DATA is fetch or skip" ;;
esac
for s in GATE_DATA CI_DATA_KEY_ID CI_DATA_KEY; do
    [ -s "/run/secrets/$s" ] ||
        fail "the build was not given $s (the repository's variable GATE_DATA and its two secrets; a desk try: --build-arg PRIVATE_DATA=skip)"
done
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 143' HUP INT TERM
AWS_ACCESS_KEY_ID=$(cat /run/secrets/CI_DATA_KEY_ID)
AWS_SECRET_ACCESS_KEY=$(cat /run/secrets/CI_DATA_KEY)
export AWS_ACCESS_KEY_ID AWS_SECRET_ACCESS_KEY AWS_DEFAULT_REGION=us-east-1 AWS_EC2_METADATA_DISABLED=true
HOME=$work
export HOME

n=0
tab=$(printf '\t')
trim() { printf '%s' "$1" | sed 's/^ *//; s/ *$//'; }
entries=$(tr -d '\r' </run/secrets/GATE_DATA)
while IFS= read -r line || [ -n "$line" ]; do
    case $(printf '%s' "$line" | tr -d " $tab") in '' | '#'*) continue ;; esac
    n=$((n + 1))
    [ "$n" -eq 1 ] || fail "entry $n: GATE_DATA has more than one entry; this image takes one folder"
    case $line in
    *"$tab"*"$tab"*) fail "entry $n: more than one tab (an entry is an address, one tab, a destination)" ;;
    *"$tab"*) ;;
    *) fail "entry $n: no tab (an entry is an address, one tab, a destination)" ;;
    esac
    addr=$(trim "${line%%"$tab"*}")
    to=$(trim "${line#*"$tab"}")
    case $addr in s3://?*/) ;;
    s3://?*) fail "entry $n: its address is one object; the game data is a folder (an address ending in /)" ;;
    *) fail "entry $n: what is before the tab is not an address" ;;
    esac
    [ "$to" = data/ ] ||
        fail "entry $n: its destination is not data/, the one folder this image takes (docs/BUILD.md, The game data)"
    mkdir -p "$dest"
    # make data's own fetch: each listed file to NAME.part, checked, then put in place. It names the address in
    # nothing it prints, and what the client says is scrubbed; all of it is thrown away here all the same.
    WOLF_DATA_URI=$addr python3 -I "$here/wl6data.py" fetch "$dest" >/dev/null 2>&1 ||
        fail "entry $n: the fetch failed, or a file fetched was not the one tools/data.md5 lists"
done <<EOF
$entries
EOF
[ "$n" -gt 0 ] || fail "GATE_DATA has no entry"
rm -f "$dest"/*.part
# by name, size and MD5: every file of the list, loudly, so the build's log says what the image holds
python3 -I "$here/wl6data.py" check "$dest" || fail "what was fetched is not the game data tools/data.md5 lists"
chmod -R a+rX "$dest"
echo "data: the game data was fetched and checked"
