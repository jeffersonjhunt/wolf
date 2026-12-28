"""oo2link: links the port for the OO-2 from oocc's assembly, each file's code in a code bank of its own choosing.

    python3 -I tools/oo2link.py [--fartext "NAME ..."] SDK OUT.816 STACK WORKDIR "LIB.lib ..." FILE.s...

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

--fartext names files (by base name, without .s: the Makefile's OO2FARTEXT, the card tests') whose string literals
leave the data bank for the file's own code bank (W6, #15: the owner's decisions on the plan in comment 10200). oocc
puts every literal in RODATA, in the one data bank, and has no way to place constant data elsewhere (1.14 refuses
`__far` on an object, and `#pragma rodata-name` data is still read through DBR). A literal is oocc's `Sxxxx` label
and its `.byte` lines; it is moved to the end of the file's CODE, and so to its bank, only if every use of it, and of
each alias oocc makes for a tail of it (`S0041 := S003A+296`), carries the bank: the pair `ldx #^(S)` and
`lda #.loword(S)` on adjacent lines (a 24-bit pointer in A and X, as printf takes it: every pointer is 24 bits in
LARGE), or a `.faraddr S` in a table. Any other use, such as `adc #.loword(S)` and a read through DBR, would read
the data bank, so it fails the link, by the file, its line and the use. A bank that holds a file with moved text
keeps its last byte free, so no literal includes it (oocc's ABI 9.3). Prints the bytes moved, a record.
A pair whose first line carries a branch label (`Lxxxx:\tldx #^(S)`) is refused today. Such pairs occur in other
files (WL_MENU, main and others), not in the three listed; the pull request that adds such a file to OO2FARTEXT allows
the label on the pair's first line only, never on its second (review F2 on #15).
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
LITERAL = re.compile(r'^(S[0-9A-F]{4}):\n(?:\t\.byte\t[^\n]*\n)+', re.M)
SEGMENT = re.compile(r'^\.segment\t"(\w+)"\n', re.M)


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


def faruses(path, lines, name, seen):
    """Fails unless every use of the literal (or alias) name carries its bank (the docstring); follows aliases"""
    use = re.compile(r'\b%s\b' % name)
    arg = r'%s(?:\+\d+)?' % name
    pair = (re.compile(r'^\tldx     #\^\((%s)\)$' % arg), re.compile(r'^\tlda     #\.loword\((%s)\)$' % arg))
    for i, line in enumerate(lines):
        if not use.search(line) or line.startswith(name + ":") or line.startswith(name + "\t:="):
            continue
        if re.match(r'^\t\.faraddr\t%s$' % arg, line):
            continue
        m = re.match(r'^(S[0-9A-F]{4})\t:=\t%s$' % arg, line)
        if m:
            if m.group(1) not in seen:
                seen.add(m.group(1))
                faruses(path, lines, m.group(1), seen)
            continue
        ok = False
        for a, b in (pair, pair[::-1]):
            m = a.match(line)
            if m:
                for j in (i - 1, i + 1):
                    n = b.match(lines[j]) if 0 <= j < len(lines) else None
                    if n and n.group(1) == m.group(1):
                        ok = True
        if not ok:
            print("oo2link: %s:%d: %s is used as `%s`, not as a 24-bit address: its text can't leave the data bank"
                  % (path, i + 1, name, line.strip()), file=sys.stderr)
            sys.exit(1)


def fartext(path, text):
    """The file with its string literals moved from RODATA to the end of its CODE, and the bytes moved (the
    docstring)"""
    lines = text.split("\n")
    moved = []
    out = []
    last = 0
    segs = list(SEGMENT.finditer(text))
    for k, s in enumerate(segs):
        end = segs[k + 1].start() if k + 1 < len(segs) else len(text)
        if s.group(1) != "RODATA":
            continue
        for m in LITERAL.finditer(text, s.end(), end):
            faruses(path, lines, m.group(1), {m.group(1)})
            out.append(text[last:m.start()])
            moved.append(m.group(0))
            last = m.end()
    if not moved:
        return text, 0
    out.append(text[last:])
    size = sum(len(re.findall(r'\$[0-9A-F]{2}', b)) for b in moved)
    return "".join(out) + '\n.segment\t"CODE"\n\n' + "".join(moved), size


def pack(sizes, far, first):
    """Each file's bank, largest first, into the first bank with room ({file: bank}), or the file that fits none. A
    bank holding a file of far (moved text) keeps its last byte free (the docstring)."""
    fill = {b: 0 for b in BANKS}
    hasfar = set()
    where = {}
    for s in sorted(sizes, key=lambda s: (-sizes[s], s)):
        for b in BANKS:
            room = (first if b == "CODE" else BANK) - (1 if s in far or b in hasfar else 0)
            if fill[b] + sizes[s] <= room:
                fill[b] += sizes[s]
                where[s] = b
                if s in far:
                    hasfar.add(b)
                break
        else:
            return None, s, fill
    return where, None, fill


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
    far = set()
    if len(argv) > 2 and argv[1] == "--fartext":
        far = set(argv[2].split())
        argv = argv[:1] + argv[3:]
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
    unknown = far - {os.path.basename(s)[:-2] for s in sources}
    if unknown:
        print("oo2link: --fartext names %s, which no FILE.s is" % " ".join(sorted(unknown)), file=sys.stderr)
        return 1
    texts = {}
    farfiles = set()
    moved = 0
    sizes = {}
    for s in sources:  # each file's text as it is linked, measured as it is linked
        text = norcsid(s, open(s, encoding="latin-1").read())
        if os.path.basename(s)[:-2] in far:
            text, n = fartext(s, text)
            moved += n
            farfiles.add(s)
        texts[s] = text
        banked = os.path.join(work, os.path.basename(s))
        open(banked, "w", encoding="latin-1").write(text)
        probe = banked[:-2] + ".probe.o"
        run([ca65, "-o", probe, banked])
        sizes[s] = codesize(sdk, probe)
        os.remove(probe)
    where, misfit, fill = pack(sizes, farfiles, first)
    if misfit:
        print("oo2link: %s's %d bytes of code fit no bank" % (misfit, sizes[misfit]), file=sys.stderr)
        return 1
    objs = []
    for s in sources:
        text = texts[s]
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
    if far:
        print("oo2link: %d bytes of text moved to the code banks, from %s" % (
            moved, ", ".join(sorted(os.path.basename(s) for s in farfiles))))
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
