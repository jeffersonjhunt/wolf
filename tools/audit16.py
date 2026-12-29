"""audit16.py: the 16-bit audit (docs/audit16.md). Runs tools/audit16/audit16.sh in the audit16 image over id's
files as the host build compiles them (build/host/src, from make host), and compares what it finds with the reviewed
list, tools/audit16/reviewed.txt.
IMAGE is the audit16 image, or "here" in the gate's builder image, which holds the same compiler
(tools/builder/Dockerfile): the pass then runs in place, with no Docker.

    python3 -I tools/audit16.py IMAGE FILE...       exit 0 if every finding is reviewed and every review still found
    python3 -I tools/audit16.py IMAGE --list FILE... the findings, in the reviewed list's form, unreviewed ones marked

A finding is FILE, the line's text (tabs and runs of spaces made one space) and what was found; the reviewed list
holds those three, tab-separated, then a tab, "#" and why the host and the card give the same answer there (or the
cast that makes them). Keyed by the text, not the line's number, so a change elsewhere in the file doesn't move it.
Standard library only.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REVIEWED = os.path.join(HERE, "audit16", "reviewed.txt")


def hostpath(p):
    try:
        return subprocess.run(["hostpath", p], capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return p


def findings(image, files):
    root = os.getcwd()
    if image == "here":     # the gate's builder image holds the audit's compiler: the pass runs in place
        cmd = ["sh", "tools/audit16/audit16.sh"] + files
    else:
        cmd = ["docker", "run", "--rm", "--user", "%d:%d" % (os.getuid(), os.getgid()), "-v", hostpath(root) + ":/w",
               "-w", "/w", image, "sh", "tools/audit16/audit16.sh"] + files
    out = subprocess.run(cmd, capture_output=True, text=True)
    if out.returncode != 0 or "audit16-failed" in out.stdout:
        sys.exit("audit16: the pass failed:\n" + out.stdout[-2000:] + out.stderr[-2000:])
    found = []
    for line in out.stdout.splitlines():
        m = re.match(r"(WOLFSRC/[^:]+):(\d+):(\d+): (\w+): (.*)$", line)
        if not m:
            continue
        f, l, c, kind, what = m.groups()
        src = open(os.path.join("wolf3d", f), encoding="latin-1").read().splitlines()
        text = re.sub(r"\s+", " ", src[int(l) - 1]).strip() if int(l) <= len(src) else ""
        found.append((f, int(l), text, "%s: %s" % (kind, what)))
    return found


def reviewed():
    out = {}
    for line in open(REVIEWED, encoding="utf-8"):
        if not line.strip() or line.startswith("#"):
            continue
        parts = line.rstrip("\n").split("\t")
        if len(parts) != 4 or not parts[3].startswith("#"):
            sys.exit("audit16: a malformed line in %s: %s" % (REVIEWED, line.strip()))
        out[tuple(parts[:3])] = parts[3]
    return out


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    image, files = argv[1], argv[2:]
    listing = files[0] == "--list"
    if listing:
        files = files[1:]
    found = findings(image, files)
    rev = reviewed()
    keys = set()
    new = []
    for f, l, text, what in found:
        k = (f, text, what)
        keys.add(k)
        if listing:
            print("\t".join(k) + "\t" + rev.get(k, "# UNREVIEWED (line %d)" % l))
        elif k not in rev:
            new.append("%s:%d: %s\n    %s" % (f, l, what, text))
    if listing:
        return
    stale = [k for k in rev if k not in keys]
    for n in new:
        print("audit16: not reviewed: " + n)
    for k in stale:
        print("audit16: reviewed, and no longer found: %s: %s: %s" % k)
    print("audit16: %d findings in %d files, %d reviewed, %d not, %d reviews no longer found"
          % (len(found), len(files), len(found) - len(new), len(new), len(stale)))
    sys.exit(1 if new or stale or not found else 0)


if __name__ == "__main__":
    main(sys.argv)
