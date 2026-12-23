"""omf2c.py OBJ OUT.S: turn one of id's data-only Borland objects (OBJ/GAMEPAL.OBJ, OBJ/SIGNON.OBJ: OMF, one
segment, one public symbol, LEDATA records, no fixups) into an assembly file for gcc-ia16's assembler with the same
bytes under the same name. A symbol in DGROUP's _DATA stays near data; any other segment becomes far data, in a far
data section of its own (gcc-ia16 limits a C object to 32 KB, and SIGNON is 64000 bytes).

    python3 -I omf2c.py OBJ/GAMEPAL.OBJ gamepal.S
"""
import struct
import sys


def records(data):
    i = 0
    while i < len(data):
        rtype = data[i]
        length = struct.unpack_from("<H", data, i + 1)[0]
        yield rtype, data[i + 3:i + 3 + length - 1]      # the body, less the checksum byte
        i += 3 + length


def index(body, j):
    """An OMF index: one byte, or two if the first has its top bit set."""
    if body[j] & 0x80:
        return ((body[j] & 0x7F) << 8) | body[j + 1], j + 2
    return body[j], j + 1


def main(src, dst):
    data = open(src, "rb").read()
    lnames, segnames, publics, image = [""], [None], [], {}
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
            segnames.append((lnames[name], seglen))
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
            image.setdefault(seg, bytearray())
            buf = image[seg]
            chunk = body[j + 2:]
            if len(buf) < off + len(chunk):
                buf.extend(b"\0" * (off + len(chunk) - len(buf)))
            buf[off:off + len(chunk)] = chunk
        elif rtype in (0x9C, 0x9D, 0xA2, 0xA3):
            sys.exit("omf2c: %s has fixups or iterated data, which this tool does not handle" % src)

    if len(publics) != 1:
        sys.exit("omf2c: %s has %d public symbols, expected 1" % (src, len(publics)))
    name, seg, off = publics[0]
    segname, seglen = segnames[seg]
    body = bytes(image[seg][off:seglen])
    cname = name[1:] if name.startswith("_") else name   # Borland's C names carry a leading underscore
    # Far data goes in a section whose name ends in octal digits, which gcc-ia16's medium-model link script
    # gives a segment bin of its own ("77").
    section = ".data" if segname == "_DATA" else ".fardata.%s.77$,\"aw\",@progbits" % cname
    with open(dst, "w") as f:
        f.write("/* Made by omf2c.py from id's %s (segment %s): do not edit. */\n" % (src.split("/")[-1], segname))
        f.write("\t.section %s\n\t.global %s\n%s:\n" % (section, cname, cname))
        for k in range(0, len(body), 16):
            f.write("\t.byte " + ",".join("0x%02x" % b for b in body[k:k + 16]) + "\n")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
