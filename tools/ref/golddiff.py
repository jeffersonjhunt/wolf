"""golddiff.py WANT GOT: compare two runs of the four demos, step by step: the reference's (WANT, from make golddump)
and the host's (GOT), each a folder with GOLDEN.TXT and GOLDEN.BIN (reference/oo2ref_golden.c, built with
OO2REF_GOLDEN_DUMP).

GOLDEN.TXT has one checksum a step; GOLDEN.BIN the bytes each checksum covers, one record a step (a 16-bit length,
then the actors' and doors' counts, then the fields). At the first line that differs this stops, and names the
fields of that step's state that differ, with both values. Exits 0 only if every line is the same, there are some,
and each of the four demos has its end line. Standard library only.
"""
import struct
import sys

HEAD = [("rndindex", 2), ("score", 4), ("lives", 2), ("health", 2), ("ammo", 2), ("keys", 2), ("weapon", 2),
        ("chosenweapon", 2), ("bestweapon", 2), ("killcount", 2), ("secretcount", 2), ("treasurecount", 2),
        ("TimeCount", 4)]
ACTOR = [("obclass", 2), ("active", 2), ("state", 2), ("ticcount", 2), ("flags", 2), ("x", 4), ("y", 4),
         ("tilex", 2), ("tiley", 2), ("angle", 2), ("dir", 2), ("hitpoints", 2), ("distance", 4)]
DOOR = [("action", 2), ("position", 2), ("ticcount", 2)]
PWALL = [("pwallstate", 2), ("pwallpos", 2), ("pwallx", 2), ("pwally", 2), ("pwalldir", 2)]


def lines(path):
    return [l.rstrip("\r\n") for l in open(path, encoding="ascii")]


def records(path):
    b = open(path, "rb").read()
    p, out = 0, []
    while p < len(b):
        n = struct.unpack_from("<H", b, p)[0]
        out.append(b[p + 2:p + 2 + n])
        p += 2 + n
    return out


def fields(rec):
    """[(name, value)] of one record"""
    nact, ndoor = struct.unpack_from("<HH", rec, 0)
    layout = list(HEAD)
    for a in range(nact):
        layout += [("actor %d %s" % (a, f), n) for f, n in ACTOR]
    for d in range(ndoor):
        layout += [("door %d %s" % (d, f), n) for f, n in DOOR]
    layout += PWALL
    p, out = 4, [("actors", nact), ("doors", ndoor)]
    for name, n in layout:
        if p + n > len(rec):
            out.append((name, None))
            break
        out.append((name, struct.unpack_from("<H" if n == 2 else "<I", rec, p)[0]))
        p += n
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    want, got = (lines(d + "/GOLDEN.TXT") for d in sys.argv[1:])
    for d in range(4):
        if not any(l.startswith("%d end " % d) for l in want):
            sys.exit("golddiff: %s has no end for demo %d" % (sys.argv[1], d))
    step = -1                               # the record of each step line
    for i, w in enumerate(want):
        g = got[i] if i < len(got) else "(nothing)"
        if " end " not in w:
            step += 1
        if w == g:
            continue
        print("golddiff: line %d differs: the reference's \"%s\", the host's \"%s\"" % (i + 1, w, g))
        if " end " not in w and " end " not in g:
            wr, gr = records(sys.argv[1] + "/GOLDEN.BIN"), records(sys.argv[2] + "/GOLDEN.BIN")
            if step >= len(wr) or step >= len(gr):
                sys.exit("golddiff: GOLDEN.BIN has no record %d (%d and %d records)" % (step, len(wr), len(gr)))
            wf, gf = dict(fields(wr[step])), dict(fields(gr[step]))
            names = [n for n, _ in fields(wr[step])] + [n for n, _ in fields(gr[step]) if n not in wf]
            diffs = [n for n in names if wf.get(n) != gf.get(n)]
            for n in diffs[:30]:
                print("golddiff:   %s: the reference's %s, the host's %s" % (n, wf.get(n), gf.get(n)))
            if not diffs:
                print("golddiff:   the records are the same: the checksum differs over the same bytes")
        sys.exit(1)
    if len(got) != len(want):
        sys.exit("golddiff: the host wrote %d lines, the reference %d" % (len(got), len(want)))
    print("golddiff: %d lines, %d steps, the same" % (len(want), step + 1))


if __name__ == "__main__":
    main()
