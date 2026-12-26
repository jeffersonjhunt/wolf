"""framecheck: the host's 3D frames against id's own (W6, issue 15: the owner's decision 4 on its plan).

    python3 -I tools/framecheck.py REFDIR HOSTDIR

Both the reference (make refframes: id's renderer in DOSBox-X, reference/oo2ref_frames.c built with
-DOO2REF_FRAMES) and the host build write a line to FRAMES.TXT for each frame a demo draws, once the view is drawn
and before the fizzle and the flip:

    <demo> <frame> <step> <crc32>

FRAME the frame in its demo from 0, STEP the golden step the frame comes before (reference/oo2ref_golden.c), CRC
zlib's CRC-32 of the view's viewwidth x viewheight palette indexes, row by row. Each writes FRAME0.BIN too, demo 0's
first frame: viewwidth and viewheight as little-endian 16-bit words, then the indexes.

The reference plays demo 0; the host's run (make hosttest's, the four demos) has more. Every one of the reference's
lines must be the host's, in order: the same demo, frame, step and CRC; the host may have no other lines of the
reference's demos, and no frame of them missing. A frame that differs is named with its step, and -ooframe D F,
on the command line of both (the reference's by tools/ref/goldens.sh's EXTRA run by hand), keeps it whole to see
where. FRAME0.BIN must be the same on both sides in every pixel, the first differences named by place and index.

It fails as a compare of nothing when the reference has fewer than 2 frames, when every frame's CRC is the same,
or when FRAME0.BIN has fewer than 8 colours (a view of one wall and its floor has more).
"""
import os
import struct
import sys


def frames(path):
    lines = []
    with open(path, 'rb') as f:
        for n, raw in enumerate(f.read().split(b'\r\n')):
            if not raw:
                continue
            parts = raw.decode('ascii').split(' ')
            if len(parts) != 4:
                sys.exit('framecheck: %s line %d is not "demo frame step crc": %r' % (path, n + 1, raw))
            lines.append((int(parts[0]), int(parts[1]), int(parts[2]), parts[3]))
    return lines


def picture(path):
    with open(path, 'rb') as f:
        d = f.read()
    if len(d) < 4:
        sys.exit('framecheck: %s is too short' % path)
    w, h = struct.unpack_from('<HH', d, 0)
    if len(d) != 4 + w * h:
        sys.exit('framecheck: %s is %d bytes, not a %d x %d view' % (path, len(d), w, h))
    return w, h, d[4:]


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    refdir, hostdir = argv[1], argv[2]
    ref = frames(os.path.join(refdir, 'FRAMES.TXT'))
    host = frames(os.path.join(hostdir, 'FRAMES.TXT'))
    if len(ref) < 2:
        sys.exit('framecheck: the reference has %d frames: a compare of nothing' % len(ref))
    if len(set(l[3] for l in ref)) < 2:
        sys.exit('framecheck: every one of the reference\'s %d frames has the same CRC: a compare of nothing' % len(ref))
    demos = sorted(set(l[0] for l in ref))
    mine = [l for l in host if l[0] in demos]
    bad = 0
    for i in range(max(len(ref), len(mine))):
        r = ref[i] if i < len(ref) else None
        m = mine[i] if i < len(mine) else None
        if r == m:
            continue
        bad += 1
        if bad <= 5:
            if m is None:
                print('framecheck: demo %d frame %d (step %d) is the reference\'s, not the host\'s' % r[:3])
            elif r is None:
                print('framecheck: demo %d frame %d (step %d) is the host\'s, not the reference\'s' % m[:3])
            elif r[:3] != m[:3]:
                print('framecheck: line %d is demo %d frame %d step %d on the reference, demo %d frame %d step %d '
                      'on the host' % ((i + 1,) + r[:3] + m[:3]))
            else:
                print('framecheck: demo %d frame %d (step %d) differs: %s on the reference, %s on the host '
                      '(-ooframe %d %d keeps it)' % (r[:3] + (r[3], m[3], r[0], r[1])))
    w, h, rp = picture(os.path.join(refdir, 'FRAME0.BIN'))
    hw, hh, hp = picture(os.path.join(hostdir, 'FRAME0.BIN'))
    colours = len(set(rp))
    if colours < 8:
        sys.exit('framecheck: the reference\'s FRAME0.BIN has %d colours: a compare of nothing' % colours)
    if (w, h) != (hw, hh):
        sys.exit('framecheck: FRAME0.BIN is %d x %d on the reference, %d x %d on the host' % (w, h, hw, hh))
    diff = [i for i in range(w * h) if rp[i] != hp[i]]
    for i in diff[:5]:
        print('framecheck: FRAME0.BIN at (%d, %d): %d on the reference, %d on the host'
              % (i % w, i // w, rp[i], hp[i]))
    print('framecheck: %d frames of demo%s %s compared, %d differ; FRAME0.BIN %d x %d, %d colours, %d pixels differ'
          % (len(ref), 's' if len(demos) > 1 else '', ' '.join(map(str, demos)), bad, w, h, colours, len(diff)))
    if bad or diff:
        sys.exit(1)


if __name__ == '__main__':
    main(sys.argv)
