"""cardcheck: the card's ready line against the host build's (W2, #11).

    python3 -I tools/cardcheck.py HOST.txt TRANSCRIPT

HOST.txt is what the host build printed with -ooready; TRANSCRIPT is the card's COM1, as oo2-test wrote it, where the
program's lines are in ESC _ ... ESC \\ strings (src/oo2/oosay.c). Each holds one "wolf: ready ..." line, which
OO2_Ready (src/port/ready.c) prints once id's start-up is done: what ReadConfig read, the page file's header, the
view and a CRC of the tables. It fails (exit 1) if either has no such line, or more than one, or the two differ,
and names the fields that differ. A line of fewer than ten fields fails too: a ready line that says nothing
compares nothing. Standard library only.
"""
import sys

PREFIX = "wolf: ready "


def ready(path):
    """The ready lines in a file, each without its line end"""
    text = open(path, encoding="latin-1").read().replace("\r", "\n")
    text = text.replace("\x1b_", "\n").replace("\x1b\\", "\n")	# the card's lines come in ESC _ ... ESC \
    return [l.strip() for l in text.split("\n") if l.startswith(PREFIX)]


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    host, card = ready(argv[1]), ready(argv[2])
    for name, lines, path in (("the host", host, argv[1]), ("the card", card, argv[2])):
        if len(lines) != 1:
            print("cardcheck: %s printed %d ready lines, not 1 (%s)" % (name, len(lines), path))
            return 1
    h, c = host[0].split(), card[0].split()
    if len(h) < 10:
        print("cardcheck: the host's ready line has %d fields: it compares nothing" % len(h))
        return 1
    if h != c:
        print("cardcheck: the card's ready line differs from the host's")
        print("  host: " + host[0])
        print("  card: " + card[0])
        for i in range(max(len(h), len(c))):
            hw = h[i] if i < len(h) else "(none)"
            cw = c[i] if i < len(c) else "(none)"
            if hw != cw:
                print("  field %d: host %s, card %s (after '%s')" % (i, hw, cw, h[i - 1] if 0 < i <= len(h) else ""))
        return 1
    print("cardcheck: the card's ready line is the host's: %s" % card[0])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
