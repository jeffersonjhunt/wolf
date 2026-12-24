"""levelcheck: the card's level state against the host build's (W3, #12; the owner's decisions on its plan).

    python3 -I tools/levelcheck.py HOST.txt TRANSCRIPT

HOST.txt is what the host build printed with -oolevel. TRANSCRIPT is the card's COM1 as oo2-test wrote it, where
the program's lines are in ESC _ ... ESC \\ strings (src/oo2/oosay.c). Each side prints (src/port/level.c):

    wolf: level MAP PHASE PIECE N BYTES CRC         one line for each piece of the level's state
    wolf: level 0 PHASE actor|static|door I ... CRC   on E1M1, one line for each record as well
    wolf: level MAP PHASE unknown N                 after the pieces: N pointers written as 0xfffe
    wolf: levels maps M lines N all CRC             at the end

The entries are keyed by map, phase, piece and record, and compared one by one. It fails (exit 1), naming each
entry, on:
- an entry that differs;
- an entry missing from the card, one the card has and the host doesn't, or one that is there twice;
- a "wolf: levels" line that is missing, or doesn't match the maps and lines counted;
- an "unknown" count other than 0, on either side: a pointer that was none of the things it should be (a state
  not in id's table, an actor outside objlist), written as 0xfffe, which both builds could write alike; or a map
  and phase with pieces and no "unknown" line;
- a host with no E1M1 entries at load and at the tic, no per-record lines for E1M1, or a piece missing from a
  phase it prints;
- E1M1's tic lines the same as its load lines in actors, gamestate, globals or spotvis, or no actor whose state or
  ticcount (its record line's "state S tics T") differs between the two: the tic changed nothing, or no actor
  thought (the clock, spotvis and the view's fields change by the cast alone);
- a kind of record (actor, static, door) whose CRCs, in the host's list, are all the same, and, where the host has
  the maps after E1M1 (-oolevel all), a piece whose CRCs at load are the same on every one of maps 1 to 59,
  because a compare like that would compare nothing there. E1M1 is left out of that: its own load and tic would
  make two values of a piece that is the same on all the rest. Three pieces are left out too, being the same on
  maps 1 to 59 by what the loop does: spotvis and pages are what E1M1's tic left (only the cast marks spotvis and
  asks for wall pages, and the loop runs no cast), and grcached is the one chunk id's start-up left (no level load
  caches a graphics chunk). Each is still compared, entry by entry.
It prints the count of each kind. Standard library only.
"""
import re
import sys

PIECES = ("golden", "planes", "tilemap", "actorat", "spotvis", "actors", "statics", "doors", "areas", "gamestate",
          "globals", "grcached", "audiocached", "pages")
RECORDS = ("actor", "static", "door")
TICMUST = ("actors", "gamestate", "globals", "spotvis")     # what a tic with the actors and the cast must change
SAMEOK = ("grcached", "spotvis", "pages")    # the same on maps 1-59 by what the loop does (above)
CRC = re.compile(r"^[0-9a-f]{8}$")


def lines(path):
    """The lines in a file, with the card's ESC _ ... ESC \\ strings taken apart"""
    text = open(path, encoding="latin-1").read().replace("\r", "\n")
    text = text.replace("\x1b_", "\n").replace("\x1b\\", "\n")
    return [l.strip() for l in text.split("\n")]


def entries(path, name, problems):
    """{(map, phase, what, record or -1): the rest of the line}, and the 'wolf: levels' line's fields"""
    got, total, nlines = {}, None, 0
    for l in lines(path):
        if l.startswith("wolf: level "):
            f = l.split()[2:]
            ok = len(f) >= 4 and f[0].isdigit() and f[1] in ("load", "tic")
            if ok and f[2] == "unknown" and len(f) == 4 and f[3].isdigit():
                key = (int(f[0]), f[1], f[2], -1)
                nlines += 1
                if key in got:
                    problems.append("%s: %s is there twice" % (name, show(key)))
                elif f[3] != "0":
                    problems.append("%s: map %s %s: %s pointers are none of the things they should be (written "
                                    "as 0xfffe)" % (name, f[0], f[1], f[3]))
                got[key] = f[3:]
                continue
            ok = ok and CRC.match(f[-1])
            if ok and f[2] in PIECES:
                key = (int(f[0]), f[1], f[2], -1)
                ok = len(f) == 6
            elif ok and f[2] in RECORDS and f[3].isdigit():
                key = (int(f[0]), f[1], f[2], int(f[3]))
            else:
                ok = False
            if not ok:
                problems.append("%s: a level line that isn't one: %r" % (name, l))
                continue
            nlines += 1
            if key in got:
                problems.append("%s: %s is there twice" % (name, show(key)))
                continue
            got[key] = f[3:] if key[3] < 0 else f[4:]
        elif l.startswith("wolf: levels "):
            if total is not None and total != l.split()[2:]:
                problems.append("%s: two different 'wolf: levels' lines" % name)
            total = l.split()[2:]
    if total is None:
        problems.append("%s: no 'wolf: levels' line (%s)" % (name, path))
    else:
        said = dict(zip(total[0::2], total[1::2]))
        maps = len({k[0] for k in got if k[1] == "load" and k[3] < 0})
        for mp in sorted({k[:2] for k in got if k[2] in PIECES}):
            if mp + ("unknown", -1) not in got:
                problems.append("%s: map %d %s has no 'unknown' line" % (name, mp[0], mp[1]))
        if said.get("maps") != str(maps) or said.get("lines") != str(nlines):
            problems.append("%s: its 'wolf: levels' line says maps %s lines %s, but it has %d and %d"
                            % (name, said.get("maps"), said.get("lines"), maps, nlines))
    return got


def show(key):
    m, phase, what, i = key
    return "map %d %s %s" % (m, phase, what) + ("" if i < 0 else " %d" % i)


def order(key):
    m, phase, what, i = key
    return (m, phase != "load", what in RECORDS, (PIECES + ("unknown",)).index(what) if what not in RECORDS
            else RECORDS.index(what), i)


def guards(host, problems):
    """What makes the compare compare something"""
    for phase in ("load", "tic"):
        for p in PIECES:
            if (p != "golden" or phase == "load") and (0, phase, p, -1) not in host:
                problems.append("the host has no E1M1 %s %s line" % (phase, p))
        for r in RECORDS:
            if not any(k[:3] == (0, phase, r) for k in host):
                problems.append("the host has no E1M1 %s %s lines" % (phase, r))
    same = [p for p in TICMUST if (0, "load", p, -1) in host and host.get((0, "load", p, -1)) ==
            host.get((0, "tic", p, -1))]
    if same:
        problems.append("the tic changed nothing: E1M1's tic lines are its load lines in %s" % ", ".join(same))
    thought = 0
    for k, v in host.items():
        if k[:3] == (0, "load", "actor") and (0, "tic", "actor", k[3]) in host:
            w = host[(0, "tic", "actor", k[3])]
            if "tics" not in v or "tics" not in w:
                problems.append("the host's E1M1 actor %d has no 'state S tics T'" % k[3])
                break
            if v[v.index("state"):-1] != w[w.index("state"):-1]:
                thought += 1
    if not thought:
        problems.append("no actor thought in the tic: no E1M1 actor's state or ticcount differs between load and tic")
    for r in RECORDS:
        crcs = {v[-1] for k, v in host.items() if k[2] == r}
        if len([k for k in host if k[2] == r]) > 1 and len(crcs) < 2:
            problems.append("the host's %s records are all the same (%s): the compare would compare nothing there"
                            % (r, sorted(crcs)))
    later = {k[0] for k in host if k[1] == "load" and k[3] < 0 and k[0] != 0}
    if len(later) > 1:
        for p in PIECES:
            if p in SAMEOK:
                continue
            crcs = {v[-1] for k, v in host.items() if k[2] == p and k[1] == "load" and k[0] != 0}
            if len(crcs) < 2:
                problems.append("the host's %s lines are the same on every one of maps 1 to 59 (%s): the compare "
                                "would compare nothing there" % (p, sorted(crcs)))


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    problems = []
    host = entries(argv[1], "the host", problems)
    card = entries(argv[2], "the card", problems)
    guards(host, problems)
    differ = 0
    for key in sorted(set(host) | set(card), key=order):
        h, c = host.get(key), card.get(key)
        if h == c:
            continue
        differ += 1
        if c is None:
            problems.append("%s: missing from the card (host: %s)" % (show(key), " ".join(h)))
        elif h is None:
            problems.append("%s: the card has it and the host doesn't (card: %s)" % (show(key), " ".join(c)))
        else:
            problems.append("%s differs: host %s, card %s" % (show(key), " ".join(h), " ".join(c)))
    maps = len({k[0] for k in host if k[3] < 0})
    n = lambda f: sum(1 for k in host if f(k))
    counts = "%d maps, %d load and %d tic pieces, %d actor, %d static and %d door records" % (
        maps, n(lambda k: k[1] == "load" and k[2] in PIECES), n(lambda k: k[1] == "tic" and k[2] in PIECES),
        n(lambda k: k[2] == "actor"), n(lambda k: k[2] == "static"), n(lambda k: k[2] == "door"))
    if problems:
        for p in problems[:40]:
            print("levelcheck: " + p)
        if len(problems) > 40:
            print("levelcheck: ... and %d more" % (len(problems) - 40))
        print("levelcheck: FAIL: %d of %d entries differ (the host's: %s)" % (differ, len(set(host) | set(card)),
                                                                              counts))
        return 1
    print("levelcheck: the card's %d level entries are the host's (%s)" % (len(host), counts))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
