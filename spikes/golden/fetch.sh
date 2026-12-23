#!/bin/sh
# fetch.sh DIR: id's Wolfenstein 3D source release at the pinned commit, into DIR (which must not exist), with the
# reference build's changes (oo2ref.patch) applied. id's source is not committed here: W1 imports it.
set -eu
dir=$1
here=$(cd "$(dirname "$0")" && pwd)
url=https://github.com/id-Software/wolf3d.git
commit=05167784ef009d0d0daefe8d012b027f39dc8541     # "Updated for additional formatting corrections."
[ ! -e "$dir" ] || { echo "fetch: $dir exists" >&2; exit 1; }
git clone -q "$url" "$dir"
git -C "$dir" -c advice.detachedHead=false checkout -q "$commit"
git -C "$dir" apply --whitespace=nowarn "$here/oo2ref.patch"
