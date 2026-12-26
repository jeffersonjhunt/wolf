"""oocheck: compiles id's game files and the port's with oocc, and fails on what loses bits on the OO-2 (#11).

    python3 -I tools/oocheck.py CC65 OUTDIR [--strict] FLAGS... -- FILE...

After DOOM's tools/oocheck.py, which this follows. Each FILE is compiled as the card build compiles it: id's files
as they are in wolf3d/ (oocc's int, unsigned and long are Borland's widths, so the host build's rewrite,
tools/host16.py, isn't wanted), each after src/port/borland.h; id's by links (build/oo/src: the Makefile's), and
named by the files they link to. oocc has no -include, so each FILE gets a wrapper,
OUTDIR/oo_<name>.c, of two lines, which includes borland.h and then FILE by its name from FILE's folder (-I); the
assembly goes to OUTDIR/<name>.s. A warning or error names FILE, or the header it is in, by its path from here
(a link, such as the lower-case names of id's headers, is followed to its file).

It fails (exit 1) on any error, and on a file oocc can't compile; and on the warnings that mean a value loses bits
under oocc, where int is 16 bits and a pointer 24:
  - a shift by 16 or more of an int, which gives 0;
  - a signed constant overflowing;
  - a pointer converted to an int, which loses its bank, or an int to a pointer;
  - a comparison oocc finds always true or always false: under oocc an enum (id's boolean too) is a byte where its
    values fit one, so a test such as WL_DRAW's gamestate.weapon != -1 is always true;
  - a printf format that doesn't fit its argument, or lacks one;
  - a float constant made an integer that loses its fraction (int x = 1.5): oocc has no float, so id's float
    constants must become exact integers by hand, as H1's par times and HEIGHTRATIO did.
It fails too on oocc's port32 warnings (-W +port32: a 32-bit value narrowed to 16 bits, or arithmetic done in 16
bits and then widened) at a line the reviewed list (tools/oocheck/reviewed.txt) doesn't account for: each
conversion there was read and found to be what id meant on Borland, where int was 16 bits too. A warning counts as
reviewed when its line is a reviewed line of the file the warning names (a header's, for a warning in a header),
or, for a statement over several lines, one of up to three lines before it in the same statement: none ending in
;, { or }. An entry for a file checked, or for a header, that no warning matches fails too (stale): the list says
only what is true now.

It fails too on a bare sizeof of an array that has moved off the data bank (the owner's decision 2 on #11): actorat,
objlist, statobjlist, redshifts and whiteshifts are pointers to blocks now, and finetangent and sintable pointers into
the tables' block, so sizeof(actorat) is a pointer's size, not the array's. sizeof(*actorat) and sizeof(objlist[0])
are what they were. This reads each file's text, comments left out, so it sees code under any #ifdef, OO2_GOLDEN's
too; a header or a file not checked here isn't read. Since W4 (#13) the card is built with OO2_GOLDEN and
OO2_GOLDBUF, and so is this check (the Makefile's OO2DEFS): id's golden blocks are compiled, and
reference/oo2ref_golden.c is among the port's files (W2's review, finding P4).

--strict is for the port's own files (decision 6 on #11): they are built with --warnings-as-errors, so any warning
in them fails; the reviewed list doesn't apply to them.

Other warnings in id's files are counted, not failed (decision 6: id's files are built without
--warnings-as-errors, and oocheck decides). oocc can't warn of every narrowing, so this check is a floor, and the
card's own tests are the proof. Standard library only.
"""
import os
import re
import subprocess
import sys
from collections import Counter

FATAL = [
    ("shift >= width", re.compile(r"Shift count \d+ >= width")),
    ("constant overflow", re.compile(r"Signed integer constant overflow")),
    ("pointer to int", re.compile(r"loses its bank|Converting pointer to integer")),
    ("int to pointer", re.compile(r"Converting integer to pointer")),
    ("always true or false", re.compile(r"Result of comparison is always (true|false)")),
    ("format", re.compile(r"Format '[^']*' expects|arguments for format")),
    ("float constant", re.compile(r"Floating point constant .* converted to integer loses precision")),
]

# sizeof, then the name with nothing before it but a "(" (not *name), and nothing after it that takes an element
# or a member ([, ->, .)
MOVED = ("actorat", "objlist", "statobjlist", "redshifts", "whiteshifts", "finetangent", "sintable")
BARESIZEOF = re.compile(r"\bsizeof\s*\(?\s*(%s)\b(?!\s*(\[|->|\.))" % "|".join(MOVED))
PORT32 = re.compile(r"may lose bits|then widened to|to 16-bit .* changes it to")
PRELUDE = "borland.h"
REVIEWED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "oocheck", "reviewed.txt")


def reviewed():
    """{file: the set of its reviewed lines' text, each run of whitespace one space (#53: id's lines may hold a tab)}"""
    r = {}
    for l in open(REVIEWED, encoding="utf-8"):
        if l.startswith("#") or "\t" not in l:
            continue
        f, text = l.split("\t")[:2]
        r.setdefault(f, set()).add(" ".join(text.split()))
    return r


def code(line):
    """A line's code, a trailing comment left out and each run of whitespace one space, as the reviewed list keeps it"""
    return " ".join(re.sub(r"\s*(/\*.*?\*/|//.*)\s*$", "", line).split())


def where(path):
    """A file oocc names, as the path from here to the file itself (a link followed)"""
    return os.path.relpath(os.path.realpath(path))


def parse(lines):
    """oocc's messages as (file, line, kind, text, the message as printed), the file by where()"""
    out = []
    for l in lines:
        m = re.match(r"(.*?):(\d+): (Warning|Error|Fatal): (.*)", l)
        if m:
            f = where(m.group(1))
            out.append((f, int(m.group(2)), m.group(3), m.group(4), "%s:%s: %s: %s" % (f, m.group(2), m.group(3), m.group(4))))
    return out


def unreviewed(msgs, known, matched, sources):
    """The port32 warnings whose line is not on the reviewed list; the entries matched go into matched"""
    out = []
    for w, n, kind, text, l in msgs:
        if kind != "Warning" or not PORT32.search(text):
            continue
        if w not in sources:
            sources[w] = open(w, encoding="latin-1").read().split("\n")
        src = sources[w]
        # the warning's line, then up to three before it while they continue its statement
        near = [code(src[n - 1])] if n <= len(src) else []
        for k in range(n - 2, max(-1, n - 5), -1):
            t = code(src[k])
            if not t or t.endswith((";", "{", "}")):
                break
            near.append(t)
        hit = [t for t in near if t in known.get(w, ())][:1]
        matched.update((w, t) for t in hit)
        if not hit:
            out.append(l + "  (port32, not on the reviewed list)")
    return out


def baresizeof(f):
    """The lines of FILE that take a bare sizeof of an array moved off the data bank, comments left out"""
    text = open(f, encoding="latin-1").read()
    text = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)
    found = []
    for n, l in enumerate(text.split("\n"), 1):
        m = BARESIZEOF.search(re.sub(r"//.*", "", l))
        if m:
            found.append("%s:%d: sizeof(%s) is a pointer's size: it is off the data bank (decision 2 on #11)"
                         % (where(f), n, m.group(1)))
    return found


def main(argv):
    if "--" not in argv or len(argv) < 5:
        print("usage: oocheck.py CC65 OUTDIR [--strict] FLAGS... -- FILE...", file=sys.stderr)
        return 2
    i = argv.index("--")
    cc, out, flags, files = argv[1], argv[2], argv[3:i], argv[i + 1:]
    strict = "--strict" in flags
    flags = [f for f in flags if f != "--strict"] + (["--warnings-as-errors"] if strict else [])
    if not files:
        print("oocheck: no files", file=sys.stderr)
        return 1
    os.makedirs(out, exist_ok=True)
    bad, other = 0, Counter()
    known = {} if strict else reviewed()
    matched = set()
    sources = {}
    if not strict and not known:
        print("oocheck: the reviewed list is empty", file=sys.stderr)
        return 1
    checked = set()
    for f in files:
        if not os.path.isfile(f):
            print("oocheck: %s: no such file" % f)
            bad += 1
            continue
        checked.add(where(f))
        name = os.path.splitext(os.path.basename(f))[0]
        wrap = os.path.join(out, "oo_" + name + ".c")	# not <name>.c: a file system may not mind case
        with open(wrap, "w") as w:
            w.write('#include "%s"\n#include "%s"\n' % (PRELUDE, os.path.basename(f)))
        s = os.path.join(out, name + ".s")
        if os.path.exists(s):
            os.remove(s)
        p = subprocess.run([cc] + flags + ["-I", os.path.dirname(f) or ".", "-o", s, wrap],
                           capture_output=True, text=True)
        msgs = parse((p.stdout + p.stderr).splitlines())
        errors = [l for _, _, kind, _, l in msgs if kind in ("Error", "Fatal")]
        fatal = [l for _, _, kind, text, l in msgs if kind == "Warning" and any(r.search(text) for _, r in FATAL)]
        if strict:
            fatal += [l for _, _, kind, _, l in msgs if kind == "Warning" and l not in fatal]
        else:
            fatal += unreviewed(msgs, known, matched, sources)
            for _, _, kind, text, l in msgs:
                if kind == "Warning" and l not in fatal and not PORT32.search(text):
                    other[re.sub(r"'[^']*'|\d+", "_", text)] += 1
        fatal += baresizeof(f)
        failed = p.returncode != 0 or not os.path.isfile(s)
        if failed or errors or fatal:
            bad += 1
            print("oocheck: %s: %s, %d errors, %d failing warnings"
                  % (where(f), "does not compile" if failed else "compiles", len(errors), len(fatal)))
            for l in errors + fatal:
                print("   " + l)
            if failed and not errors:
                print("   " + ((p.stdout + p.stderr).strip() or "(oocc said nothing; exit %d)" % p.returncode))
    stale = sorted((f, t) for f in known for t in known[f]
                   if (f in checked or f.lower().endswith(".h")) and (f, t) not in matched)
    for f, t in stale:
        print("oocheck: reviewed.txt: %s: matches no warning now (delete it): %s" % (f, t))
    print("oocheck: %d files%s, %d failing; %d stale reviewed entries; other warnings: %d"
          % (len(files), " (strict)" if strict else "", bad, len(stale), sum(other.values())))
    for w, n in other.most_common(6):
        print("   %5d  %s" % (n, w))
    return 1 if bad or stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
