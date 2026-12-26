"""screencheck: the card's screens against the host build's, and the host's against id's (W5, issue 14; the owner's
decision 9 on its plan, review V1).

    python3 -I tools/screencheck.py list GFXV_WL6.H TEST HOSTOUT CARDLOG
    python3 -I tools/screencheck.py shot NAME HOST/SHOTi.BIN CARD.ppm
    python3 -I tools/screencheck.py ref NAME HOSTOUT HOSTDIR REFDIR

Both builds print a line for each screen they show under -ooscreens N (src/port/id_vl.c):

    wolf: screen I CHUNK PAGE PALETTE

I from 0 (0 the sign-on, CHUNK 0, SIGNON to a test's list), CHUNK the last picture chunk drawn before it, PAGE a
CRC-32 of the page shown (64,000 palette indexes) and PALETTE one of id's palette as set (768 bytes).

list compares the host's lines (HOSTOUT, its output) with the card's (CARDLOG, oo2-test's transcript), entry by
entry, keyed by I, as tools/sumcheck.py does. It fails on an entry that differs, is missing from the card, is
extra, or appears twice on either side; on a card that says "wolf: FAIL"; on a screen whose chunk is not the label
TEST's "# screens:" line gives it (by its name in GFXV_WL6.H: "screen 3 is CREDITSPIC, not TITLEPIC"), on either
side, or a count of screens other than that line's; and, with more than one screen, if every page's CRC is the
same (a compare of nothing; one screen alone is held to something by its shot's colours).
The sums compare the indexes themselves, which covers what a picture can't: two of id's entries that round to one
12-bit colour.

shot compares one screen in every pixel: the host's SHOTi.BIN (the page shown, then id's 6-bit palette as set),
through the card's rounding to 12 bits, (v * 15 + 31) / 63, against the card's screen as oo2-test kept it (a
640 x 480 PPM, each channel the card's 4 bits times 17). Each of the 64,000 pixels is checked at all four of its
screen pixels (the layer doubles it), at screen rows 40 to 439 (the page centred), so the picture's place, pitch,
doubling and palette are all checked; and the 40 rows above and below must be entry 0's colour. It names the first
differences, and prints the figures: pixels compared, how many differ, the colours seen. It fails as a compare of
nothing when the host's picture has fewer than 8 colours, and when the card's picture is not 640 x 480.

ref compares the host's screens with the reference's, id's own VGA code in DOSBox-X (make refshots:
reference/oo2ref_shots.c), which keeps every screen it shows as REFDIR/SHOTi.BIN, the page the CRTC shows read back
from the VGA's planes, then the DAC's palette. The host's run (HOSTOUT, its output) must have kept every screen too
(HOSTDIR/SHOTi.BIN, -ooshot 0 to N). For each screen: the host's page and palette CRCs must be its own SHOTi.BIN's,
and the reference's (by CRC, every screen); and the two files must be the same in every one of the 64,000 pixels
and the 768 bytes of the palette, the first differences named by place and entry. It fails on a screen one side
has and the other doesn't, on a reference picture of fewer than 8 colours or every page the same (a compare of
nothing). One part is left out, and only on the sign-on, screen 0: the lights id's IntroScreen (WL_MENU.C) draws
on it from the machine it runs on, its main memory, EMS, XMS, mouse, joysticks and sound cards (LIGHTS, below), which
DOSBox-X's machine and the OO-2 don't share (the owner's decision on issue 14). Every other pixel of the sign-on,
FinishSignon's bar in the colour peekb read included, must be id's. list and shot hold the card's sign-on to the
host's in every pixel, lights and all.

Standard library only. The shots and the screens are made from the game data: they stay in build/.
"""
import os
import zlib
import re
import sys

LINE = re.compile(r"^wolf: screen (\d+) (\d+) ([0-9a-f]{8}) ([0-9a-f]{8})\s*$")
FIRST = 8            # the differences named


def lights():
    """IntroScreen's lights on the sign-on (WL_MENU.C, not SPEAR), each of its VWB_Bar calls as (x, y, w, h): the
    main memory, EMS and XMS columns, ten bars each, then the boxes for the mouse, the joysticks, the AdLib, the
    Sound Blaster and the Sound Source. The page's offsets they cover; every other offset is compared. (Issue 56,
    for later: a sign-on lit from what the OO-2 has.)"""
    bars = [(x, 163 - 8 * i, 6, 5) for x in (49, 89, 129) for i in range(10)]
    bars += [(164, y, 12, 2) for y in (82, 105, 128, 151, 174)]
    return bars, {(y + v) * 320 + x + u for x, y, w, h in bars for v in range(h) for u in range(w)}


LIGHTS, LIGHTED = lights()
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
    out.setdefault(0, "SIGNON")     # screen 0, the sign-on, drawn from no chunk (src/port/id_vl.c)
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
    if len(host) > 1 and len({e[1] for e in host.values()}) < 2:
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


def refcheck(name, hostout, hostdir, refdir):
    host = screens(hostout, "the host")
    ref = {}
    i = 0
    while os.path.exists(os.path.join(refdir, "SHOT%d.BIN" % i)):
        ref[i] = read(os.path.join(refdir, "SHOT%d.BIN" % i))
        i += 1
    if not host:
        fail("%s: the host shows no screens" % name)
    bad = 0
    for i in sorted(set(host) | set(ref)):
        if i not in ref:
            print("screencheck: %s: screen %d is the host's only: the reference ended before it" % (name, i))
            bad += 1
            continue
        if i not in host:
            print("screencheck: %s: screen %d is the reference's only" % (name, i))
            bad += 1
            continue
        r = ref[i]
        if len(r) != 64000 + 768:
            fail("%s: the reference's SHOT%d.BIN is %d bytes, not 64,000 and 768" % (name, i, len(r)))
        if len({e for e in r[:64000]}) < 8:
            fail("%s: the reference's screen %d has fewer than 8 colours: a compare of nothing" % (name, i))
        h = read(os.path.join(hostdir, "SHOT%d.BIN" % i))
        if len(h) != 64000 + 768:
            fail("%s: the host's SHOT%d.BIN is %d bytes, not 64,000 and 768" % (name, i, len(h)))
        chunk, page, pal = host[i]
        crcs = ("%08x" % zlib.crc32(h[:64000]), "%08x" % zlib.crc32(h[64000:]))
        if crcs != (page, pal):
            fail("%s: the host's screen %d line says %s %s, its SHOT%d.BIN is %s %s" % ((name, i, page, pal, i) + crcs))
        refcrcs = ("%08x" % zlib.crc32(r[:64000]), "%08x" % zlib.crc32(r[64000:]))
        skip = LIGHTED if i == 0 else set()
        lit = sum(1 for o in skip if h[o] != r[o])
        if skip:
            print("screencheck: %s: screen 0, the sign-on: IntroScreen's %d lights (%d pixels) left out, %d of them "
                  "differing" % (name, len(LIGHTS), len(skip), lit))
        if refcrcs != crcs and not skip:
            print("screencheck: %s: screen %d (chunk %d) differs: the host's page and palette %s %s, the reference's "
                  "%s %s" % ((name, i, chunk) + crcs + refcrcs))
            bad += 1
        seen = 0
        pixels = 0
        for o in range(64000):
            if h[o] != r[o] and o not in skip:
                pixels += 1
                if seen < FIRST:
                    print("screencheck: %s: screen %d (%d, %d): the host's entry %d, the reference's %d"
                          % (name, i, o % 320, o // 320, h[o], r[o]))
                    seen += 1
        entries = sorted({k // 3 for k in range(768) if h[64000 + k] != r[64000 + k]})
        for e in entries[:FIRST]:
            print("screencheck: %s: screen %d palette entry %d: the host's %d %d %d, the reference's %d %d %d"
                  % ((name, i, e) + tuple(h[64000 + 3 * e:64003 + 3 * e]) + tuple(r[64000 + 3 * e:64003 + 3 * e])))
        if pixels or entries:
            print("screencheck: %s: screen %d: %d of %d pixels and %d of 256 palette entries differ"
                  % (name, i, pixels, 64000 - len(skip), len(entries)))
            bad += 1
    if len(host) > 1 and len({e[1] for e in host.values()}) < 2:
        print("screencheck: %s: every page's CRC is the same on the host: a compare of nothing" % name)
        bad += 1
    if bad:
        fail("%s: %d problems: the host's screens are not id's" % (name, bad))
    print("screencheck: %s: %d screens, the host's the reference's in every pixel compared and palette entry: %s"
          % (name, len(host), ", ".join("%d %s" % (i, host[i][1]) for i in sorted(host))))


def main(argv):
    if len(argv) == 6 and argv[1] == "list":
        listcheck(*argv[2:])
    elif len(argv) == 5 and argv[1] == "shot":
        shotcheck(*argv[2:])
    elif len(argv) == 6 and argv[1] == "ref":
        refcheck(*argv[2:])
    else:
        for line in __doc__.strip().splitlines()[3:6]:
            print(line.strip(), file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
