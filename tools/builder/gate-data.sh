#!/bin/sh
# What the builder image takes from the private place, fetched when the image is built: the game data, as
# docs/BUILD.md ("The game data") tells anyone to supply their own, and the ia16 toolchain's four package files,
# which their archive no longer publishes (reference/README.md, "The image"). Run by one RUN of
# tools/builder/Dockerfile, which mounts the three settings as files under /run/secrets for that RUN alone:
#
#   sh gate-data.sh fetch|skip DATA IA16 SUMS
#
# DATA is the game data's folder in the image; IA16 the folder the four package files are put in, for the
# Dockerfile's next lines to check and install; SUMS the Dockerfile's list of them (sha256sum's form: the sum, two
# spaces, the name), read here for the names only. The sums are checked by the Dockerfile, not here.
#
# THE GAME DATA IS NEVER PUBLISHED (CLAUDE.md), and an address names a private place: nothing here prints an
# address. The fetch's output is thrown away, there is no `set -x`, and a failure says which entry by its number
# in GATE_DATA and nothing more. The key is given to the client through this process's environment: it is in no
# argument, no file and no layer. GATE_DATA's text is read into a variable and written to no file. The client's
# own files and a file not yet whole are in a work folder, which a trap removes however this script ends.
#
# GATE_DATA is text in the fleet's list form, one entry a line. Blank lines and lines starting with `#` are
# skipped, anywhere (the first line is such a comment, with the data's version word):
#
#   <address><TAB><destination>
#
# Exactly one tab separates the two; spaces around each side are trimmed. A line with no tab, or more than one,
# is refused. An address ending in `/` is a folder. Here the list has TWO entries, in either order, both folders:
#
#   <the folder that holds the game data>/<TAB>data/
#   <the folder that holds the four package files>/<TAB>ia16/
#
# Anything else is refused: another destination, a destination twice, one of the two missing, an address that is
# one object.
#
# - data/: from that folder this takes the files tools/data.md5 lists and no others, by `make data`'s own fetch
#   (wl6data.py, beside this file in the image with its list): each file is fetched to NAME.part, held to its size
#   and MD5, and only then put in DATA. Then `wl6data.py check DATA` says, by name, that every file is there and
#   right: a missing or wrong file fails the build. It prints names, sizes and MD5s, never an address.
# - ia16/: from that folder this takes the four files SUMS names and no others (whatever else the folder holds is
#   never asked for). A file that cannot be fetched fails the build; whether it is the right file is the
#   Dockerfile's check, against the sums written there.
#
# skip (a desk try: `docker build --build-arg PRIVATE_DATA=skip`) fetches nothing and says so; such an image has
# no game data and no ia16 toolchain.
set -eu
mode=${1:?fetch or skip} dest=${2:?the data folder} ia16=${3:?the folder for the package files} sums=${4:?the list of sums}
here=$(dirname "$0")
fail() { echo "data: $*" >&2; exit 1; }

case $mode in
skip)
    echo "data: skipped (PRIVATE_DATA=skip): this image has no game data and no ia16 toolchain."
    echo "data: the reference's runs cannot be made in it, and a test that needs the data fails; it shows only that the rest of the image builds"
    exit 0 ;;
fetch) ;;
*) fail "PRIVATE_DATA is fetch or skip" ;;
esac
for s in GATE_DATA CI_DATA_KEY_ID CI_DATA_KEY; do
    [ -s "/run/secrets/$s" ] ||
        fail "the build was not given $s (the repository's variable GATE_DATA and its two secrets; a desk try: --build-arg PRIVATE_DATA=skip)"
done
names=$(cut -c67- "$sums")
[ -n "$names" ] || fail "the list of the ia16 toolchain's files names none"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 143' HUP INT TERM
AWS_ACCESS_KEY_ID=$(cat /run/secrets/CI_DATA_KEY_ID)
AWS_SECRET_ACCESS_KEY=$(cat /run/secrets/CI_DATA_KEY)
export AWS_ACCESS_KEY_ID AWS_SECRET_ACCESS_KEY AWS_DEFAULT_REGION=us-east-1 AWS_EC2_METADATA_DISABLED=true
HOME=$work
export HOME

n=0 got_data='' got_ia16=''
tab=$(printf '\t')
trim() { printf '%s' "$1" | sed 's/^ *//; s/ *$//'; }
entries=$(tr -d '\r' </run/secrets/GATE_DATA)
while IFS= read -r line || [ -n "$line" ]; do
    case $(printf '%s' "$line" | tr -d " $tab") in '' | '#'*) continue ;; esac
    n=$((n + 1))
    case $line in
    *"$tab"*"$tab"*) fail "entry $n: more than one tab (an entry is an address, one tab, a destination)" ;;
    *"$tab"*) ;;
    *) fail "entry $n: no tab (an entry is an address, one tab, a destination)" ;;
    esac
    addr=$(trim "${line%%"$tab"*}")
    to=$(trim "${line#*"$tab"}")
    case $addr in s3://?*/) ;;
    s3://?*) fail "entry $n: its address is one object; this image takes folders (an address ending in /)" ;;
    *) fail "entry $n: what is before the tab is not an address" ;;
    esac
    case $to in
    data/)
        [ -z "$got_data" ] || fail "entry $n: the destination data/ is named twice"
        got_data=1
        mkdir -p "$dest"
        # make data's own fetch: each listed file to NAME.part, checked, then put in place. It names the address
        # in nothing it prints, and what the client says is scrubbed; all of it is thrown away here all the same.
        WOLF_DATA_URI=$addr python3 -I "$here/wl6data.py" fetch "$dest" >/dev/null 2>&1 ||
            fail "entry $n: the fetch failed, or a file fetched was not the one tools/data.md5 lists"
        ;;
    ia16/)
        [ -z "$got_ia16" ] || fail "entry $n: the destination ia16/ is named twice"
        got_ia16=1
        mkdir -p "$ia16"
        for f in $names; do
            aws s3 cp --only-show-errors --no-progress "$addr$f" "$work/$f" >/dev/null 2>&1 ||
                fail "entry $n: the fetch of $f failed (the client's exit $?)"
            [ -s "$work/$f" ] || fail "entry $n: nothing was fetched for $f"
            mv "$work/$f" "$ia16/$f"
        done
        ;;
    *) fail "entry $n: its destination is not data/ or ia16/, the two folders this image takes (docs/BUILD.md, On the runner)" ;;
    esac
done <<EOF
$entries
EOF
[ -n "$got_data" ] || fail "GATE_DATA has no entry for data/ (the game data's folder)"
[ -n "$got_ia16" ] || fail "GATE_DATA has no entry for ia16/ (the folder of the ia16 toolchain's four files)"
rm -f "$dest"/*.part
# by name, size and MD5: every file of the list, loudly, so the build's log says what the image holds
python3 -I "$here/wl6data.py" check "$dest" || fail "what was fetched is not the game data tools/data.md5 lists"
chmod -R a+rX "$dest" "$ia16"
echo "data: the game data was fetched and checked; the ia16 toolchain's files were fetched: $(ls "$ia16" | wc -l), to be checked next"
