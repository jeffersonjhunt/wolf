"""host16.py: id's C with oocc's widths, for the host build (docs/w1-host-plan.md, section 1, option 4).

    python3 -I tools/host16.py rewrite OUT FILE...   copy each of id's FILEs into the folder OUT, rewritten
    python3 -I tools/host16.py check ORIG NEW        exit 1 unless NEW is ORIG with only the type names changed

id's code is written for Borland's widths, as oocc's are: int and unsigned 16 bits, long 32. The host (64-bit)
has int 32 and long 64. The rewrite replaces each run of type keywords in id's code (outside comments, strings and
character constants) by the fixed-width type it means there:

    int, signed, signed int, short, short int, signed short (int)   ->  int16_t
    unsigned, unsigned int, unsigned short (int)                    ->  uint16_t
    long, long int, signed long (int)                               ->  int32_t
    unsigned long, unsigned long int                                ->  uint32_t

A run with char in it is left alone (plain char is unsigned on both: -funsigned-char, the owner's decision 2 on
#6), and so is everything else: id's files are otherwise copied byte for byte. The rewritten files are made at
build time into build/, never committed. check is the test of the rewrite: it maps NEW's four type names back
and compares the result with ORIG, word for word, so it fails on any other change. Standard library only.
"""
import os
import re
import sys

KEYWORDS = {"int", "unsigned", "signed", "long", "short", "char"}

# One C token at a time: comments, strings and character constants are passed over whole.
TOKEN = re.compile(r"""
    (?P<comment>/\*.*?\*/|//[^\n]*)
  | (?P<string>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
  | (?P<word>[A-Za-z_][A-Za-z_0-9]*)
  | (?P<space>\s+)
  | (?P<other>.)
""", re.S | re.X)


def mapped(words):
    """The fixed-width type a run of type keywords means, or None to leave it."""
    s = set(words)
    if "char" in s:
        return None
    n = {w: words.count(w) for w in s}
    if n.get("long", 0) > 1 or any(n[w] > 1 for w in s if w != "long"):
        raise ValueError("an odd run of type keywords: %s" % " ".join(words))
    uns = "unsigned" in s
    if "long" in s:
        return "uint32_t" if uns else "int32_t"
    return "uint16_t" if uns else "int16_t"


def rewrite(text):
    out = []
    run = []          # the type keywords of the current run
    inner = []        # the text of the run, keywords and what is between them
    gap = []          # the space and comments since the run's last keyword

    def end():
        t = mapped(run)
        if t:
            out.append(t)
            out.extend(g for g in inner if g.startswith("/"))   # a comment inside the run is kept
        else:
            out.extend(inner)
        out.extend(gap)

    for m in TOKEN.finditer(text):
        kind = m.lastgroup
        if kind == "word" and m.group() in KEYWORDS:
            run.append(m.group())
            inner.extend(gap)
            inner.append(m.group())
            gap = []
            continue
        if run and kind in ("space", "comment"):
            gap.append(m.group())
            continue
        if run:
            end()
            run, inner, gap = [], [], []
        out.append(m.group())
    if run:
        end()
    return "".join(out)


def read(path):
    with open(path, "rb") as f:
        return f.read().decode("latin-1")


def tokens(text):
    return [m.group() for m in TOKEN.finditer(text) if m.lastgroup != "space"]


def canon(toks):
    """The tokens (comments and strings kept, space dropped) with each run of type keywords made canonical."""
    out = []
    i = 0
    while i < len(toks):
        if toks[i] in KEYWORDS:
            j = i
            while j < len(toks) and toks[j] in KEYWORDS:
                j += 1
            run = toks[i:j]
            if "char" in run:
                out.extend(run)
            else:
                s = set(run)
                out.append(("unsigned " if "unsigned" in s else "") + ("long" if "long" in s else "int"))
            i = j
        else:
            out.append(toks[i])
            i += 1
    return out


BACK = {"int16_t": "int", "uint16_t": "unsigned int", "int32_t": "long", "uint32_t": "unsigned long"}


def check(orig, new):
    a = canon(tokens(read(orig)))
    b = []
    for t in tokens(read(new)):
        b.extend(BACK[t].split() if t in BACK else [t])
    b = canon(b)
    if a != b:
        for i, (x, y) in enumerate(zip(a, b)):
            if x != y:
                sys.exit("host16: %s differs from %s at token %d: %r, not %r" % (new, orig, i, y, x))
        sys.exit("host16: %s and %s differ in length" % (new, orig))
    if re.search(r"\b(?:u?int(?:16|32)_t)\b", read(orig)):
        sys.exit("host16: %s already names a fixed-width type: check can't tell" % orig)


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "rewrite":
        out = sys.argv[2]
        os.makedirs(out, exist_ok=True)
        for path in sys.argv[3:]:
            text = read(path)
            try:
                new = rewrite(text)
            except ValueError as e:
                sys.exit("host16: %s: %s" % (path, e))
            with open(os.path.join(out, os.path.basename(path)), "wb") as f:
                f.write(new.encode("latin-1"))
    elif len(sys.argv) == 4 and sys.argv[1] == "check":
        check(sys.argv[2], sys.argv[3])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
