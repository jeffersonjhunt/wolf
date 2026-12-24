"""rndtest.py RNDTABLE.C REFERENCE.S: the port's US_RndT table (made by tools/mkrndtable.py from id's ID_US_A.ASM)
against the reference build's (reference/id_us_a.S's rndtable .byte lines), entry by entry. Exit 1 if they differ
or either is not 256 bytes. Standard library only."""
import re
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    c = open(sys.argv[1]).read()
    port = [int(v) for v in re.findall(r"\d+", c[c.index("{"):c.index("}")])]
    s = open(sys.argv[2], encoding="latin-1").read()
    body = s[s.index("rndtable:"):]
    ref = []
    for line in body.splitlines()[1:]:
        m = re.match(r"\s*\.byte\s+(.*?)(//.*)?$", line)
        if not m:
            break
        ref += [int(v) for v in m.group(1).split(",")]
    bad = [i for i in range(min(len(port), len(ref))) if port[i] != ref[i]]
    for i in bad[:10]:
        print("rndtest: rndtable[%d]: the reference's %d, the port's %d" % (i, ref[i], port[i]))
    print("rndtest: %d entries, the reference's %d; %d differ" % (len(port), len(ref), len(bad)))
    sys.exit(1 if bad or len(port) != 256 or len(ref) != 256 or len(set(port)) < 2 else 0)


if __name__ == "__main__":
    main()
