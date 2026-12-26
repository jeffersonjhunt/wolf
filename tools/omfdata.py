"""omfdata: the bytes of one of id's data-only Borland objects, for the port's builds (W5, issue 14).

    python3 -I tools/omfdata.py OBJ OUT

id linked two objects of data into its program, OBJ/GAMEPAL.OBJ (the palette, 768 bytes: 256 entries of red, green
and blue, 6 bits each) and OBJ/SIGNON.OBJ (the sign-on screen, 64,000 bytes). Each is OMF with one segment, one
public symbol and LEDATA records, and no fixups (as reference/omf2c.py reads them for the reference build). This
tool writes the symbol's bytes as OUT:

- OUT ending in .c: a C file defining them as `unsigned char NAME[N]`, under the symbol's C name (Borland's leading
  underscore taken off), which both builds compile (gamepal);
- otherwise the bytes as they are, a file for the card's bundle (SIGNON.BIN, which W5's second pull request draws).

The objects are the source release's, not the game data; the output still goes in build/ and is never committed,
as made files are. Standard library only.
"""
import struct
import sys


def fail(why):
    print("omfdata: " + why, file=sys.stderr)
    sys.exit(1)


def records(data):
    i = 0
    while i + 3 <= len(data):
        rtype = data[i]
        length = struct.unpack_from("<H", data, i + 1)[0]
        yield rtype, data[i + 3:i + 3 + length - 1]      # the body, less the checksum byte
        i += 3 + length


def index(body, j):
    """An OMF index: one byte, or two if the first has its top bit set."""
    if body[j] & 0x80:
        return ((body[j] & 0x7F) << 8) | body[j + 1], j + 2
    return body[j], j + 1


def symbol(src):
    """(C name, bytes) of the object's one public symbol, to its segment's end"""
    try:
        data = open(src, "rb").read()
    except OSError as e:
        fail(str(e))
    lnames, segs, publics, image = [""], [None], [], {}
    for rtype, body in records(data):
        if rtype == 0x96:                                 # LNAMES
            j = 0
            while j < len(body):
                n = body[j]
                lnames.append(body[j + 1:j + 1 + n].decode("ascii"))
                j += 1 + n
        elif rtype == 0x98:                               # SEGDEF (16-bit)
            seglen = struct.unpack_from("<H", body, 1)[0]
            name, _ = index(body, 3)
            segs.append((lnames[name], seglen))
        elif rtype == 0x90:                               # PUBDEF (16-bit)
            _, j = index(body, 0)                          # group
            seg, j = index(body, j)
            while j < len(body):
                n = body[j]
                name = body[j + 1:j + 1 + n].decode("ascii")
                off = struct.unpack_from("<H", body, j + 1 + n)[0]
                _, j = index(body, j + 3 + n)              # type
                publics.append((name, seg, off))
        elif rtype == 0xA0:                               # LEDATA (16-bit)
            seg, j = index(body, 0)
            off = struct.unpack_from("<H", body, j)[0]
            buf = image.setdefault(seg, bytearray())
            chunk = body[j + 2:]
            if len(buf) < off + len(chunk):
                buf.extend(b"\0" * (off + len(chunk) - len(buf)))
            buf[off:off + len(chunk)] = chunk
        elif rtype in (0x9C, 0x9D, 0xA2, 0xA3):
            fail("%s has fixups or iterated data, which this tool does not handle" % src)
    if len(publics) != 1:
        fail("%s has %d public symbols, not 1" % (src, len(publics)))
    name, seg, off = publics[0]
    seglen = segs[seg][1]
    body = bytes(image.get(seg, b"")[off:seglen])
    if len(body) != seglen - off:
        fail("%s's data stops at %d of its segment's %d bytes" % (src, off + len(body), seglen))
    return (name[1:] if name.startswith("_") else name), body


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    name, body = symbol(argv[1])
    if argv[2].endswith(".c"):
        with open(argv[2], "w") as f:
            f.write("/* Made by tools/omfdata.py from id's %s: do not edit. */\n" % argv[1].split("/")[-1])
            f.write("unsigned char %s[%d] =\n{\n" % (name, len(body)))
            for k in range(0, len(body), 16):
                f.write("\t" + ",".join("%d" % b for b in body[k:k + 16]) + ",\n")
            f.write("};\n")
    else:
        with open(argv[2], "wb") as f:
            f.write(body)
    print("omfdata: %s, %s: %d bytes" % (argv[1].split("/")[-1], name, len(body)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
