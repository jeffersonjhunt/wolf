#!/bin/sh
# audit16.sh FILE...: inside the audit16 image, from the worktree's root, after make host has made build/host/src:
# each of id's files as the host build compiles it, through clang's syntax tree and tools/audit16/ast16.py. The
# findings go to stdout; a file whose tree can't be read prints "audit16-failed", which tools/audit16.py refuses.
set -u
for f in "$@"; do
    clang -x c -std=gnu89 -funsigned-char -fshort-enums -fwrapv -fsyntax-only -ferror-limit=0 -Wno-everything \
        -DOO2_HOST -DOO2_GOLDEN -include src/port/borland.h -Ibuild/host/src -Isrc/port -Isrc/host \
        -idirafter build/host/shim -Xclang -ast-dump=json "$f" 2>/dev/null | python3 tools/audit16/ast16.py 2>/tmp/ast16.err \
        || { echo "audit16-failed: $f"; cat /tmp/ast16.err; }
    grep -q '^ast16: checked' /tmp/ast16.err || echo "audit16-failed: $f (no syntax tree)"
done
exit 0
