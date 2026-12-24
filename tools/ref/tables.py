"""tables.py: read the reference build's TABLES.BIN (reference/oo2ref_tables.c).

    python3 -I tools/ref/tables.py check TABLES.BIN    is it whole, at the demos' view size, and not all one value?
    python3 -I tools/ref/tables.py dump TABLES.BIN     every record, one line an entry: "name index value"
    python3 -I tools/ref/tables.py compare REF NEW     both pass check, and NEW's every entry is REF's

The port's host build checks its own tables against the dump entry by entry (docs/w1-host-plan.md). Values are
printed as the C types hold them: the 16-bit ones signed, the 32-bit ones signed (sintable's sign bit is id's: a
negative sine is its magnitude with bit 31 set, so it prints as a large negative number).
"""
import struct
import sys

MAGIC = b"WOLFTABS"
VERSION = 1
# The records, in the order oo2ref_tables.c writes them: name, size of an entry, entries (None: viewwidth's).
RECORDS = [
    ("viewsize", 2, 1), ("viewwidth", 2, 1), ("viewheight", 2, 1), ("centerx", 2, 1), ("shootdelta", 2, 1),
    ("focallength", 4, 1), ("scale", 4, 1), ("heightnumerator", 4, 1), ("minheightdiv", 2, 1),
    ("maxslope", 4, 1), ("mindist", 4, 1), ("pixelangle", 2, None), ("finetangent", 4, 900),
    ("sintable", 4, 451),
]
VIEWSIZE = 15   # the demos' view size, from the owner's CONFIG.WL6 (spikes/golden/README.md, question 2)


def read(path):
    """The records of a TABLES.BIN, as {name: [values]}, in file order; raises ValueError if it is malformed."""
    b = open(path, "rb").read()
    if b[:8] != MAGIC:
        raise ValueError("not a TABLES.BIN: no WOLFTABS mark")
    version, n = struct.unpack_from("<HH", b, 8)
    if version != VERSION:
        raise ValueError("version %d, not %d" % (version, VERSION))
    p = 12
    out = {}
    for _ in range(n):
        if p + 20 > len(b):
            raise ValueError("cut short in a record's head at byte %d" % p)
        name = b[p:p + 16].rstrip(b"\0").decode("ascii")
        size, count = struct.unpack_from("<HH", b, p + 16)
        p += 20
        if size not in (2, 4) or p + size * count > len(b):
            raise ValueError("%s: %d entries of %d bytes don't fit" % (name, count, size))
        out[name] = list(struct.unpack_from("<%d%s" % (count, "h" if size == 2 else "i"), b, p))
        p += size * count
    if p != len(b):
        raise ValueError("%d bytes after the last record" % (len(b) - p))
    return out


def check(path):
    t = read(path)
    names = [r[0] for r in RECORDS]
    if list(t) != names:
        raise ValueError("records %s, not %s" % (list(t), names))
    if t["viewsize"] != [VIEWSIZE]:
        raise ValueError("view size %s, not the demos' %d" % (t["viewsize"], VIEWSIZE))
    width = t["viewwidth"][0]
    if width != VIEWSIZE * 16:
        raise ValueError("view width %d, not %d" % (width, VIEWSIZE * 16))
    for name, size, count in RECORDS:
        want = width if count is None else count
        if len(t[name]) != want:
            raise ValueError("%s: %d entries, not %d" % (name, len(t[name]), want))
        # A table that holds one value throughout is a table never filled: it would compare nothing.
        if want > 1 and len(set(t[name])) < want // 4:
            raise ValueError("%s: only %d distinct values in %d entries" % (name, len(set(t[name])), want))
    return t


def compare(ref, new):
    """The entries where new differs from ref, as lines; both must pass check."""
    a, b = check(ref), check(new)
    out = []
    for name in a:
        for i, (x, y) in enumerate(zip(a[name], b[name])):
            if x != y:
                out.append("%s[%d]: the reference's %d, this %d" % (name, i, x, y))
    return out, sum(len(v) for v in a.values())


def main(argv):
    if len(argv) == 4 and argv[1] == "compare":
        try:
            diffs, n = compare(argv[2], argv[3])
        except (OSError, ValueError) as e:
            sys.exit("tables: %s" % e)
        for d in diffs[:20]:
            print("tables: " + d)
        print("tables: %d entries compared, %d differ" % (n, len(diffs)))
        sys.exit(1 if diffs else 0)
    if len(argv) != 3 or argv[1] not in ("check", "dump"):
        sys.exit(__doc__)
    try:
        t = check(argv[2]) if argv[1] == "check" else read(argv[2])
    except (OSError, ValueError) as e:
        sys.exit("tables: %s: %s" % (argv[2], e))
    if argv[1] == "dump":
        for name, values in t.items():
            for i, v in enumerate(values):
                print(name, i, v)
    else:
        print("tables: %s: %d records, view %dx%d, %d entries in all" % (
            argv[2], len(t), t["viewwidth"][0], t["viewheight"][0], sum(len(v) for v in t.values())))


if __name__ == "__main__":
    main(sys.argv)
