"""mkrndtable.py ID_US_A.ASM OUT.c: US_RndT's table, taken from id's assembly (its "rndtable db" lines), as C for
the port (src/port/us_rnd.c). Exits 1 unless it finds exactly 256 bytes, each 0-255. Standard library only."""
import re
import sys


def table(path):
    text = open(path, encoding="latin-1").read()
    m = re.search(r"^rndtable\s+db(.*?)^\s*PUBLIC\s+rndtable", text, re.S | re.M | re.I)
    if not m:
        sys.exit("mkrndtable: no rndtable in %s" % path)
    body = re.sub(r";[^\n]*", "", m.group(1))
    body = re.sub(r"\bdb\b", ",", body, flags=re.I)
    vals = [int(v) for v in re.findall(r"\d+", body)]
    if len(vals) != 256 or any(v > 255 for v in vals):
        sys.exit("mkrndtable: %s's rndtable has %d entries, not 256 bytes" % (path, len(vals)))
    return vals


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    vals = table(sys.argv[1])
    out = ["/* Made by tools/mkrndtable.py from id's ID_US_A.ASM: do not edit. */",
           "const unsigned char oo2_rndtable[256] = {"]
    for i in range(0, 256, 16):
        out.append("\t" + ", ".join("%3d" % v for v in vals[i:i + 16]) + ",")
    out.append("};")
    with open(sys.argv[2], "w") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
