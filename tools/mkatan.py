"""mkatan.py OUT.c [NEAR.TXT]: the table for the port's integer atan2 (src/port/atan2.c), and the proof that it gives id's answer.

id aims with floating point (T_Launch, T_SchabbThrow, T_GiftThrow, T_FakeFire, A_StartDeathCam, Died):

    float angle = atan2 (dy,dx);  if (angle<0) angle = M_PI*2+angle;  iangle = angle/(M_PI*2)*ANGLES;

for deltas of map positions, |dx|,|dy| < 64 tiles = 2**22. oocc has no floating point, so the port does it in
integers. The answer is a step function of the direction (dx,dy): it moves up by one at 360 directions round the
circle, its thresholds. This tool finds each threshold exactly, by modelling id's expression (Python's float is
the same IEEE double as the reference's soft-float; float32 rounding is struct's), as the midpoint M between the
two float32 values where the answer changes: atan2's result rounds to the higher one at or above M.

Then, in each quadrant, it finds the two directions inside the box nearest M on either side (Farey neighbours of
the threshold's slope, with high-precision trigonometry) and puts the threshold's separator between them, at
their mediant, which no direction inside the box can lie on. The routine counts the separators a direction has
passed, with exact integer cross products, so it answers as the true angle does at every input in the box.

That is id's answer wherever atan2 itself is right, and this tool checks how far it can be wrong: it reports the
smallest distance, in units in the last place of a double, between a direction in the box and a threshold, and
fails if any is within MARGIN ulps (then an atan2 faithful to 1 ulp might put it on either side). Those within
NEAR ulps are listed: they are the inputs to check against the reference's own atan2 (newlib's). It also checks the host's own atan2, through id's expression, on both neighbours of every
threshold. With NEAR.TXT, those neighbours are also written there, "dx dy" a line, for the reference's own atan2 to be
tried on (make atanref). Exit 1 on any failure. Standard library only.
"""
import decimal
import math
import struct
import sys
from decimal import Decimal as D
from fractions import Fraction as F

N = (1 << 22) - 1           # the largest |dx| or |dy| a level can give
ANGLES = 360
MARGIN = 1                  # ulps of a double: a faithful atan2 is wrong by less than 1
NEAR = 4                    # directions nearer than this are listed, for checking against the reference's
decimal.getcontext().prec = 90


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def ideal(a):
    """id's expression, after atan2 has returned the double a"""
    fa = f32(a)
    if fa < 0:
        fa = f32(math.pi * 2 + fa)
    return int(fa / (math.pi * 2) * ANGLES)


def fbits(x):
    return struct.unpack("<i", struct.pack("<f", x))[0]


def fval(b):
    return struct.unpack("<f", struct.pack("<i", b))[0]


def fnext(x):
    """the next float32 up"""
    b = fbits(x)
    if x == 0:
        return fval(1)
    return fval(b + 1) if x > 0 else fval(b - 1)


def thresholds():
    """(v0, [(M, value)]): v0 is the answer for the direction in the box nearest -pi (above it); at and above each
    M (a double, the midpoint of two floats) atan2's answer gives value. In order of the angle, -pi up to pi.

    id's answer is a step function of atan2's float, in two monotone pieces: (-pi,0) gives 180-359 and [0,pi]
    0-180. Each piece is searched on its own. Below the nearest direction to -pi nothing can be reached."""
    def key(x):
        b = fbits(x)
        return b if b >= 0 else -(b & 0x7fffffff)

    def unkey(k):
        return fval(k) if k >= 0 else fval(-k | -0x80000000)

    out = []
    pieces = [(key(f32(math.atan2(-1, -N))), key(-fval(1))), (key(0.0), key(f32(math.pi)))]
    for klo, khi in pieces:
        k = klo
        while ideal(unkey(khi)) != ideal(unkey(k)):
            v = ideal(unkey(k))
            a, b = k, khi                      # ideal(a) == v, ideal(b) != v
            while b - a > 1:
                m = (a + b) // 2
                if ideal(unkey(m)) == v:
                    a = m
                else:
                    b = m
            mid = (F(unkey(a)) + F(unkey(b))) / 2
            out.append((mid, ideal(unkey(b))))
            k = b
    return ideal(unkey(pieces[0][0])), out


def pi90():
    """pi to 90 digits (Machin)"""
    def arctan_inv(n):
        x = D(1) / n
        s, t, k, n2 = x, x, 1, D(n * n)
        while True:
            t = -t / n2
            k += 2
            d = t / k
            if d == 0 or abs(d) < D(10) ** -95:
                return s
            s += d
    return 4 * (4 * arctan_inv(5) - arctan_inv(239))


def sincos(x):
    s, c, t, k = D(0), D(0), D(1), 0
    while True:
        if k % 2 == 0:
            c += t if k % 4 == 0 else -t
        else:
            s += t if k % 4 == 1 else -t
        k += 1
        t = t * x / k
        if abs(t) < D(10) ** -95:
            return s, c


def neighbours(x, n):
    """the fractions p/q, q <= n, just below and just above x (0 <= x <= 1, x no such fraction)"""
    a, b, c, d = 0, 1, 1, 1
    while True:
        p, q = a + c, b + d
        if q > n:
            return (a, b), (c, d)
        if F(p, q) < x:
            # as many steps toward c/d as stay below x and inside the box
            k = (x * b - a) / (c - x * d)
            k = min(math.ceil(k) - 1, (n - b) // d)
            a, b = a + k * c, b + k * d
        elif F(p, q) > x:
            k = (c - x * d) / (x * b - a)
            k = min(math.ceil(k) - 1, (n - d) // b)
            c, d = c + k * a, d + k * b
        else:
            raise ValueError("a threshold's slope is a fraction")


ROT = [lambda dx, dy: (dx, dy), lambda dx, dy: (dy, -dx), lambda dx, dy: (-dx, -dy), lambda dx, dy: (-dy, dx)]
UNROT = [lambda u, w: (u, w), lambda u, w: (-w, u), lambda u, w: (-u, -w), lambda u, w: (w, -u)]


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    PI = pi90()
    v0, th = thresholds()
    problems = []
    # quadrant q holds directions (dx,dy) with angle in [q*90, q*90+90) degrees, measured from 0 to 360
    quads = [[] for _ in range(4)]
    worst = None
    near = []
    nbrs = []               # both neighbours of every threshold, for the test
    for mid, value in th:
        ang = D(mid.numerator) / D(mid.denominator)
        if ang < 0:
            ang += 2 * PI
        q = int(ang / (PI / 2))
        phi = ang - q * PI / 2
        s, c = sincos(phi)
        if phi < PI / 4:
            x = F(s / c)
            (p1, q1), (p2, q2) = neighbours(x, N)
            lo, hi, sep = (q1, p1), (q2, p2), (q1 + q2, p1 + p2)         # (u,w): w/u below and above
        else:
            x = F(c / s)
            (p1, q1), (p2, q2) = neighbours(x, N)
            lo, hi, sep = (p2, q2), (p1, q1), (p2 + p1, q2 + q1)         # u/w: the larger u/w is the lower angle
        # how near a direction in the box comes: |angle difference| ~ |cross| / (|v| |t|)
        for (u, w) in (lo, hi):
            cross = abs(F(u) * F(s) - F(w) * F(c))
            dist = float(cross) / math.hypot(u, w)
            ulps = dist / math.ulp(float(mid))
            if worst is None or ulps < worst[0]:
                worst = (ulps, value, UNROT[q](u, w))
            if ulps < NEAR:
                near.append("threshold %d: direction %s is %.2f ulps from it" % (value, UNROT[q](u, w), ulps))
            if ulps < MARGIN:
                problems.append("threshold %d: direction %s is %.2f ulps from it" % (value, UNROT[q](u, w), ulps))
        # the host's atan2, through id's expression, on both neighbours
        for (u, w), want in ((lo, value - 1 if value else ANGLES - 1), (hi, value)):
            dx, dy = UNROT[q](u, w)
            got = ideal(math.atan2(dy, dx))
            if got != want % ANGLES and not (want == -1 and got == ANGLES - 1):
                problems.append("threshold %d: host atan2 at (%d,%d) gives %d, not %d" % (value, dx, dy, got, want))
        quads[q].append((sep, value))
        nbrs.extend([UNROT[q](*lo), UNROT[q](*hi)])
    base = []
    for q in range(4):
        # the value on the quadrant's first axis, (1,0) turned by q quarters
        dx, dy = UNROT[q](1, 0)
        base.append(ideal(math.atan2(dy, dx)))
        quads[q].sort(key=lambda t: math.atan2(t[0][1], t[0][0]))
        prev = base[q]
        for (sep, value) in quads[q]:
            if value != prev + 1:
                problems.append("quadrant %d: threshold %d after %d" % (q, value, prev))
            prev = value
    if v0 != base[2] or base[0] != 0:
        problems.append("the start values: %d just past -pi, %d at pi; %d at 0" % (v0, base[2], base[0]))
    total = sum(len(t) for t in quads)
    if total != ANGLES:
        problems.append("%d thresholds, not %d" % (total, ANGLES))
    out = ["/* Made by tools/mkatan.py: the separators for the port's atan2 (src/port/atan2.c). Not edited by hand.",
           "   %d thresholds; the nearest direction in the box is %.1f ulps from one (threshold %d, at %s). */"
           % (total, worst[0], worst[1], worst[2]),
           "#include \"oo2port.h\"", ""]
    for q in range(4):
        out.append("static const struct oo2_atansep sep%d[%d] = {" % (q, len(quads[q])))
        for (u, w), value in quads[q]:
            out.append("\t{ %dUL, %dUL, %d }," % (u, w, value))
        out.append("};")
    out.append("")
    out.append("const struct oo2_atanquad oo2_atanquads[4] = {")
    for q in range(4):
        out.append("\t{ %d, %d, sep%d }," % (base[q], len(quads[q]), q))
    out.append("};")
    out.append("")
    out.append("#ifdef OO2_ATANTEST\t/* the directions in the box nearest each threshold, on either side */")
    out.append("const int32_t oo2_atannear[%d][2] = {" % len(nbrs))
    for i in range(0, len(nbrs), 4):
        out.append("\t" + " ".join("{ %d, %d }," % d for d in nbrs[i:i + 4]))
    out.append("};")
    out.append("#endif")
    with open(sys.argv[1], "w") as f:
        f.write("\n".join(out) + "\n")
    if len(sys.argv) == 3:
        with open(sys.argv[2], "w") as f:
            f.write("".join("%d %d\n" % d for d in nbrs))
    print("mkatan: %d thresholds, the nearest direction %.1f ulps from one (threshold %d, at %s)"
          % (total, worst[0], worst[1], worst[2]))
    for n in near:
        print("mkatan: near: " + n)
    if problems:
        for p in problems:
            print("mkatan: " + p, file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
