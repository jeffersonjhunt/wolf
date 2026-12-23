"""lastframes.py OUTDIR VIDEO...: find the last frame of each demo in a DOSBox-X capture of Wolfenstein 3D, and save
each as OUTDIR/demoN.ppm (320x200, RGB). Run where ffmpeg is (the wolf-golden image).

A demo ends when PlayLoop returns; PlayDemo then fades the screen out (VL_FadeOut) to black. So the last frame of
a demo is the last play-screen frame at full brightness before the screen goes black. The play screen is told from
the title, credits and high-score screens by its border: at the demos' view size (15) the rows above the 3D view
are one colour across the width, and the status bar below is not. Full brightness is told by that border's colour:
it is the colour the border shows most often during the demo; a fade in or out, or a red or white palette flash,
changes it only briefly. Demo ends are numbered 0, 1, 2, ... in the order they happen, which is the attract loop's demo order.

    python3 -I lastframes.py frames/ capture/wolf3d_000.avi capture/command_000.avi

DOSBox-X starts a new file when the video mode changes, so a run can have more than one; give them in order.
"""
import os
import subprocess
import sys

W, H = 320, 200
FRAME = W * H * 3
BLACK = W * H * 3 * 4  # "black": total of all channels under this (an average of 4 out of 255 a channel)


def is_play_screen(frame):
    """The top 16 rows (border above the view) are one colour, and the status bar (rows 160-199) is not."""
    first = frame[0:3]
    for y in range(0, 16, 3):
        row = frame[y * W * 3:(y + 1) * W * 3]
        if row != first * W:
            return False
    bar = frame[170 * W * 3:171 * W * 3]
    return bar != bar[0:3] * W


def write_ppm(path, frame):
    with open(path, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (W, H))
        f.write(frame)


def frames(videos):
    for video in videos:
        proc = subprocess.Popen(
            ["ffmpeg", "-v", "error", "-i", video, "-vf", "scale=%d:%d:flags=neighbor" % (W, H),
             "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
            stdout=subprocess.PIPE)
        while True:
            frame = proc.stdout.read(FRAME)
            if len(frame) < FRAME:
                break
            yield frame
        if proc.wait() != 0:
            sys.exit("lastframes: ffmpeg failed on %s" % video)


def main(outdir, videos):
    os.makedirs(outdir, exist_ok=True)
    last = {}          # border colour -> (frame number, bytes): the latest play-screen frame with that border
    count = {}         # border colour -> how many play-screen frames had it, in this demo
    found = 0
    n = 0
    for frame in frames(videos):
        if is_play_screen(frame):
            border = frame[0:3]
            last[border] = (n, frame)
            count[border] = count.get(border, 0) + 1
        elif sum(frame) < BLACK and count:
            # full brightness is the border colour the demo showed most; fades and palette flashes are brief
            full = max(count, key=count.get)
            num, best = last[full]
            path = os.path.join(outdir, "demo%d.ppm" % found)
            write_ppm(path, best)
            print("demo %d: last frame is video frame %d; black at frame %d" % (found, num, n))
            found += 1
            last, count = {}, {}
        n += 1
    print("%d frames read, %d demo ends found" % (n, found))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
