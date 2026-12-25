"""screencheck: the card's screens against the host build's (W5, issue 14; the owner's decision 9 on its plan).

    python3 -I tools/screencheck.py list GFXV_WL6.H TEST HOSTOUT CARDLOG
    python3 -I tools/screencheck.py shot NAME HOST/SHOTi.BIN CARD.ppm

Both builds print a line for each screen they show under -ooscreens N (src/port/id_vl.c):

    wolf: screen I CHUNK PAGE PALETTE

I from 1, CHUNK the last picture chunk drawn before it, PAGE a CRC-32 of the page shown (64,000 palette indexes)
and PALETTE one of id's palette as set (768 bytes).

list compares the host's lines (HOSTOUT, its output) with the card's (CARDLOG, oo2-test's transcript), entry by
entry, keyed by I, as tools/sumcheck.py does. It fails on an entry that differs, is missing from the card, is
extra, or appears twice on either side; on a card that says "wolf: FAIL"; on a screen whose chunk is not the label
TEST's "# screens:" line gives it (by its name in GFXV_WL6.H: "screen 3 is CREDITSPIC, not TITLEPIC"), on either
side, or a count of screens other than that line's; and if every page's CRC is the same (a compare of nothing).
The sums compare the indexes themselves, which covers what a picture can't: two of id's entries that round to one
12-bit colour.

shot compares one screen in every pixel: the host's SHOTi.BIN (the page shown, then id's 6-bit palette as set),
through the card's rounding to 12 bits, (v * 15 + 31) / 63, against the card's screen as oo2-test kept it (a
640 x 480 PPM, each channel the card's 4 bits times 17). Each of the 64,000 pixels is checked at all four of its
screen pixels (the layer doubles it), at screen rows 40 to 439 (the page centred), so the picture's place, pitch,
doubling and palette are all checked; and the 40 rows above and below must be entry 0's colour. It names the first
differences, and prints the figures: pixels compared, how many differ, the colours seen. It fails as a compare of
nothing when the host's picture has fewer than 8 colours, and when the card's picture is not 640 x 480.

Standard library only. The shots and the screens are made from the game data: they stay in build/.
"""
import re
import sys

LINE = re.compile(r"^wolf: screen (\d+) (\d+) ([0-9a-f]{8}) ([0-9a-f]{8})\s*$")
FIRST = 8            # the differences named
TOP = 40             # the picture's first screen row


def fail(why):
    print("screencheck: " + why)
    sys.exit(1)


def read(path):
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError as e:
        fail(str(e))


def names(header):
    """GFXV_WL6.H's graphics enum: each chunk's name by its number"""
    text = read(header).decode("latin-1")
    body = text[text.index("enum {"):text.index("}", text.index("enum {"))]
    out, n = {}, 0
    for m in re.finditer(r"(\w+)\s*(?:=\s*(\d+))?\s*,", body):
        if m.group(2):
            n = int(m.group(2))
        out[n] = m.group(1)
        n += 1
    return out


def screens(path, who):
    entries = {}
    for raw in read(path).decode("latin-1").splitlines():
        line = raw.replace("\x1b_", "").replace("\x1b\\", "").strip()
        if who == "the card" and line.startswith("wolf: FAIL"):
            fail("the card says wolf: FAIL")
        m = LINE.match(line)
        if m:
            i = int(m.group(1))
            if i in entries:
                fail("%s shows screen %d twice" % (who, i))
            entries[i] = (int(m.group(2)), m.group(3), m.group(4))
    return entries


def listcheck(header, test, hostout, cardlog):
    chunk = names(header)
    want = None
    for line in read(test).decode("latin-1").splitlines():
        m = re.match(r"#\s*screens:\s*(.*)$", line)
        if m:
            w = m.group(1).split()
            if len(w) % 2:
                fail("%s's screens line is not pairs of a number and a label" % test)
            want = {int(w[k]): w[k + 1] for k in range(0, len(w), 2)}
    if not want:
        fail("%s names no screens (a '# screens: I LABEL ...' line)" % test)
    host, card = screens(hostout, "the host"), screens(cardlog, "the card")
    bad = 0
    for who, side in (("the host", host), ("the card", card)):
        if sorted(side) != sorted(want):
            print("screencheck: %s shows screens %s, the test names %s" % (who, sorted(side), sorted(want)))
            bad += 1
        for i, (c, _, _) in sorted(side.items()):
            if i in want and chunk.get(c) != want[i]:
                print("screencheck: %s's screen %d is %s, not %s" % (who, i, chunk.get(c, "chunk %d" % c), want[i]))
                bad += 1
    for i in sorted(set(host) | set(card)):
        if i not in card:
            print("screencheck: screen %d is missing from the card" % i)
            bad += 1
        elif i not in host:
            print("screencheck: screen %d is the card's only" % i)
            bad += 1
        elif host[i] != card[i]:
            print("screencheck: screen %d differs: the host's %s %s %s, the card's %s %s %s"
                  % ((i,) + host[i] + card[i]))
            bad += 1
    if len({e[1] for e in host.values()}) < 2:
        print("screencheck: every page's CRC is the same on the host: a compare of nothing")
        bad += 1
    if bad:
        fail("%d problems" % bad)
    print("screencheck: %d screens, the card's the host's: %s"
          % (len(host), ", ".join("%d %s" % (i, want[i]) for i in sorted(want))))


def ppm(path):
    d = read(path)
    parts = d.split(b"\n", 3)
    if len(parts) != 4 or parts[0] != b"P6" or parts[2] != b"255":
        fail("%s is not a P6 picture of 8 bits a channel" % path)
    w, h = map(int, parts[1].split())
    if (w, h) != (640, 480) or len(parts[3]) != w * h * 3:
        fail("%s is %dx%d, not the card's 640 x 480" % (path, w, h))
    return parts[3]


def shotcheck(name, shot, picture):
    d = read(shot)
    if len(d) != 64000 + 768:
        fail("%s is %d bytes, not 64,000 and 768" % (shot, len(d)))
    page, pal = d[:64000], d[64000:]
    rgb = [tuple((min(pal[3 * e + k], 63) * 15 + 31) // 63 for k in range(3)) for e in range(256)]
    px = ppm(picture)

    def at(x, y):
        o = 3 * (y * 640 + x)
        return tuple(v // 17 for v in px[o:o + 3])

    colours = {rgb[e] for e in page}
    if len(colours) < 8:
        fail("%s: the host's picture has %d colours: a compare of nothing" % (name, len(colours)))
    compared = differ = 0
    seen = []
    for y in range(200):
        for x in range(320):
            e = page[y * 320 + x]
            named = False
            for dy in (0, 1):
                for dx in (0, 1):
                    compared += 1
                    got = at(2 * x + dx, TOP + 2 * y + dy)
                    if got != rgb[e]:
                        differ += 1
                        if len(seen) < FIRST and not named:
                            seen.append("screencheck: %s (%d, %d): the host's %X%X%X (entry %d), the card's %X%X%X"
                                        % ((name, x, y) + rgb[e] + (e,) + got))
                            named = True
    bars = 0
    for y in list(range(TOP)) + list(range(TOP + 400, 480)):
        for x in range(640):
            compared += 1
            if at(x, y) != rgb[0]:
                bars += 1
                if len(seen) < FIRST:
                    seen.append("screencheck: %s's bars, screen (%d, %d): entry 0's %X%X%X, the card's %X%X%X"
                                % ((name, x, y) + rgb[0] + at(x, y)))
    for s in seen:
        print(s)
    print("screencheck: %s: %d screen pixels compared, %d of the picture's and %d of the bars' differ; %d colours"
          % (name, compared, differ, bars, len(colours)))
    if differ or bars:
        fail("%s: the card's screen is not the host's" % name)


def main(argv):
    if len(argv) == 6 and argv[1] == "list":
        listcheck(*argv[2:])
    elif len(argv) == 5 and argv[1] == "shot":
        shotcheck(*argv[2:])
    else:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        print(__doc__.strip().splitlines()[3].strip(), file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
