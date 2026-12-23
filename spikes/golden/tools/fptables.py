"""fptables.py [VIEWSIZE]: does any of id's floating-point tables depend on how the compiler rounds?

id's BuildTables and CalcProjection (WL_MAIN.C) make the trig tables and the view's ray angles with floating
point, then truncate to integers. Borland's code keeps intermediates in the 8087's registers (an exact product of
two floats; 1/tan unrounded); gcc-ia16's soft float rounds each operation to its type. This computes every entry
both ways, and also its distance from the nearest integer, so a last-place difference in sin, tan or atan could
only matter where that distance is tiny. It prints the entries that differ and the closest calls.

    python3 -I fptables.py 15
"""
import math
import struct
import sys

def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]

def trunc(x):
    return int(x)  # toward zero, as C's conversion to long

PI = 3.141592657                      # WL_DEF.H's
FINEANGLES, ANGLES = 3600, 360
radtoint = f32(FINEANGLES / 2 / PI)    # const float radtoint = (float)FINEANGLES/2/PI
GLOBAL1 = TILEGLOBAL = 1 << 16
VIEWGLOBAL = 0x10000
FOCALLENGTH, MINDIST = 0x5700, 0x5800

viewsize = int(sys.argv[1]) if len(sys.argv) > 1 else 15
viewwidth = (viewsize * 16) & ~15

diffs, near = [], []

def check(name, i, borland, gcc, exact):
    if borland != gcc:
        diffs.append((name, i, borland, gcc))
    frac = abs(exact - round(exact))
    near.append((frac / max(1.0, abs(exact)), name, i, exact))

# finetangent: tang = tan((i+0.5)/radtoint); [i] = tang*65536; [899-i] = 1/tang*65536
for i in range(FINEANGLES // 8):
    tang = math.tan((i + 0.5) / radtoint)
    check("finetangent", i, trunc(tang * TILEGLOBAL), trunc(tang * TILEGLOBAL), tang * TILEGLOBAL)
    inv_exact = (1 / tang) * TILEGLOBAL        # Borland: 1/tang kept in the 8087, then *65536 (exact) and truncated
    check("finetangent", FINEANGLES // 4 - 1 - i, trunc(inv_exact), trunc((1 / tang) * TILEGLOBAL), inv_exact)

# sintable: float angle stepped by a float anglestep; value = GLOBAL1*sin(angle)
angle, anglestep = f32(0.0), f32(PI / 2 / (ANGLES // 4))
for i in range(ANGLES // 4 + 1):
    v = GLOBAL1 * math.sin(angle)
    check("sintable", i, trunc(v), trunc(v), v)
    angle = f32(angle + anglestep)

# pixelangle: tang = (long)i*VIEWGLOBAL/viewwidth/facedist; angle = (float)atan(tang); intang = angle*radtoint
facedist = FOCALLENGTH + MINDIST
halfview = viewwidth // 2
for i in range(halfview):
    tang = (i * VIEWGLOBAL // viewwidth) / facedist
    a = f32(math.atan(tang))
    exact = a * radtoint                          # two floats: their product is exact in a double
    check("pixelangle", i, trunc(exact), trunc(f32(exact)), exact)

print("viewsize %d (viewwidth %d)" % (viewsize, viewwidth))
print("entries that differ between an exact intermediate (Borland's 8087) and gcc's rounding: %d" % len(diffs))
for d in diffs:
    print("  %s[%d]: Borland %d, gcc %d" % d)
near.sort()
print("closest to an integer (relative distance), where a last-place difference in sin/tan/atan could matter:")
for r, name, i, x in near[:5]:
    print("  %s[%d] = %.12f  (%.2e)" % (name, i, x, r))
