"""hufftest.py VGAHEAD VGAGRAPH VGADICT DECODED: check the port's Huffman decoder's output (test/host/hufftest.c)
chunk by chunk against a decoder written here from id's file format, not from either decoder's code.

The tree is VGADICT's 255 nodes, each two little-endian words (bit 0's branch, bit 1's); the root is node 254. A
branch under 256 is a byte; one of 256 or more is node (branch - 256). Bits are read from each byte lowest first.
Exit 1 if any chunk differs, if a chunk is missing or extra, or if nothing was compared. Standard library only.
"""
import struct
import sys


def decode(nodes, data, length):
    out = bytearray()
    node = 254
    for byte in data:
        for k in range(8):
            branch = nodes[node][(byte >> k) & 1]
            if branch < 256:
                out.append(branch)
                if len(out) == length:
                    return bytes(out)
                node = 254
            else:
                node = branch - 256
    raise ValueError("the data ran out after %d bytes of %d" % (len(out), length))


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    head, graph, dictb, dec = (open(p, "rb").read() for p in sys.argv[1:])
    nodes = [struct.unpack_from("<HH", dictb, 4 * i) for i in range(255)]
    pos = [int.from_bytes(head[i:i + 3], "little") for i in range(0, len(head), 3)]
    theirs = {}
    p = 0
    while p < len(dec):
        chunk, length = struct.unpack_from("<II", dec, p)
        theirs[chunk] = dec[p + 8:p + 8 + length]
        p += 8 + length
    problems, compared, nbytes = [], 0, 0
    for chunk in range(len(pos) - 1):
        if pos[chunk] == 0xffffff:
            continue
        src = graph[pos[chunk]:]
        if chunk == 135:                    # STARTTILE8: 72 tiles of 64 bytes, its size implicit
            length = 64 * 72
        else:
            length = struct.unpack_from("<I", src)[0]
            src = src[4:]
        mine = decode(nodes, src, length)
        if chunk not in theirs:
            problems.append("chunk %d: not decoded by the port" % chunk)
            continue
        got = theirs.pop(chunk)
        if got != mine:
            at = next(i for i in range(min(len(got), len(mine)) + 1) if i >= min(len(got), len(mine)) or got[i] != mine[i])
            problems.append("chunk %d: differs at byte %d of %d" % (chunk, at, length))
        compared += 1
        nbytes += length
    for chunk in theirs:
        problems.append("chunk %d: decoded by the port, but not here" % chunk)
    for p in problems[:20]:
        print("hufftest: " + p)
    print("hufftest: %d chunks, %d bytes compared, %d problems" % (compared, nbytes, len(problems)))
    sys.exit(1 if problems or not compared or len(set(dec)) < 2 else 0)


if __name__ == "__main__":
    main()
