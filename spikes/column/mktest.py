"""mktest: writes the scaled column's oo2-test script: column.test, then pixel checks of the frame coltest.c leaves on
the screen.

    python3 -I mktest.py column.test OUT

The frame is coltest.c's scene 0 (its first seeded random scene), drawn by col_draw into the tile layer: 320 x 240
shown doubled, the view in rows 20-219. This makes the same scene and draws it with id's scaler (as col_ref does),
then picks pixels whose colour differs from all four neighbours', so a column a row or a pixel out fails. It
refuses to write a script whose samples are fewer than 16 colours.
"""
import sys

SEED = 2463534242
VW, VH, HMAX, TOPROW = 320, 200, 480, 20
EDGE = [2, 4, 6, 62, 64, 66, 126, 128, 130, 198, 200, 202, 204, 398, 400, 476, 478, 480,
        0, 1, 3, 63, 199, 201, 479, 481, 482, 512, 1000]
SAMPLES = 96


class Rnd:
    def __init__(self, seed):
        self.s = seed

    def __call__(self):
        s = self.s
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        self.s = s
        return s


def scene(rnd):
    hs, tcs = [], []
    for _ in range(VW):
        k = rnd() & 3
        if k == 0:
            h = EDGE[rnd() % len(EDGE)]
        elif k == 1:
            h = 2 + 2 * (rnd() % 100)
        elif k == 2:
            h = 2 + 2 * (rnd() % 240)
        else:
            h = rnd() % 1024
        hs.append(h)
        tcs.append(rnd() & 63)
    return hs, tcs


def norm(h):
    h &= ~1
    return min(max(h, 2), HMAX)


def texel(c, t):
    return 1 + (4 * t + 7 * c) % 255


def frame():
    hs, tcs = scene(Rnd(SEED))
    f = [[0] * VW for _ in range(VH)]
    for x in range(VW):
        h = norm(hs[x])
        top = int((VH - h) / 2)             # C's division: toward zero
        for src in range(64):
            start = ((src * h) >> 6) + top
            end = (((src + 1) * h) >> 6) + top
            for p in range(max(start, 0), min(end, VH)):
                f[p][x] = texel(tcs[x], src)
    return f


def colour(i):
    return "%X%X5" % (i >> 4, i & 15)


def main(argv):
    if len(argv) != 3:
        print("usage: mktest.py column.test OUT", file=sys.stderr)
        return 2
    f = frame()
    picked = []
    n = VW * VH
    for k in range(n):
        i = (k * 7919) % n                  # every pixel, in a scattered order
        x, y = i % VW, i // VW
        if not (0 < x < VW - 1 and 0 < y < VH - 1):
            continue
        c = f[y][x]
        if c in (f[y - 1][x], f[y + 1][x], f[y][x - 1], f[y][x + 1]):
            continue
        picked.append((x, y, c))
        if len(picked) == SAMPLES:
            break
    if len({c for _, _, c in picked}) < 16:
        raise SystemExit("mktest: the samples are fewer than 16 colours: the test would prove little")
    lines = open(argv[1]).read().rstrip("\n").split("\n")
    for m, (x, y, c) in enumerate(picked):
        d = m & 1
        lines.append("pixel %d %d %s" % (2 * x + d, 2 * (TOPROW + y) + d, colour(c)))
    lines += ["key enter", "wait column: done", "sleep 1000", "screen-shows SYSTEM:/>"]
    with open(argv[2], "w") as out:
        out.write("\n".join(lines) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
