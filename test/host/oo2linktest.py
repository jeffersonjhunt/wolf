"""oo2linktest.py OO2LINK.PY: tools/oo2link.py's --fartext, on small files made here (W6, #15: the card tests' text
out of the data bank): the literals and their aliases move to the end of CODE with their bytes counted, the other
RODATA stays; each use that doesn't carry the bank fails, by the file and its line; and a bank holding moved text
keeps its last byte free. Exit 1 on any case that fails. Standard library only."""
import contextlib
import importlib.util
import io
import sys

HEAD = '.segment\t"RODATA"\n\n_widths:\n\t.word\t$0140\n'
LIT = 'S0001:\n\t.byte\t$61,$62,$00\nS0002:\n\t.byte\t$63,$00\n'
CODE = '.segment\t"CODE"\n\n'
PAIR = '\tldx     #^(%s)\n\tlda     #.loword(%s)\n'
fails = 0


def check(what, ok):
    global fails
    print("oo2linktest: %s: %s" % (what, "pass" if ok else "FAIL"))
    fails += not ok


def refused(link, text):
    """The --fartext step's message if it refuses the text, or None"""
    err = io.StringIO()
    try:
        with contextlib.redirect_stderr(err):
            link.fartext("t.s", text)
    except SystemExit as e:
        return err.getvalue() if e.code else None
    return None


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    spec = importlib.util.spec_from_file_location("oo2link", sys.argv[1])
    link = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(link)

    good = (HEAD + LIT + 'S0003\t:=\tS0001+1\n' + CODE + PAIR % ("S0001", "S0001") + '\tlda     #.loword(S0003)\n'
            '\tldx     #^(S0003)\n' + '.segment\t"RODATA"\n\n_names:\n\t.faraddr\tS0002\n')
    text, n = link.fartext("t.s", good)
    code = text[text.rindex('.segment\t"CODE"'):]
    check("5 bytes of two literals moved", n == 5)
    check("both after the last CODE", "S0001:" in code and "S0002:" in code)
    check("RODATA keeps the table and the pointers", "_widths:" in text.split(CODE)[0] and "_names:" in text)
    check("each literal once", text.count("S0001:") == 1 and text.count("S0002:") == 1)
    check("a file with no literal unchanged", link.fartext("t.s", HEAD + CODE) == (HEAD + CODE, 0))

    msg = refused(link, HEAD + LIT + CODE + '\tclc\n\tadc     #.loword(S0001)\n\ttay\n\tlda     a:$0000,y\n')
    check("a read through DBR refused, by file and line", msg is not None and "t.s:12: S0001" in msg)
    msg = refused(link, HEAD + LIT + CODE + '\tlda     #.loword(S0002)\n\tsta     r0\n')
    check("the low word alone refused", msg is not None and "S0002" in msg)
    msg = refused(link, HEAD + LIT + CODE + '\tldx     #^(S0001)\n\tlda     #.loword(S0002)\n')
    check("a pair of two literals refused", msg is not None)
    msg = refused(link, HEAD + LIT + 'S0004\t:=\tS0002+1\n' + CODE + '\tlda     a:S0004\n')
    check("an alias's read refused, by its name", msg is not None and "S0004" in msg)
    check("a pair, either order, passes", refused(link, HEAD + LIT + CODE + PAIR % ("S0001+1", "S0001+1")) is None)

    bank, first = link.BANK, link.BANK - 0x100
    where, misfit, _ = link.pack({"a": bank}, set(), first)
    check("a file of a whole bank fits without moved text", misfit is None and where["a"] == "CODE2")
    where, misfit, _ = link.pack({"a": bank}, {"a"}, first)
    check("with moved text, a whole bank's file fits none", misfit == "a")
    where, misfit, _ = link.pack({"a": bank - 1}, {"a"}, first)
    check("with moved text, a bank less a byte fits", misfit is None)
    where, misfit, _ = link.pack({"a": bank - 10, "b": 10}, {"b"}, bank)
    check("moved text doesn't take a full bank's last byte", misfit is None and where["a"] != where["b"])
    where, misfit, _ = link.pack({"a": bank - 11, "b": 10}, {"a"}, bank)
    check("a bank with moved text shares to its last byte less one", misfit is None and where["a"] == where["b"])
    print("oo2linktest: %d cases failed" % fails)
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
