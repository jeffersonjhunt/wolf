"""wolfdata: S3's host tool. Reads the .WL6 set as id's code does, checks its layout against id's source, and prints the
CRC-32s that s3data.c prints on the card.

    python3 -I wolfdata.py check DATA          the version check: counts and offsets against id's headers
    python3 -I wolfdata.py crcs DATA           the lines the card should print, one a decoded item
    python3 -I wolfdata.py mktest DATA OUT     writes OUT, the oo2-test script (it carries CRCs: build/, never committed)
    python3 -I wolfdata.py compare DATA LOG    compares the card's transcript with the host's CRCs
    python3 -I wolfdata.py sums DATA           each file's size, MD5 and SHA-256

DATA is the folder with the .WL6 files. A missing file is an error, never a skip.

The formats are id's (github.com/id-Software/wolf3d, WOLFSRC): VSWAP from ID_PM.C's PML_OpenPageFile and ID_SD.C's
SDL_SetupDigi; the maps from ID_CA.C's CAL_SetupMapFile, CA_CacheMap, CAL_CarmackExpand and CA_RLEWexpand; the
graphics from CAL_SetupGrFile, CA_CacheGrChunk, CAL_ExpandGrChunk and CAL_HuffExpand.
"""
import hashlib
import os
import re
import struct
import sys
import zlib

EXT = ".WL6"
FILES = ["AUDIOHED", "AUDIOT", "GAMEMAPS", "MAPHEAD", "VGADICT", "VGAGRAPH", "VGAHEAD", "VSWAP"]

# id's constants for the .WL6 build that the source release makes (VERSION.H: GOODTIMES, CARMACIZED).
ID = {
    "NUMCHUNKS": 149,       # GFXV_WL6.H
    "NUMPICS": 132,         # GFXV_WL6.H
    "STARTPICS": 3,         # GFXV_WL6.H
    "STARTTILE8": 135,      # GFXV_WL6.H
    "STARTEXTERNS": 136,    # GFXV_WL6.H
    "NUMTILE8": 72,         # GFXV_WL6.H
    "NUMSNDCHUNKS": 288,    # AUDIOWL6.H
    "NUMMAPS": 60,          # ID_CA.H
    "NUMSPRITES": 436,      # WL_DEF.H's sprite enum without SPEAR, SPR_DEMO to SPR_CHAINATK4
    "NUMDIGI": 46,          # WL_MAIN.C's wolfdigimap: sounds 0 to 45
}
PAGE = 4096                 # ID_PM.H's PMPageSize
NEARTAG, FARTAG = 0xA7, 0xA8
PLANES = 3                  # GAMEMAPS' header has three; id's code expands the first two (MAPPLANES), S3 all three


def crc(b):
    return zlib.crc32(b) & 0xFFFFFFFF


def load(data, name):
    path = os.path.join(data, name + EXT)
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError as e:
        raise SystemExit("wolfdata: no game data: %s" % e)


# --- VSWAP -------------------------------------------------------------------------------------------------------

def vswap(data):
    v = load(data, "VSWAP")
    n, sprites, sounds = struct.unpack_from("<3H", v, 0)
    offs = struct.unpack_from("<%dI" % n, v, 6)
    lens = struct.unpack_from("<%dH" % n, v, 6 + 4 * n)
    return v, n, sprites, sounds, offs, lens


def numdigi(v, n, sounds, offs, lens):
    """SDL_SetupDigi: the last page lists (start page, length) a sound; count them until the pages run out."""
    words = struct.unpack_from("<%dH" % (PAGE // 2), v.ljust(offs[n - 1] + PAGE, b"\0"), offs[n - 1])
    pg, i = sounds, 0
    while i < PAGE // 4:
        if pg >= n - 1:
            break
        pg += (words[2 * i + 1] + PAGE - 1) // PAGE
        i += 1
    return i


# --- Maps --------------------------------------------------------------------------------------------------------

def carmack(src, expanded):
    """CAL_CarmackExpand: words; a near tag copies count words from offset words back, a far tag from the start."""
    out = []
    i = 0
    length = expanded // 2
    while length:
        ch = src[i] | src[i + 1] << 8
        i += 2
        hi, count = ch >> 8, ch & 0xFF
        if hi in (NEARTAG, FARTAG):
            if not count:
                out.append(ch | src[i])
                i += 1
                length -= 1
                continue
            if hi == NEARTAG:
                at = len(out) - src[i]
                i += 1
            else:
                at = src[i] | src[i + 1] << 8
                i += 2
            if count > length:
                raise ValueError("carmack: a copy past the end")
            for k in range(count):
                out.append(out[at + k])
            length -= count
        else:
            out.append(ch)
            length -= 1
    return out


def rlew(words, size, tag):
    """CA_RLEWexpand: size bytes of words; tag, count, value repeats the value."""
    out = []
    i = 0
    while len(out) < size // 2:
        w = words[i]
        i += 1
        if w != tag:
            out.append(w)
        else:
            out.extend([words[i + 1]] * words[i])
            i += 2
    if len(out) != size // 2:
        raise ValueError("rlew: a run past the end")
    return struct.pack("<%dH" % len(out), *out)


def maps(data):
    m = load(data, "MAPHEAD")
    g = load(data, "GAMEMAPS")
    tag = struct.unpack_from("<H", m, 0)[0]
    heads = struct.unpack_from("<100i", m, 2)
    out = []
    for i in range(ID["NUMMAPS"]):
        h = struct.unpack_from("<3i3H2H16s", g, heads[i])
        starts, lens, w, ht = h[0:3], h[3:6], h[6], h[7]
        planes = []
        for p in range(PLANES):
            src = g[starts[p]:starts[p] + lens[p]]
            expanded = struct.unpack_from("<H", src, 0)[0]
            words = carmack(src[2:], expanded)
            planes.append(rlew(words[1:], w * ht * 2, tag))
        out.append((i, w, ht, lens, planes, h[8].split(b"\0")[0].decode("latin-1")))
    return tag, heads, out


# --- Graphics ----------------------------------------------------------------------------------------------------

def huff(src, length, nodes, short=False):
    """CAL_HuffExpand: bits from each byte's lowest up; node 254 is the head; under 256 is a byte, else node - 256.
    With short, a source that runs out ends the output there (the tile8 chunk: see the README)."""
    out = bytearray()
    node = 254
    for b in src:
        for bit in range(8):
            v = nodes[node][(b >> bit) & 1]
            if v < 256:
                out.append(v)
                node = 254
                if len(out) == length:
                    return bytes(out)
            else:
                node = v - 256
    if short:
        return bytes(out)
    raise ValueError("huff: the source ran out")


def graphics(data):
    d = load(data, "VGADICT")
    h = load(data, "VGAHEAD")
    gr = load(data, "VGAGRAPH")
    nodes = [struct.unpack_from("<2H", d, 4 * i) for i in range(255)]
    starts = []
    for i in range(len(h) // 3):
        s = int.from_bytes(h[3 * i:3 * i + 3], "little")
        starts.append(-1 if s == 0xFFFFFF else s)
    out = []
    for c in range(ID["NUMCHUNKS"]):
        pos = starts[c]
        if pos < 0:
            continue
        nxt = c + 1
        while starts[nxt] == -1:
            nxt += 1
        src = gr[pos:starts[nxt]]
        tile8 = ID["STARTTILE8"] <= c < ID["STARTEXTERNS"]
        if tile8:
            expanded = 64 * ID["NUMTILE8"]     # implicit; the chunk's own bytes hold fewer (the README)
        else:
            expanded = struct.unpack_from("<I", src, 0)[0]
            src = src[4:]
        out.append((c, len(src), huff(src, expanded, nodes, short=tile8)))
    return h, starts, out


# --- The commands ------------------------------------------------------------------------------------------------

def crc_lines(data):
    """What s3data.c prints, in its order, less its timings."""
    v, n, sprites, sounds, offs, lens = vswap(data)
    lines = ["s3: vswap %u pages %u sprites %u sounds %u digi" % (n, sprites, sounds, numdigi(v, n, sounds, offs, lens))]
    for p in range(n):
        lines.append("s3: page %u %u %08X" % (p, lens[p], crc(v[offs[p]:offs[p] + lens[p]])))
    tag, heads, ms = maps(data)
    for i, w, ht, plens, planes, name in ms:
        lines.append("s3: map %u %ux%u %08X %08X %08X" % ((i, w, ht) + tuple(crc(p) for p in planes)))
    _, _, gs = graphics(data)
    for c, comp, b in gs:
        lines.append("s3: chunk %u %u %08X" % (c, len(b), crc(b)))
    return lines


def check(data):
    """The data's layout against id's constants. Returns the evidence lines and the problems."""
    ev, bad = [], []

    def want(what, got, exp):
        (ev if got == exp else bad).append("%s: %s (id's source: %s)" % (what, got, exp))

    v, n, sprites, sounds, offs, lens = vswap(data)
    want("VSWAP sprite pages (PMSoundStart - PMSpriteStart)", sounds - sprites, ID["NUMSPRITES"])
    want("VSWAP digitised sounds (SDL_SetupDigi's count)", numdigi(v, n, sounds, offs, lens), ID["NUMDIGI"])
    want("VSWAP wall pages all 4,096 bytes", all(l == PAGE for l in lens[:sprites]), True)
    want("VSWAP's last page ends at the file's end", offs[n - 1] + lens[n - 1], len(v))
    ev.append("VSWAP: %u pages: %u walls, %u sprites, %u sound pages (the last the sound list)"
              % (n, sprites, sounds - sprites, n - sounds))
    a = load(data, "AUDIOHED")
    want("AUDIOHED entries", len(a) // 4, ID["NUMSNDCHUNKS"] + 1)
    want("AUDIOHED's last offset = AUDIOT's length", struct.unpack_from("<I", a, len(a) - 4)[0], len(load(data, "AUDIOT")))
    h = load(data, "VGAHEAD")
    want("VGAHEAD length ((NUMCHUNKS + 1) x 3)", len(h), (ID["NUMCHUNKS"] + 1) * 3)
    want("VGAHEAD's last offset = VGAGRAPH's length", int.from_bytes(h[-3:], "little"), len(load(data, "VGAGRAPH")))
    want("VGADICT length (255 nodes, 1,020 bytes read)", len(load(data, "VGADICT")) >= 1020, True)
    m = load(data, "MAPHEAD")
    heads = struct.unpack_from("<100i", m, 2)
    want("MAPHEAD maps", sum(1 for x in heads if x > 0), ID["NUMMAPS"])
    want("GAMEMAPS' signature", load(data, "GAMEMAPS")[:8], b"TED5v1.0")
    if bad:
        bad.append("the decoding checks: not made, as the layout already differs")
        return ev, bad
    try:
        _, _, gs = graphics(data)
        table = gs[0][2]
        want("the picture table (chunk 0) entries", len(table) // 4, ID["NUMPICS"])
        sizes = struct.unpack_from("<%dH" % (2 * ID["NUMPICS"]), table, 0)
        pics = {c: len(b) for c, _, b in gs}
        want("pictures whose expanded size is width x height",
             sum(1 for i in range(ID["NUMPICS"]) if pics[ID["STARTPICS"] + i] == sizes[2 * i] * sizes[2 * i + 1]),
             ID["NUMPICS"])
        tag, _, ms = maps(data)
        want("maps that are 64 x 64", sum(1 for x in ms if (x[1], x[2]) == (64, 64)), ID["NUMMAPS"])
        ev.append("the RLEW tag: %04X; all 60 maps expand (Carmack, then RLEW) to 8,192 bytes a plane" % tag)
    except (ValueError, IndexError, struct.error, KeyError) as e:
        bad.append("the data doesn't decode as id's code decodes it: %s" % e)
    return ev, bad


def mktest(data, out):
    lines = crc_lines(data)
    s = ["# S3: made by wolfdata.py from the game data; never committed. The CRCs are compared by 'wolfdata.py compare'.",
         "fail s3: FAIL", "wait SYSTEM:/> ", "sleep 1000", "usb S3DATA\\r", "wait s3: done"]
    with open(out, "w") as f:
        f.write("\n".join(s) + "\n")
    print("wolfdata: %s: waits for the program; %d CRC lines to compare" % (out, len(lines)))


def compare(data, log):
    want = crc_lines(data)
    try:
        with open(log, "rb") as f:
            text = f.read().decode("latin-1")
    except OSError as e:
        raise SystemExit("wolfdata: no transcript: %s" % e)
    kinds = re.compile(r"s3: (vswap|page|map|chunk) ")
    got = [l.strip() for l in text.replace("\r", "\n").split("\n")]
    got = [l[l.index("s3: "):] for l in got if "s3: " in l]
    got = [l for l in got if kinds.match(l)]
    bad = 0
    for i in range(max(len(want), len(got))):
        w = want[i] if i < len(want) else "(nothing)"
        g = got[i] if i < len(got) else "(nothing)"
        if w != g:
            bad += 1
            if bad <= 10:
                print("compare: line %d: card %r, host %r" % (i + 1, g, w))
    kinds_seen = {}
    for l in want:
        k = l.split()[1]
        kinds_seen[k] = kinds_seen.get(k, 0) + 1
    if len(set(want[1:])) < 2:
        print("compare: FAIL: the host's CRCs don't differ, so they compare nothing")
        return 1
    if bad:
        print("compare: FAIL: %d of %d lines differ" % (bad, len(want)))
        return 1
    print("compare: OK: %d lines match (%s)" % (len(want), ", ".join("%d %s" % (v, k) for k, v in kinds_seen.items())))
    return 0


def sums(data):
    for name in FILES + ["WOLF3D.EXE"]:
        fn = name if "." in name else name + EXT
        try:
            b = open(os.path.join(data, fn), "rb").read()
        except OSError as e:
            raise SystemExit("wolfdata: no game data: %s" % e)
        print("| `%s` | %s | `%s` | `%s` |" % (fn, format(len(b), ","), hashlib.md5(b).hexdigest(),
                                             hashlib.sha256(b).hexdigest()))


def main(argv):
    if len(argv) < 3 or argv[1] not in ("check", "crcs", "mktest", "compare", "sums") \
            or len(argv) != (4 if argv[1] in ("mktest", "compare") else 3):
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    cmd, data = argv[1], argv[2]
    if cmd == "check":
        ev, bad = check(data)
        for l in ev:
            print("ok   " + l)
        for l in bad:
            print("BAD  " + l)
        print("wolfdata: %s" % ("the layout is the source release's .WL6 (v1.4): every count and offset matches" if not bad
                                else "FAIL: the layout isn't the source release's"))
        return 1 if bad else 0
    if cmd == "crcs":
        print("\n".join(crc_lines(data)))
        return 0
    if cmd == "mktest":
        mktest(data, argv[3])
        return 0
    if cmd == "compare":
        return compare(data, argv[3])
    sums(data)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
