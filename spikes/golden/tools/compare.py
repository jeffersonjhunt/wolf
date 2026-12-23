"""compare.py A.ppm B.ppm: do two screenshots (320x200 PPM) match? Compares a grid of sampled pixels (every 7th
column and 5th row) and fails if any differs, or if the samples compare nothing: fewer than 8 distinct colours
among them in A.

The whole screen is sampled: the 3D view (with the "Demo" banner both programs draw over it) and the status bar
(floor, score, lives, face, health, ammo, keys, weapon).

    python3 -I compare.py build/golden/orig/frames/demo0.ppm build/golden/ref1/frames/demo0.ppm
"""
import sys

MIN_COLOURS = 8


def load(path):
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    if parts[0] != b"P6" or parts[1] != b"320 200" or parts[2] != b"255":
        sys.exit("compare: %s is not a 320x200 P6 PPM" % path)
    return parts[3]


def main(a_path, b_path):
    a, b = load(a_path), load(b_path)
    points = [(x, y) for y in range(2, 200, 5) for x in range(3, 320, 7)]
    colours = set()
    bad = []
    for x, y in points:
        i = (y * 320 + x) * 3
        colours.add(a[i:i + 3])
        if a[i:i + 3] != b[i:i + 3]:
            bad.append((x, y, a[i:i + 3].hex(), b[i:i + 3].hex()))
    print("%s vs %s: %d points, %d colours, %d differ" % (a_path, b_path, len(points), len(colours), len(bad)))
    for x, y, ca, cb in bad[:10]:
        print("  (%d,%d): %s vs %s" % (x, y, ca, cb))
    if len(colours) < MIN_COLOURS:
        print("compare: the sampled points have only %d colours: they compare nothing" % len(colours))
        return 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2]))
