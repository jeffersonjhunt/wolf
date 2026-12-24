"""partimes.py: LevelCompleted's par times in whole seconds give id's time bonus on every level (H1, #11).

    python3 -I test/host/partimes.py ORIG NEW

ORIG is WL_INTER.C as id released it (the tree reference/REF names), with its par times in float minutes; NEW is
the port's, in seconds, for oocc, which has no float. For each level, in both id's table and SPEAR's, the test
checks that the two tables give the same par string, and that for every TimeCount from 0 to 10 s past the par
LevelCompleted's sum gives the same time left, so the same bonus (timeleft * PAR_AMOUNT):

    id's:    if (TimeCount < time*4200) timeleft = (time*4200)/70 - sec;     time a float, in minutes
    port's:  if (TimeCount < time*70L)  timeleft = time - sec;               time an int, in seconds

with sec = TimeCount/70, at most 99 minutes. id's float sums are taken in single precision, as Borland's are at
the least, and TimeCount is turned to float for the compare, as C's arithmetic conversions do. Fails if either
table can't be read, or if they differ in length. Standard library only.
"""
import re
import struct
import sys

ENTRY = re.compile(r'\{\s*([0-9.]+)\s*,\s*"([^"]*)"\s*\}')


def table(path):
    """[(time, timestr)] of LevelCompleted's parTimes, both #ifndef SPEAR's and #else's, in order"""
    s = open(path, encoding="latin-1").read()
    a = s.index("times parTimes[]=")
    b = s.index("};", a)
    return [(m.group(1), m.group(2)) for m in ENTRY.finditer(s[a:b])]


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def ids(t, minutes):
    """id's time left, in float"""
    par = f32(f32(minutes) * 4200)
    sec = min(t // 70, 99 * 60)
    if f32(t) < par:
        return int(f32(f32(par / 70) - sec))
    return 0


def ports(t, seconds):
    sec = min(t // 70, 99 * 60)
    return seconds - sec if t < seconds * 70 else 0


def main(argv):
    if len(argv) != 3:
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    orig, new = table(argv[1]), table(argv[2])
    if not orig or len(orig) != len(new):
        print("partimes: id's table has %d entries, the port's %d" % (len(orig), len(new)))
        return 1
    bad = 0
    for i, ((m, ms), (s, ss)) in enumerate(zip(orig, new)):
        if ms != ss or "." in s:
            print("partimes: entry %d: id's {%s, \"%s\"}, the port's {%s, \"%s\"}" % (i, m, ms, s, ss))
            bad += 1
            continue
        for t in range(0, int(s) * 70 + 700):
            if ids(t, float(m)) != ports(t, int(s)):
                print("partimes: entry %d (%s): at TimeCount %d id's time left is %d, the port's %d"
                      % (i, ms, t, ids(t, float(m)), ports(t, int(s))))
                bad += 1
                break
    print("partimes: %d levels' par times, %d differ" % (len(orig), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
