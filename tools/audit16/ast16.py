"""ast16: where id's 16-bit arithmetic gives the host a different answer from the card's (docs/w1-audit.md).

    clang ... -Xclang -ast-dump=json FILE | python3 ast16.py

The host build compiles id's code with its int and unsigned rewritten to int16_t and uint16_t (tools/host16.py), so
stores and sizes are the card's. What the rewrite can't change is C's promotion: on the host a 16-bit value is
widened to a 32-bit int before any arithmetic, and on the card (int 16 bits) it isn't. The two agree wherever the
result is cut back to 16 bits; they can differ where it isn't. This walks clang's syntax tree of the host build's
rewritten files, works out each expression's type as the card's compiler would (int 16 bits, long 32, unsigned int
not promoted), and reports two kinds:

  wide:  a '+', '-', '*' or '<<' whose operands are 16 bits on the card, done in 16 bits there and in 32 here, and
         whose value is then used without being cut to 16 bits: compared, divided, shifted right, widened to a long,
         used as an index or a condition, or passed where a long is wanted. Its value differs if it overflows 16 bits.
  sign:  a comparison, '/', '%' or '>>' that the card does unsigned (one operand an unsigned int, the other a
         16-bit signed value or a result that may be negative) and the host does signed. It differs if the signed
         side is negative.

Each finding is printed "FILE:LINE:COL: KIND: what", FILE as id's (WOLFSRC/...). A macro is reported where it is used.
Constant expressions are left out (the compiler folds them the same way on both).
"""
import json
import sys

ARITH = ("+", "-", "*", "<<")
CHAIN = ("+", "-", "*", "<<", "&", "|", "^")
SIGNOPS = ("<", ">", "<=", ">=", "==", "!=", "/", "%", ">>")
S16, U16, S32, U32 = (16, True), (16, False), (32, True), (32, False)

T32S = ("int32_t", "long", "fixed", "long int")
T32U = ("uint32_t", "longword", "unsigned long", "unsigned long int")


def types(n):
    t = n.get("type") or {}
    return t.get("qualType", ""), t.get("desugaredQualType") or t.get("qualType", "")


def leaftype(q, d):
    """The card's type for a host type, by its spelling: (bits, signed), or None if not an integer"""
    if "*" in q or "[" in q or "(" in q:
        return None
    if q in T32S or d in ("long", "long long"):
        return S32
    if q in T32U or d in ("unsigned long", "unsigned long long"):
        return U32
    if d == "short" or q == "int16_t":
        return S16
    if d == "unsigned short" or q in ("uint16_t", "word"):
        return U16
    if d in ("char", "signed char", "unsigned char", "_Bool") or d.startswith("enum ") or q in ("byte", "boolean"):
        return (8, d == "signed char")
    if d == "int":
        return S32 if q != "int" else S16       # a plain int on the host here is a promotion or a literal
    if d == "unsigned int":
        return U32 if q != "unsigned int" else U16
    return None


def promote(t):
    if t is None:
        return None
    return S16 if t[0] < 16 else t


def usual(a, b):
    a, b = promote(a), promote(b)
    if a is None or b is None:
        return None
    if a[0] == 32 or b[0] == 32:
        if (a[0] == 32 and not a[1]) or (b[0] == 32 and not b[1]):
            return U32
        return S32
    return S16 if a[1] and b[1] else U16


def inner(n):
    return n.get("inner") or []


def strip(n):
    while n.get("kind") == "ParenExpr" and inner(n):
        n = inner(n)[0]
    return n


def isconst(n):
    k = n.get("kind")
    if k in ("IntegerLiteral", "CharacterLiteral", "UnaryExprOrTypeTraitExpr"):
        return True
    if k == "DeclRefExpr":
        return (n.get("referencedDecl") or {}).get("kind") == "EnumConstantDecl"
    ch = inner(n)
    return bool(ch) and k not in ("CallExpr", "MemberExpr", "ArraySubscriptExpr", "DeclRefExpr") \
        and all(isconst(c) for c in ch)


def literal(n):
    n = strip(n)
    if n.get("kind") == "IntegerLiteral":
        try:
            return int(n.get("value"))
        except (TypeError, ValueError):
            return None
    return None


class Card:
    """The card's type of each expression, worked out bottom up"""

    def __init__(self):
        self.memo = {}

    def of(self, n):
        i = n.get("id")
        if i in self.memo:
            return self.memo[i]
        t = self.calc(n)
        self.memo[i] = t
        return t

    def calc(self, n):
        k = n.get("kind")
        q, d = types(n)
        if k == "ParenExpr" and inner(n):
            return self.of(inner(n)[0])
        if k == "IntegerLiteral":
            v = literal(n)
            if d in ("long", "unsigned long"):
                return U32 if d.startswith("unsigned") else S32
            if v is None:
                return S16
            if v <= 0x7fff:
                return S16
            if v <= 0xffff and d == "unsigned int":
                return U16
            return S32
        if k in ("CharacterLiteral", "UnaryExprOrTypeTraitExpr"):
            return S16
        if k == "ImplicitCastExpr" and n.get("castKind") in ("IntegralCast", "IntegralToBoolean") and inner(n):
            src = self.of(inner(n)[0])
            if q in ("int", "unsigned int") and src is not None and src[0] <= 16:
                return promote(src)
            return leaftype(q, d)
        if k == "ImplicitCastExpr" and n.get("castKind") in ("LValueToRValue", "NoOp") and inner(n):
            return self.of(inner(n)[0])
        if k == "BinaryOperator":
            op = n.get("opcode")
            ch = inner(n)
            if op in ("<", ">", "<=", ">=", "==", "!=", "&&", "||"):
                return S16
            if op in ("<<", ">>"):
                return promote(self.of(ch[0])) if ch else None
            if op == ",":
                return self.of(ch[-1]) if ch else None
            if op == "=":
                return self.of(ch[0]) if ch else None
            if len(ch) == 2:
                return usual(self.of(ch[0]), self.of(ch[1]))
        if k == "UnaryOperator" and inner(n):
            op = n.get("opcode")
            if op in ("-", "~", "+"):
                return promote(self.of(inner(n)[0]))
            if op == "!":
                return S16
        if k == "ConditionalOperator" and len(inner(n)) == 3:
            return usual(self.of(inner(n)[1]), self.of(inner(n)[2]))
        return leaftype(q, d)


class Where:
    """clang's JSON leaves out a location's file and line when they are the last ones it wrote, so every location is
    read in the order clang wrote them. In a macro the expansion is where the code is used."""

    def __init__(self):
        self.f, self.l, self.c = "", 0, 0

    def read(self, loc):
        if not loc:
            return None
        if "spellingLoc" in loc or "expansionLoc" in loc:
            self.read(loc.get("spellingLoc"))
            return self.read(loc.get("expansionLoc"))
        if "file" in loc:
            self.f = loc["file"]
        if "line" in loc:
            self.l = loc["line"]
        if "col" in loc:
            self.c = loc["col"]
        return (self.f, self.l, self.c)


def hostwide(n):
    """Is the operation done at 32 bits or more on the host?"""
    q, d = types(n)
    return d in ("int", "unsigned int", "long", "unsigned long")


def nonneg_leaf(n, card):
    """A value the host holds non-negative and the same as the card: an unsigned 16-bit or narrower value, read
    as it is, or a non-negative constant"""
    n = strip(n)
    while n.get("kind") == "ImplicitCastExpr" and inner(n):
        n = strip(inner(n)[0])
    v = literal(n)
    if v is not None:
        return v >= 0
    if n.get("kind") == "DeclRefExpr" and (n.get("referencedDecl") or {}).get("kind") == "EnumConstantDecl":
        return True                             # id's enum constants are all non-negative but sd's -1, a literal
    if isconst(n):
        return False
    t = card.of(n)
    return t is not None and t[0] <= 16 and not t[1] and n.get("kind") in (
        "DeclRefExpr", "MemberExpr", "ArraySubscriptExpr", "CallExpr", "UnaryOperator")


def walk(n, w, card, parents, out):
    at = w.read(n.get("loc"))
    rng = n.get("range") or {}
    begin = w.read(rng.get("begin"))
    w.read(rng.get("end"))
    at = begin or at
    k = n.get("kind")
    if at and "/src/" in at[0] and not at[0].endswith(".h") and k == "BinaryOperator":
        op = n.get("opcode")
        ct = card.of(n)
        if op in ARITH and ct is not None and ct[0] == 16 and hostwide(n) and not isconst(n):
            use = wide_use(n, parents, card)
            if use:
                out.append((at, "wide", "'%s' of 16-bit values on the card, 32-bit here, then %s" % (op, use)))
        if op in SIGNOPS and len(inner(n)) == 2:
            a, b = inner(n)
            ta, tb = promote(card.of(a)), promote(card.of(b))
            if op in (">>",):
                cu = ta == U16
                risky = cu and not nonneg_leaf(a, card)
            else:
                cu = usual(ta, tb) == U16
                risky = cu and not (nonneg_leaf(a, card) and nonneg_leaf(b, card))
            if risky and not isconst(n):
                out.append((at, "sign", "'%s' unsigned on the card, signed here" % op))
    parents.append(n)
    for c in inner(n):
        walk(c, w, card, parents, out)
    parents.pop()


def wide_use(n, parents, card):
    """How the value of n is used, if not cut back to 16 bits; None if it is"""
    child = n
    for p in reversed(parents):
        k = p.get("kind")
        if k == "ParenExpr":
            child = p
            continue
        q, d = types(p)
        if k in ("ImplicitCastExpr", "CStyleCastExpr"):
            t = leaftype(q, d)
            if t is not None and t[0] <= 16 and p.get("castKind") == "IntegralCast":
                return None                     # stored or cast to 16 bits or fewer: the same on both
            if t is not None and t[0] == 32 and q not in ("int", "unsigned int"):
                return "widened to a long"
            if p.get("castKind") == "IntegralToBoolean":
                return "used as a condition"
            child = p
            continue
        if k == "BinaryOperator":
            op = p.get("opcode")
            if op in CHAIN and card.of(p) is not None and card.of(p)[0] == 16:
                if op == "&" and any(literal(c) is not None and 0 <= literal(c) <= 0xffff for c in inner(p)):
                    return None                 # masked to 16 bits or fewer
                if op == "<<" and inner(p) and inner(p)[1] is child:
                    return "used as a shift count"
                child = p
                continue
            if op == "=":
                t = card.of(inner(p)[0]) if inner(p) else None
                return "stored in a long" if t is not None and t[0] == 32 else None
            if op == ",":
                return None
            if op in ("&&", "||"):
                return "used as a condition"
            return "used by '%s'" % op
        if k == "CompoundAssignOperator":
            return None if leaftype(*types(p)) and leaftype(*types(p))[0] <= 16 else "added into a long"
        if k == "ArraySubscriptExpr":
            return "used as an index"
        if k in ("IfStmt", "WhileStmt", "DoStmt", "ForStmt", "ConditionalOperator"):
            return "used as a condition"
        if k == "CallExpr":
            return "passed to a function"
        if k == "ReturnStmt":
            return "returned"
        if k == "UnaryOperator":
            if p.get("opcode") in ("-", "~"):
                child = p
                continue
            return "used by unary '%s'" % p.get("opcode")
        if k == "VarDecl":
            t = leaftype(*types(p))
            return "stored in a long" if t is not None and t[0] == 32 else None
        if k in ("CompoundStmt", "CaseStmt", "DefaultStmt"):
            return None
        return "used by %s" % k
    return None


def main():
    sys.setrecursionlimit(200000)
    tree = json.load(sys.stdin)
    out = []
    walk(tree, Where(), Card(), [], out)
    seen = set()
    for (f, l, c), kind, msg in out:
        f = "WOLFSRC/" + f.rsplit("/", 1)[-1]
        if (f, l, c, kind) in seen:
            continue
        seen.add((f, l, c, kind))
        print("%s:%d:%d: %s: %s" % (f, l, c, kind, msg))
    print("ast16: checked", file=sys.stderr)


if __name__ == "__main__":
    main()
