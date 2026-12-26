"""mkvgaexp: VGAGRAPH's chunks expanded at build time, for the card (S3's decision on #11).

    python3 -I tools/mkvgaexp.py GFXV_WL6.H DATA OUTDIR [EXT]

Reads id's graphics, VGAHEAD, VGAGRAPH and VGADICT (DATA/*.EXT, EXT WL6 by default), and writes OUTDIR/VGAXHEAD.EXT
and OUTDIR/VGAXGRPH.EXT. These are id's two files with the Huffman taken out, so the card's CA_CacheGrChunk reads a
picture straight into its block, by one fs_read, and decodes nothing (ID_CA.C, OO2_RAWGRAPHICS):

- VGAXGRPH is each chunk in id's order, as CAL_ExpandGrChunk would leave it. A chunk with an explicit size is its
  32-bit length (little-endian), then that many bytes. A tile chunk, whose size is implicit, is its bytes alone.
  The tile8 chunk holds fewer tiles than NUMTILE8, and is expanded only as far as its own bytes go (S3's second
  decision on #11). The card leaves the rest of its block zero. No other chunk may run short: the card, the host and
  this tool keep that one rule (review S4 on #11).
- VGAXHEAD is laid out as VGAHEAD is: NUMCHUNKS + 1 three-byte offsets into VGAXGRPH, FFFFFF for a sparse chunk,
  and the last one is the file's length.

- The pictures and the tile8s are stored in rows, not by plane (W5, issue 14, the owner's decision 5 on its plan): id
  keeps a picture as its four planes one after another, each a quarter of its columns (pixels 0, 4, 8, ... then 1,
  5, 9, ...), as VL_MemToScreen wrote them into the VGA's planes. The port's screen is linear, so each picture
  (STARTPICS to STARTPICM, its size from the picture table, chunk STRUCTPIC) is written row by row, a byte a pixel,
  and each 8x8 tile of the tile8 chunk the same. The host build deplanes the same chunks after id's Huffman
  (src/port/id_vl.c's OO2_Deplane), so the sums still compare the two builds chunk for chunk.

The counts and the tile chunks are id's, read from GFXV_WL6.H. The tool fails, and writes nothing, if VGAHEAD
doesn't fit them, a chunk other than tile8 runs out before its size, a chunk is larger than one of the card's
blocks (65,529 bytes), or VGAXGRPH would be past what three bytes can reach. The output is made from the game
data: it goes in build/ and is never committed. The host build decodes VGAGRAPH with id's Huffman, and make test
compares the two builds' sums of every chunk, which is the check of this tool. Standard library only.
"""
import os
import re
import struct
import sys

BLOCK, MASKBLOCK = 64, 128      # CAL_ExpandGrChunk's
BLOCKMAX = 65529                # the card's largest block (src/port/id_mm.c)
NAMES = ("NUMCHUNKS", "STRUCTPIC", "STARTPICS", "STARTPICM", "NUMPICS", "NUMTILE8", "NUMTILE8M", "STARTTILE8", "STARTTILE8M", "STARTTILE16", "STARTTILE16M",
         "STARTTILE32", "STARTTILE32M", "STARTEXTERNS")


def fail(why):
    print("mkvgaexp: " + why, file=sys.stderr)
    sys.exit(1)


def constants(path):
    """GFXV_WL6.H's #defines of plain numbers"""
    d = {}
    for line in open(path, encoding="latin-1"):
        m = re.match(r"\s*#define\s+(\w+)\s+(\d+)\s*$", line)
        if m:
            d[m.group(1)] = int(m.group(2))
    missing = [n for n in NAMES if n not in d]
    if missing:
        fail("%s doesn't define %s" % (path, ", ".join(missing)))
    return d


def implicit(c, k):
    """A tile chunk's size, as CAL_ExpandGrChunk gives it; None for a chunk with an explicit size"""
    if not k["STARTTILE8"] <= c < k["STARTEXTERNS"]:
        return None
    if c < k["STARTTILE8M"]:
        return BLOCK * k["NUMTILE8"]        # tile 8s are all in one chunk
    if c < k["STARTTILE16"]:
        return MASKBLOCK * k["NUMTILE8M"]
    if c < k["STARTTILE16M"]:
        return BLOCK * 4
    if c < k["STARTTILE32"]:
        return MASKBLOCK * 4
    if c < k["STARTTILE32M"]:
        return BLOCK * 16
    return MASKBLOCK * 16


def expand(src, length, nodes):
    """CAL_HuffExpand: bits from each byte's lowest up, from node 254; a branch under 256 is a byte, else node
    branch - 256. Stops at length bytes, or where src runs out."""
    out = bytearray()
    node = 254
    for b in src:
        for bit in range(8):
            v = nodes[node][(b >> bit) & 1]
            if v < 256:
                out.append(v)
                if len(out) == length:
                    return bytes(out)
                node = 254
            else:
                node = v - 256
    return bytes(out)


def deplane(src, w, h):
    """id's planar picture, its four planes of w/4 x h one after another, in rows of w: VL_MungePic undone"""
    q = w // 4
    out = bytearray(w * h)
    for p in range(4):
        for y in range(h):
            row = src[(p * h + y) * q:(p * h + y + 1) * q]
            out[y * w + p:(y + 1) * w:4] = row
    return bytes(out)


def load(path):
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError as e:
        fail("no game data: %s" % e)


def main(argv):
    if len(argv) not in (4, 5):
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    k = constants(argv[1])
    data, out = argv[2], argv[3]
    ext = argv[4] if len(argv) == 5 else "WL6"
    head = load(os.path.join(data, "VGAHEAD." + ext))
    graph = load(os.path.join(data, "VGAGRAPH." + ext))
    dictb = load(os.path.join(data, "VGADICT." + ext))
    n = k["NUMCHUNKS"]
    if len(head) != 3 * (n + 1) or len(dictb) < 4 * 255:     # id reads VGADICT's first 255 nodes (grhuffman)
        fail("VGAHEAD is %d bytes and VGADICT %d: NUMCHUNKS %d wants %d, and 255 nodes at least 1,020"
             % (len(head), len(dictb), n, 3 * (n + 1)))
    nodes = [struct.unpack_from("<2H", dictb, 4 * i) for i in range(255)]
    starts = [int.from_bytes(head[3 * i:3 * i + 3], "little") for i in range(n + 1)]
    starts = [-1 if s == 0xFFFFFF else s for s in starts]
    if starts[n] != len(graph):
        fail("VGAHEAD's last offset is %d, VGAGRAPH's length %d" % (starts[n], len(graph)))

    xgraph = bytearray()
    xstarts = []
    chunks = short = pics = 0
    pictable = None
    for c in range(n):
        pos = starts[c]
        if pos < 0:
            xstarts.append(-1)
            continue
        nxt = c + 1
        while starts[nxt] == -1:            # skip past any sparse tiles
            nxt += 1
        src = graph[pos:starts[nxt]]
        size = implicit(c, k)
        if size is None:
            if len(src) < 4:
                fail("chunk %d has %d bytes: no explicit size" % (c, len(src)))
            size = struct.unpack_from("<I", src)[0]
            body = expand(src[4:], size, nodes)
            if len(body) != size:
                fail("chunk %d's data runs out after %d of its %d bytes" % (c, len(body), size))
            if c == k["STRUCTPIC"]:
                if size != 4 * k["NUMPICS"]:
                    fail("the picture table is %d bytes, not NUMPICS %d's" % (size, k["NUMPICS"]))
                pictable = [struct.unpack_from("<2h", body, 4 * i) for i in range(k["NUMPICS"])]
            elif k["STARTPICS"] <= c < k["STARTPICM"]:
                if pictable is None:
                    fail("chunk %d is a picture before the picture table" % c)
                w, h = pictable[c - k["STARTPICS"]]
                if w <= 0 or w % 4 or w * h != size:
                    fail("picture %d is %dx%d, which isn't its %d bytes in four planes" % (c, w, h, size))
                body = deplane(body, w, h)
                pics += 1
            stored = struct.pack("<I", size) + body
        else:
            body = expand(src, size, nodes)
            if len(body) != size:   # only the tile8 chunk may: the card and the host keep the same rule
                if not k["STARTTILE8"] <= c < k["STARTTILE8M"]:
                    fail("chunk %d's data runs out after %d of its %d bytes: only the tile8 chunk may"
                         % (c, len(body), size))
                short += 1
                print("mkvgaexp: chunk %d holds %d of its %d bytes: the rest stays zero" % (c, len(body), size))
            if k["STARTTILE8"] <= c < k["STARTTILE8M"]:     # the tile8s, each 8x8, as far as the chunk holds
                if len(body) % BLOCK:
                    fail("the tile8 chunk holds %d bytes: not whole tiles" % len(body))
                body = b"".join(deplane(body[i:i + BLOCK], 8, 8) for i in range(0, len(body), BLOCK))
            stored = body
        if size > BLOCKMAX:
            fail("chunk %d is %d bytes: more than one of the card's blocks" % (c, size))
        xstarts.append(len(xgraph))
        xgraph += stored
        chunks += 1
    xstarts.append(len(xgraph))
    if len(xgraph) >= 0xFFFFFF:
        fail("VGAXGRPH would be %d bytes: past what VGAXHEAD's three bytes reach" % len(xgraph))
    xhead = b"".join((0xFFFFFF if s < 0 else s).to_bytes(3, "little") for s in xstarts)
    os.makedirs(out, exist_ok=True)
    for name, b in (("VGAXHEAD", xhead), ("VGAXGRPH", bytes(xgraph))):
        with open(os.path.join(out, "%s.%s" % (name, ext)), "wb") as f:
            f.write(b)
    print("mkvgaexp: %d chunks, %d bytes expanded from %d (%d held short); %d pictures and the tile8s in rows"
          % (chunks, len(xgraph), len(graph), short, pics))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
