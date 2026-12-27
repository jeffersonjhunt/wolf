"""oo2link: links the port for the OO-2 from oocc's assembly, each file's code in a code bank of its own choosing.

    python3 -I tools/oo2link.py SDK OUT.816 STACK WORKDIR "LIB.lib ..." FILE.s...

DOOM's tools/oo2link.py (the DOOM port's D2), reused as it is but for the libraries, which are an argument here
(this port links oogs.lib and os.lib), the first bank's room, kept for the CODE of every library named, and the
check for two files of one name (review C3 on #13).

id's code is about 140 KB, and oodos.cfg gives a program CODE and CODE2 to CODE14, 64 KB each. cc65 puts every
file's code in CODE, so this assembles each file once to measure its code, packs the files into the banks (largest
first, into the first bank with room), renames each file's CODE segment to its bank's, assembles it again, and links
with cl65. Each file is worked on in WORKDIR by its base name, so two files of one name fail, by name. A file's
code is never split: a file bigger than a bank fails, by name. The first bank keeps room for
crt0's STARTUP and for all the CODE of the libraries named (os.lib's OODOS wrappers link into CODE, as many as are
used; oodos.lib is in LIBCODE, OOGS in LIBCODE2). Prints each bank's fill and the data segment's size, from the map.

DOOM's files each carry an RCS version string, `static const char rcsid[]`, that nothing reads; oocc still puts it
in RODATA, in the one 64 KB data bank. Each is left out (DOOM's D10), the label and its bytes, only where the file
has no other use of the name (otherwise it fails). Wolfenstein's files have none, so this does nothing here.
"""
import os
import re
import subprocess
import sys

BANK = 0x10000
STARTUP = 0x100  # crt0's STARTUP, 43 bytes in SDK 0.2.0, shares the first bank
BANKS = ["CODE"] + ["CODE%d" % n for n in range(2, 15)]
SEG = re.compile(r'^(\s*\.segment\s+)"CODE"', re.M)
RCSID = re.compile(r'^_rcsid:\n(?:\t\.byte\t[^\n]*\n)+', re.M)


def norcsid(path, text):
    """The file without id's unread rcsid string (the docstring)"""
    m = RCSID.search(text)
    if not m:
        return text
    text = text[:m.start()] + text[m.end():]
    if "_rcsid" in text:
        print("oo2link: %s uses _rcsid: it can't be left out" % path, file=sys.stderr)
        sys.exit(1)
    return text


def run(cmd):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode:
        sys.stderr.write("oo2link: %s failed:\n%s%s" % (os.path.basename(cmd[0]), p.stdout, p.stderr))
        sys.exit(1)
    return p.stdout


def codesize(sdk, obj):
    for line in run([os.path.join(sdk, "bin", "od65"), "--dump-segsize", obj]).splitlines():
        m = re.match(r"\s*CODE:\s+(\d+)", line)
        if m:
            return int(m.group(1))
    return 0


def libcode(sdk, lib, work):
    """The CODE bytes of every module in an SDK library: os.lib's OODOS wrappers link into CODE, as many as are used,
    so the first bank keeps room for all of them. A library with none (OOGS's is in LIBCODE2) keeps none."""
    ar65 = os.path.join(sdk, "bin", "ar65")
    path = os.path.join(sdk, "lib", lib)
    mods = run([ar65, "t", path]).split()
    tmp = os.path.join(work, "lib", lib)
    os.makedirs(tmp, exist_ok=True)
    subprocess.run([ar65, "x", path] + mods, cwd=tmp, capture_output=True)
    total = 0
    for m in mods:
        total += codesize(sdk, os.path.join(tmp, m))
    if not mods:
        print("oo2link: no modules found in %s" % path, file=sys.stderr)
        sys.exit(1)
    return total


def main(argv):
    if len(argv) < 7:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    sdk, out, stack, work, libs, sources = argv[1], argv[2], argv[3], argv[4], argv[5].split(), argv[6:]
    ca65 = os.path.join(sdk, "bin", "ca65")
    os.makedirs(work, exist_ok=True)
    first = BANK - STARTUP - sum(libcode(sdk, lib, work) for lib in libs)
    seen = {}
    for s in sources:  # each is copied into WORKDIR by its base name: two of one name would overwrite each other
        b = os.path.basename(s)
        if b in seen:
            print("oo2link: %s and %s have the same name, %s: rename one" % (seen[b], s, b), file=sys.stderr)
            return 1
        seen[b] = s
    sizes = {}
    for s in sources:
        probe = os.path.join(work, os.path.basename(s)[:-2] + ".probe.o")
        run([ca65, "-o", probe, s])
        sizes[s] = codesize(sdk, probe)
        os.remove(probe)
    fill = {b: 0 for b in BANKS}
    where = {}
    for s in sorted(sources, key=lambda s: (-sizes[s], s)):
        for b in BANKS:
            if fill[b] + sizes[s] <= (first if b == "CODE" else BANK):
                fill[b] += sizes[s]
                where[s] = b
                break
        else:
            print("oo2link: %s's %d bytes of code fit no bank" % (s, sizes[s]), file=sys.stderr)
            return 1
    objs = []
    for s in sources:
        text = norcsid(s, open(s, encoding="latin-1").read())
        if where[s] != "CODE":
            text = SEG.sub(r'\1"%s"' % where[s], text)
        banked = os.path.join(work, os.path.basename(s))
        open(banked, "w", encoding="latin-1").write(text)
        obj = banked[:-2] + ".o"
        run([ca65, "-o", obj, banked])
        objs.append(obj)
    base = out[:-4]
    run([os.path.join(sdk, "bin", "cl65"), "-t", "oodos", "--stack-size", stack, "-m", base + ".map",
         "-Ln", base + ".lbl", "-o", out] + objs + libs)
    used = [b for b in BANKS if fill[b]]
    print("oo2link: %s: %d files, %d bytes of code in %d banks (%s)" % (
        out, len(sources), sum(sizes.values()), len(used),
        ", ".join("%s %d" % (b, fill[b]) for b in used)))
    for line in open(base + ".map", encoding="latin-1"):
        m = re.match(r"(DATA|LIBCODE|LIBCODE2)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})", line)
        if m:
            print("oo2link: %s %d bytes" % (m.group(1), int(m.group(4), 16)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
