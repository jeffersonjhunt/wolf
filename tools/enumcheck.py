"""enumcheck: oocc and the host compiler agree on each of id's enum types' size and signedness (H7, #11).

    python3 -I tools/enumcheck.py gen WL_DEF.i OUT.c          the check's C file, from id's headers preprocessed
    python3 -I tools/enumcheck.py compare OUT.c OOCC.s HOST    oocc's answers (its assembly) against the host's

The host build gives id's enums oocc's layout with -fshort-enums (the owner's decision 4 on #6): an enum is as small
as its values fit, and signed only if one of them is negative (activetype's ac_badobject = -1). This checks that
the two compilers agree, type by type, rather than pinning what either does.

gen reads WL_DEF.H as the host preprocesses it (it includes all of id's headers) and finds every enum type id's
code can name: each typedef of an enum, each tagged enum, and each struct member declared with an enum of its own
(doorobj_t's action). It writes OUT.c, which includes borland.h and WL_DEF.H and holds one array, two bytes a type:
its sizeof, and whether (T)-1 is below 0 (for a struct's member, only its size: C89 can't name its type). A comment
line before the array names the types in order.

compare reads the array's bytes from oocc's assembly of OUT.c (it is compiled only, never run: the OO-2 isn't
here), runs HOST (OUT.c built by the host compiler with -DOO2_ENUMMAIN, which prints the same bytes), and fails on
any type where the two differ, naming it, or if the two lists aren't the same length or are empty, or if every
type is signed or every type unsigned (a compare that couldn't see a difference). Standard
library only.
"""
import re
import subprocess
import sys

TOKEN = re.compile(r"[A-Za-z_]\w*|\d\w*|\S")


def types(text):
    """[(C expression for sizeof's operand, has a signedness, label)] for each enum type in the preprocessed text"""
    text = "\n".join(l for l in text.split("\n") if not l.startswith("#"))
    t = TOKEN.findall(text)
    out, seen = [], set()

    def close(i):
        """the index of the } that closes the { at i"""
        d = 0
        for k in range(i, len(t)):
            d += {"{": 1, "}": -1}.get(t[k], 0)
            if d == 0:
                return k
        raise ValueError("unbalanced braces")

    def add(expr, signed, label):
        if label not in seen:
            seen.add(label)
            out.append((expr, signed, label))

    i = 0
    while i < len(t):
        if t[i] == "typedef" and i + 1 < len(t) and t[i + 1] in ("struct", "union"):
            j = i + 2
            if t[j] != "{":
                j += 1
            if t[j] == "{":
                k = close(j)
                name = t[k + 1]
                # members of the struct with an enum of their own: enum { ... } field;
                m = j + 1
                while m < k:
                    if t[m] == "enum" and t[m + 1] == "{":
                        e = close(m + 1)
                        if re.match(r"[A-Za-z_]\w*$", t[e + 1]):
                            add("((%s *)0)->%s" % (name, t[e + 1]), False, "%s.%s" % (name, t[e + 1]))
                        m = e
                    m += 1
        if t[i] == "enum":
            j = i + 1
            tag = None
            if re.match(r"[A-Za-z_]\w*$", t[j]):
                tag, j = t[j], j + 1
            if t[j] == "{":
                k = close(j)
                if i > 0 and t[i - 1] == "typedef" and re.match(r"[A-Za-z_]\w*$", t[k + 1]):
                    add(t[k + 1], True, t[k + 1])
                elif tag:
                    add("enum " + tag, True, "enum " + tag)
        i += 1
    return out


def gen(src, dst):
    ts = types(open(src, encoding="latin-1").read())
    if not ts:
        sys.exit("enumcheck: no enum types found in %s" % src)
    with open(dst, "w") as f:
        f.write("/* Made by tools/enumcheck.py from id's headers: each enum type's size and signedness. */\n")
        f.write('#include "borland.h"\n#include "WL_DEF.H"\n\n')
        f.write("/* enumcheck: %s */\n" % " | ".join(label for _, _, label in ts))
        f.write("const unsigned char oo2_enums[%d] = {\n" % (2 * len(ts)))
        for expr, signed, label in ts:
            f.write("\tsizeof (%s), %s,\n" % (expr, "(%s)-1 < 0" % expr if signed else "2"))
        f.write("};\n\n#ifdef OO2_ENUMMAIN\nint main (void)\n{\n\tunsigned i;\n\n"
                "\tfor (i = 0; i < sizeof oo2_enums; i++)\n\t\tprintf (\"%u\\n\", oo2_enums[i]);\n\treturn 0;\n}\n#endif\n")
    print("enumcheck: %d enum types in %s" % (len(ts), dst))


def oocc_bytes(asm):
    """the bytes of oo2_enums in cc65's assembly"""
    lines = open(asm, encoding="latin-1").read().split("\n")
    try:
        i = next(n for n, l in enumerate(lines) if re.match(r"_oo2_enums:", l.strip()))
    except StopIteration:
        sys.exit("enumcheck: no _oo2_enums in %s" % asm)
    out = []
    for l in lines[i + 1:]:
        m = re.match(r"\s*\.byte\s+(.*)$", l)
        if not m:
            break
        for v in m.group(1).split(","):
            v = v.strip()
            out.append(int(v[1:], 16) if v.startswith("$") else int(v))
    return out


def compare(c, asm, host):
    m = re.search(r"/\* enumcheck: (.*) \*/", open(c, encoding="latin-1").read())
    if not m:
        sys.exit("enumcheck: %s has no list of types" % c)
    labels = m.group(1).split(" | ")
    card = oocc_bytes(asm)
    p = subprocess.run([host], capture_output=True, text=True)
    if p.returncode:
        sys.exit("enumcheck: %s failed: %s" % (host, p.stderr.strip()))
    here = [int(v) for v in p.stdout.split()]
    if not labels or len(card) != 2 * len(labels) or len(here) != 2 * len(labels):
        print("enumcheck: %d types, but oocc gave %d bytes and the host %d" % (len(labels), len(card), len(here)))
        return 1
    bad = 0
    for n, label in enumerate(labels):
        a, b = card[2 * n:2 * n + 2], here[2 * n:2 * n + 2]
        if a != b:
            what = lambda v: "%d byte%s, %s" % (v[0], "s" if v[0] != 1 else "", {0: "unsigned", 1: "signed", 2: "(a member)"}[v[1]])
            print("enumcheck: %s: oocc %s, the host %s" % (label, what(a), what(b)))
            bad += 1
    sizes = sorted(set(card[0::2]))
    signed = sum(1 for v in card[1::2] if v == 1)
    if len(set(v for v in card[1::2] if v != 2)) < 2:
        print("enumcheck: every type's signedness is the same, so the compare can't tell signed from unsigned")
        bad += 1
    print("enumcheck: %d enum types, %d differ (oocc's sizes %s; %d signed)"
          % (len(labels), bad, ", ".join(map(str, sizes)), signed))
    return 1 if bad else 0


def main(argv):
    if len(argv) == 4 and argv[1] == "gen":
        gen(argv[2], argv[3])
        return 0
    if len(argv) == 5 and argv[1] == "compare":
        return compare(argv[2], argv[3], argv[4])
    print(__doc__.split("\n\n")[1], file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
