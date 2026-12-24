"""sumcheck: the card's data sums against the host build's (W2, #11; the owner's decision 7).

    python3 -I tools/sumcheck.py HOST.txt TRANSCRIPT

HOST.txt is what the host build printed with -oosums. TRANSCRIPT is the card's COM1 as oo2-test wrote it, where
the program's lines are in ESC _ ... ESC \\ strings (src/oo2/oosay.c). Each side prints one "wolf: sum KIND N ..."
line for each VSWAP chunk (wall, sprite, sound), each map, each graphics chunk (pic), each audio chunk and the
settings, and then a "wolf: sums" line with the count of each kind (src/port/sums.c).

The two lists are compared entry by entry, keyed by kind and number. It fails (exit 1), naming each entry, on:
- an entry that differs;
- an entry missing from the card, one the card has and the host doesn't, or one that is there twice;
- a kind with no entries, or a "wolf: sums" line that is missing or doesn't match the entries counted;
- a kind with more than one entry whose CRCs, in the host's list, are all the same, because a compare like that
  would compare nothing in that kind.
It prints the count of each kind. Standard library only.
"""
import re
import sys

KINDS = ("wall", "sprite", "sound", "map", "pic", "audio", "settings")
CRC = re.compile(r"^[0-9a-f]{8}$")


def lines(path):
    """The lines in a file, with the card's ESC _ ... ESC \\ strings taken apart"""
    text = open(path, encoding="latin-1").read().replace("\r", "\n")
    text = text.replace("\x1b_", "\n").replace("\x1b\\", "\n")
    return [l.strip() for l in text.split("\n")]


def entries(path, name, problems):
    """{(kind, n): the rest of the line}, in order, and the counts line's fields"""
    got, counts = {}, None
    for l in lines(path):
        if l.startswith("wolf: sum "):
            f = l.split()[2:]
            if len(f) < 3 or f[0] not in KINDS or not f[1].isdigit():
                problems.append("%s: a sum line that isn't one: %r" % (name, l))
                continue
            key = (f[0], int(f[1]))
            if key in got:
                problems.append("%s: %s %d is there twice" % (name, key[0], key[1]))
                continue
            got[key] = f[2:]
        elif l.startswith("wolf: sums "):
            if counts is not None and counts != l.split()[2:]:
                problems.append("%s: two different 'wolf: sums' lines" % name)
            counts = l.split()[2:]
    if counts is None:
        problems.append("%s: no 'wolf: sums' line (%s)" % (name, path))
    else:
        said = dict(zip(counts[0::2], counts[1::2]))
        for k in KINDS:
            n = sum(1 for key in got if key[0] == k)
            if said.get(k) != str(n):
                problems.append("%s: its 'wolf: sums' line says %s %s, but it has %d" % (name, k, said.get(k), n))
    return got


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    problems = []
    host = entries(argv[1], "the host", problems)
    card = entries(argv[2], "the card", problems)
    for k in KINDS:
        if not any(key[0] == k for key in host):
            problems.append("the host has no %s entries" % k)
    crcs = {f for v in host.values() for f in v if CRC.match(f)}
    for k in KINDS:     # each kind on its own: one kind's sums all alike would compare nothing in that kind
        entries_k = [v for key, v in host.items() if key[0] == k]
        kcrcs = {f for v in entries_k for f in v if CRC.match(f)}
        if len(entries_k) > 1 and len(kcrcs) < 2:
            problems.append("the host's %s sums are all the same (%s): the compare would compare nothing there"
                            % (k, sorted(kcrcs)))
    differ = 0
    for key in sorted(set(host) | set(card), key=lambda key: (KINDS.index(key[0]), key[1])):
        h, c = host.get(key), card.get(key)
        if h == c:
            continue
        differ += 1
        if c is None:
            problems.append("%s %d: missing from the card (host: %s)" % (key[0], key[1], " ".join(h)))
        elif h is None:
            problems.append("%s %d: the card has it and the host doesn't (card: %s)" % (key[0], key[1], " ".join(c)))
        else:
            problems.append("%s %d differs: host %s, card %s" % (key[0], key[1], " ".join(h), " ".join(c)))
    counts = ", ".join("%s %d" % (k, sum(1 for key in host if key[0] == k)) for k in KINDS)
    if problems:
        for p in problems[:40]:
            print("sumcheck: " + p)
        if len(problems) > 40:
            print("sumcheck: ... and %d more" % (len(problems) - 40))
        print("sumcheck: FAIL: %d of %d entries differ (the host's: %s)" % (differ, len(set(host) | set(card)),
                                                                            counts))
        return 1
    print("sumcheck: the card's %d sums are the host's (%s; %d different CRCs)" % (len(host), counts, len(crcs)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
