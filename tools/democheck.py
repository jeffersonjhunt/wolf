"""democheck: the card's demo checksums against the host build's (W4, #13; the owner's decisions on its plan).

    python3 -I tools/democheck.py HOSTDIR TRANSCRIPT OUT GOLDENS [SHA256]

HOSTDIR is where the host build played the same demos (wolf3d -oodemos N): its GOLDEN.TXT, one line a step
("D S CRC") and one at each demo's end ("D end S playstate P"), and its GOLDEN.BIN, the bytes each step's checksum
covers (reference/oo2ref_golden.c). TRANSCRIPT is the card's COM1 as oo2-test wrote it, where the program's lines
are in ESC _ ... ESC \\ strings (src/oo2/oosay.c), the checksums as "wolf: golden D S CRC" and "wolf: golden D end
S playstate P" (src/oo2/demos.c). It writes the card's lines back as a GOLDEN.TXT, with CR LF, to OUT, and compares
them with the host's, line by line. It fails (exit 1):
- at the first line that differs, naming the demo and step and both lines, and the -oodump to ask the card for, or
  the line the card is missing there;
- on a line the card is missing (its run stopped short) or has more of;
- on a demo with no end line or no step line, on either side, or a host file with no demo at all: a compare like
  that compares nothing;
- on a "wolf: FAIL" line, a stack that overflowed, or no stack line at all (the program never ended).
The card's lines must also be the first lines of GOLDENS, the reference's GOLDEN.TXT (make goldens'
build/goldens/GOLDEN.TXT), whatever N, with CR LF or LF alike (review D3 on #13): so the card is tied to id's
program in every run, not only through the host build. It fails if GOLDENS is missing or empty, naming the first
card line that isn't the goldens', or a card line past the goldens' end.
With SHA256 (reference/goldens.sha256), and the host's lines all four demos, OUT's SHA-256 must be the one there for
GOLDEN.TXT: the card's run is then tied straight to id's program.

The frames (W6, #15: the owner's decision 4 on its plan): the card prints a line for each frame of a golden demo,
"wolf: frame D F S CRC" (src/oo2/view.c), the fields of the host's FRAMES.TXT in HOSTDIR (reference/oo2ref_frames.c:
the demo, the frame, the step after it, the CRC-32 of the view's indexes). Every one of the host's lines must be the
card's, in order, and no more: it fails at the first that differs (naming the frame, its step and both CRCs, and
-ooframe D F to keep it whole on the host), on a frame the card is missing or has more of, on no FRAMES.TXT or a
host file with no frame, and on frames whose CRCs are all the same (a compare of nothing).

The palettes (W6's fourth pull request, the owner's decision 7 on its plan): the card prints a line for each palette
set in a golden demo, "wolf: palette D S CRC" (src/port/id_vl.c), the CRC-32 of the 256 12-bit words it sent; the
host writes PALETTE.TXT, the CRC of VL_SetPalette's rounding of the palette, made again for the line. So the card's
kept palettes are held to the rounding, entry for entry. The same rules as the frames': the first set that differs
is named, by its demo and step, and a missing file, no set, a set missing or extra, and sets that all have one CRC
fail.

GOLDENS "-" leaves out the goldens' compare, and says so: make demoview's runs at other view sizes aren't id's demo
(src/port/video.c), so they are held to the host only.

If the card printed a step's record (-oodump D S: "wolf: dump D S N", then "wolf: dump OFFSET HEX" lines), it is
compared, field by field, with the host's record for that step (tools/ref/golddiff.py's layout), and each field
that differs is named with both values. The card's time lines ("wolf: demo D steps ...", "wolf: demos steps ...",
"wolf: speed D frames ...", "wolf: palettes kept ...") are printed as they are, records for the report, never
compared. Standard library only.
"""
import hashlib
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ref"))
import golddiff  # noqa: E402  (tools/ref/golddiff.py: the record's layout)

STEP = re.compile(r"^(\d) (\d+) [0-9a-f]{8}$")
FRAME = re.compile(r"^(\d) (\d+) (\d+) ([0-9a-f]{8})$")
PALETTE = re.compile(r"^(\d) (\d+) ([0-9a-f]{8})$")
END = re.compile(r"^(\d) end (\d+) playstate \d+$")


def lines(path):
    """The lines in a transcript, with the card's ESC _ ... ESC \\ strings taken apart"""
    text = open(path, encoding="latin-1").read().replace("\r", "\n")
    text = text.replace("\x1b_", "\n").replace("\x1b\\", "\n")
    return [l.strip() for l in text.split("\n")]


def demos(golden, name, problems):
    """{demo: (steps, has end)}, and each line's (demo, step or 'end')"""
    seen, where = {}, []
    for l in golden:
        m, e = STEP.match(l), END.match(l)
        if m:
            d = int(m.group(1))
            steps, end = seen.get(d, (0, False))
            seen[d] = (steps + 1, end)
            where.append((d, int(m.group(2)), False))
        elif e:
            d = int(e.group(1))
            steps, end = seen.get(d, (0, False))
            seen[d] = (steps, True)
            where.append((d, int(e.group(2)), True))
        else:
            problems.append("%s: a golden line that isn't one: %r" % (name, l))
            where.append((None, None, False))
    return seen, where


def carddump(card, problems):
    """(demo, step, record bytes) from the card's -oodump lines, or None"""
    head, data = None, {}
    for l in card:
        if not l.startswith("wolf: dump "):
            continue
        f = l.split()[2:]
        if len(f) == 3 and all(x.isdigit() for x in f):
            if head:
                problems.append("the card printed two records")
            head = tuple(int(x) for x in f)
        elif len(f) == 2 and f[0].isdigit() and re.match(r"^([0-9a-f]{2})+$", f[1]):
            data[int(f[0])] = bytes.fromhex(f[1])
        else:
            problems.append("a dump line that isn't one: %r" % l)
    if not head:
        return None
    rec, off = b"", 0
    while off in data:
        rec += data[off]
        off += len(data[off])
    if len(rec) != head[2]:
        problems.append("the card's record of demo %d step %d has %d bytes of the %d it says" %
                        (head[0], head[1], len(rec), head[2]))
        return None
    return head[0], head[1], rec


def frames(hostdir, card_all, problems):
    """The card's frame lines against the host's FRAMES.TXT"""
    path = os.path.join(hostdir, "FRAMES.TXT")
    if not os.path.isfile(path):
        problems.append("there is no %s: the host drew no frame to compare the card's with" % path)
        return
    host = [l.rstrip("\r\n") for l in open(path, encoding="ascii")]
    card = [l[len("wolf: frame "):] for l in card_all if l.startswith("wolf: frame ")]
    for name, got in (("the host's FRAMES.TXT", host), ("the card's frames", card)):
        bad = [l for l in got if not FRAME.match(l)]
        if bad:
            problems.append("%s: a frame line that isn't one: %r" % (name, bad[0]))
            return
    if not host:
        problems.append("the host's FRAMES.TXT has no frame: nothing to compare")
        return
    if len(host) > 1 and len(set(l.split()[3] for l in host)) == 1:
        problems.append("every one of the host's %d frames has the CRC %s: the frames compare nothing"
                        % (len(host), host[0].split()[3]))
    for i in range(max(len(host), len(card))):
        h = host[i] if i < len(host) else None
        c = card[i] if i < len(card) else None
        if h == c:
            continue
        if h is None:
            problems.append("the card has %d frames more than the host's %d, from %r" % (len(card) - len(host),
                                                                                     len(host), c))
        elif c is None:
            problems.append("the card's frames stop after %d of the host's %d: demo %s frame %s is missing"
                            % (len(card), len(host), h.split()[0], h.split()[1]))
        else:
            d, f, s, crc = h.split()
            problems.append("demo %s frame %s (before step %s) differs: the host's %s, the card's line %s (-ooframe %s %s "
                            "keeps the host's whole)" % (d, f, s, crc, c, d, f))
        return
    print("democheck: the card's %d frames are the host's, CRC for CRC (%d CRCs)"
          % (len(card), len(set(l.split()[3] for l in card))))


def palettes(hostdir, card_all, problems):
    """The card's palette lines against the host's PALETTE.TXT"""
    path = os.path.join(hostdir, "PALETTE.TXT")
    if not os.path.isfile(path):
        problems.append("there is no %s: the host set no palette to compare the card's with" % path)
        return
    host = [l.rstrip("\r\n") for l in open(path, encoding="ascii")]
    card = [l[len("wolf: palette "):] for l in card_all if l.startswith("wolf: palette ")]
    for name, got in (("the host's PALETTE.TXT", host), ("the card's palettes", card)):
        bad = [l for l in got if not PALETTE.match(l)]
        if bad:
            problems.append("%s: a palette line that isn't one: %r" % (name, bad[0]))
            return
    if not host:
        problems.append("the host's PALETTE.TXT has no palette: nothing to compare")
        return
    crcs = set(l.split()[2] for l in host)
    if len(host) > 1 and len(crcs) == 1:
        problems.append("every one of the host's %d palettes has the CRC %s: the palettes compare nothing"
                        % (len(host), host[0].split()[2]))
    for i in range(max(len(host), len(card))):
        h = host[i] if i < len(host) else None
        c = card[i] if i < len(card) else None
        if h == c:
            continue
        if h is None:
            problems.append("the card set %d palettes more than the host's %d, from %r" % (len(card) - len(host),
                                                                                       len(host), c))
        elif c is None:
            problems.append("the card's palettes stop after %d of the host's %d: demo %s's set before step %s is "
                            "missing" % (len(card), len(host), h.split()[0], h.split()[1]))
        else:
            d, st, crc = h.split()
            problems.append("demo %s's palette set %d (before step %s) differs: the host's rounding %s, the card's "
                            "line %s" % (d, i, st, crc, c))
        return
    print("democheck: the card's %d palette sets are the host's rounding, CRC for CRC (%d palettes)"
          % (len(card), len(crcs)))


def main():
    if len(sys.argv) not in (5, 6):
        sys.exit(__doc__)
    hostdir, transcript, out, goldens = sys.argv[1:5]
    problems = []
    host = [l.rstrip("\r\n") for l in open(os.path.join(hostdir, "GOLDEN.TXT"), encoding="ascii")]
    card_all = lines(transcript)
    card = [l[len("wolf: golden "):] for l in card_all if l.startswith("wolf: golden ")]
    with open(out, "w", encoding="ascii", newline="") as f:
        f.write("".join(l + "\r\n" for l in card))

    for l in card_all:
        if l.startswith("wolf: demo ") or l.startswith("wolf: demos ") or l.startswith("wolf: speed ") \
                or l.startswith("wolf: palettes "):
            print("democheck: the card's record: %s" % l[len("wolf: "):])
    if any(l.startswith("wolf: FAIL") for l in card_all):
        problems.append("the card printed wolf: FAIL")
    stack = [l for l in card_all if l.startswith("stack: ")]
    if any("overflow" in l for l in stack):
        problems.append("the card's stack overflowed: %s" % stack[0])
    elif not stack:
        problems.append("the card printed no stack line: the program never ended")
    else:
        print("democheck: the card's %s" % stack[-1])

    hseen, hwhere = demos(host, "the host", problems)
    cseen, cwhere = demos(card, "the card", problems)
    n = len(hseen)
    if n == 0:
        problems.append("the host's GOLDEN.TXT has no demo: nothing to compare")
    for d in range(n):
        for name, seen in (("the host", hseen), ("the card", cseen)):
            steps, end = seen.get(d, (0, False))
            if not steps:
                problems.append("%s has no step of demo %d: nothing compared there" % (name, d))
            if not end:
                problems.append("%s has no end for demo %d" % (name, d))
    if sorted(hseen) != list(range(n)):
        problems.append("the host's demos are %s, not 0 to %d" % (sorted(hseen), n - 1))

    first = None
    for i in range(max(len(host), len(card))):
        h = host[i] if i < len(host) else None
        c = card[i] if i < len(card) else None
        if h == c:
            continue
        if h is None:
            first = "the card has %d lines more than the host's %d, from %r" % (len(card) - len(host), len(host), c)
        elif c is None:
            d, s, e = hwhere[i]
            first = ("the card's lines stop after %d of the host's %d: demo %d %s%d is missing"
                     % (len(card), len(host), d, "end " if e else "step ", s))
        elif i + 1 < len(host) and c == host[i + 1]:
            d, s, e = hwhere[i]
            first = "demo %d %s%d is missing from the card: the host's %s" % (d, "end at step " if e else "step ", s, h)
        else:
            d, s, e = hwhere[i]
            first = ("demo %d %s%d differs: the host's %s, the card's %s" % (d, "end at step " if e else "step ", s, h, c)
                     + ("" if e else " (the card's record of it: -oodemos %d -oodump %d %d)" % (n, d, s)))
        break
    if first:
        problems.append(first)

    if goldens == "-":
        print("democheck: not compared with the goldens (-): the run isn't id's demo (make demoview)")
    elif not os.path.isfile(goldens):
        problems.append("there is no %s: the card can't be compared with the goldens (make goldens)" % goldens)
    else:
        gold = [l.rstrip("\r\n") for l in open(goldens, encoding="ascii")]
        if not gold:
            problems.append("%s is empty: nothing to compare the card with" % goldens)
        for i, c in enumerate(card):
            if i >= len(gold):
                problems.append("the card's line %d, %s, is past the goldens' end (%d lines)" % (i + 1, c, len(gold)))
                break
            if c != gold[i]:
                problems.append("the card's line %d is not the goldens': the goldens' %s, the card's %s (%s)"
                                % (i + 1, gold[i], c, goldens))
                break
        else:
            if gold and card:
                print("democheck: the card's %d lines are the first %d of the goldens' %d (%s)"
                      % (len(card), len(card), len(gold), goldens))

    frames(hostdir, card_all, problems)
    palettes(hostdir, card_all, problems)

    dump = carddump(card_all, problems)
    if dump:
        d, s, rec = dump
        steps = [w for w in hwhere if w[0] is not None and not w[2]]
        if (d, s, False) not in steps:
            problems.append("the host has no step %d of demo %d for the card's record" % (s, d))
        else:
            hrec = golddiff.records(os.path.join(hostdir, "GOLDEN.BIN"))
            k = steps.index((d, s, False))
            if k >= len(hrec):
                problems.append("the host's GOLDEN.BIN has no record %d" % k)
            else:
                hf, cf = dict(golddiff.fields(hrec[k])), dict(golddiff.fields(rec))
                names = [x for x, _ in golddiff.fields(hrec[k])] + [x for x, _ in golddiff.fields(rec) if x not in hf]
                diffs = [x for x in names if hf.get(x) != cf.get(x)]
                for x in diffs[:30]:
                    print("democheck:   demo %d step %d %s: the host's %s, the card's %s" % (d, s, x, hf.get(x), cf.get(x)))
                if not diffs:
                    print("democheck: the card's record of demo %d step %d is the host's, field for field (%d bytes)"
                          % (d, s, len(rec)))
                else:
                    problems.append("the card's record of demo %d step %d differs in %d fields" % (d, s, len(diffs)))

    if not problems:
        print("democheck: the card's %d lines are the host's: demos 0-%d, %d steps, each demo's end"
              % (len(card), n - 1, sum(st for st, _ in cseen.values())))
    if len(sys.argv) == 6 and n == 4 and not problems:
        want = None
        for l in open(sys.argv[5], encoding="ascii"):
            f = l.split()
            if len(f) == 2 and f[1] == "GOLDEN.TXT":
                want = f[0]
        got = hashlib.sha256(open(out, "rb").read()).hexdigest()
        if not want:
            problems.append("%s has no GOLDEN.TXT line" % sys.argv[5])
        elif got != want:
            problems.append("the card's GOLDEN.TXT is %s, not the goldens' %s (%s)" % (got, want, sys.argv[5]))
        else:
            print("democheck: the card's GOLDEN.TXT is the goldens' (%s)" % sys.argv[5])
    for p in problems:
        print("democheck: %s" % p)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
