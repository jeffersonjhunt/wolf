#!/bin/sh
# audit16.sh FILE...: inside the audit16 image, from the worktree's root, after make host has made build/host/src:
# each of id's files as the host build compiles it, through clang's syntax tree and tools/audit16/ast16.py. The
# findings go to stdout. A file clang can't parse whole (it exits non-zero or reports an error), or whose tree can't
# be read, prints "audit16-failed", which tools/audit16.py refuses: a partial tree would be a partial audit.
set -u
t=$(mktemp -d)
for f in "$@"; do
    clang -x c -std=gnu89 -funsigned-char -fshort-enums -fwrapv -fsyntax-only -ferror-limit=0 -Wno-everything \
        -DOO2_HOST -DOO2_GOLDEN -include src/port/borland.h -Ibuild/host/src -Isrc/port -Isrc/host \
        -idirafter build/host/shim -Xclang -ast-dump=json "$f" >"$t/ast.json" 2>"$t/clang.err"
    status=$?
    if [ $status -ne 0 ] || grep -q 'error:' "$t/clang.err"; then
        echo "audit16-failed: $f (clang exited $status)"
        head -20 "$t/clang.err"
        continue
    fi
    python3 tools/audit16/ast16.py <"$t/ast.json" 2>"$t/ast16.err" || { echo "audit16-failed: $f"; cat "$t/ast16.err"; }
    grep -q '^ast16: checked' "$t/ast16.err" || echo "audit16-failed: $f (no syntax tree)"
done
exit 0
