"""buildertest.py: the gate's builder image is the reference's machine, and holds the audit's compiler (#72).

In a job on the runner the reference's runs and the 16-bit audit are made in place, in the image
tools/builder/Dockerfile describes; at a desk they are made in containers of reference/Dockerfile and
tools/audit16/Dockerfile. The three files are read as text, and this fails when they drift:

- the builder's base is the reference's and the audit's, by the same digest;
- the builder holds every instruction of reference/Dockerfile after its FROM, line for line and in order: the
  snapshot's moment, the packages, the ia16 toolchain's four files and their SHA-256s;
- the audit's image and the builder take clang 14 the same way: the same snapshot, the same bookworm source and
  pin, the same packages;
- the builder's SDK is the version README.md pins.

A machine that differed would be found by the reference's SHA-256s only if the difference moved an output, and
after the minutes of a run; this says which line, at once. Run by make hostunit, from the repository's root.
Standard library only.
"""
import re
import sys


def instructions(path):
    """The file's lines that are no comment and not blank, with the space at each end taken off."""
    with open(path, encoding="utf-8") as f:
        return [ln.strip() for ln in f if ln.strip() and not ln.strip().startswith("#")]


def one(pattern, lines, path):
    found = [m.group(1) for ln in lines for m in [re.match(pattern, ln)] if m]
    if len(found) != 1:
        sys.exit("buildertest: %s has %d lines like %s, not one" % (path, len(found), pattern))
    return found[0]


def main():
    builder = instructions("tools/builder/Dockerfile")
    ref = instructions("reference/Dockerfile")
    audit = instructions("tools/audit16/Dockerfile")
    bad = []

    base = one(r"ARG BASE=(\S+)$", builder, "tools/builder/Dockerfile")
    for path, lines in (("reference/Dockerfile", ref), ("tools/audit16/Dockerfile", audit)):
        if one(r"FROM (\S+)$", lines, path) != base:
            bad.append("%s's FROM is not the builder's base, %s" % (path, base))

    # the reference's machine: every line after its FROM, in the builder, in order, with nothing between
    body = ref[1:]
    if not ref or not ref[0].startswith("FROM ") or len(body) < 8:
        sys.exit("buildertest: reference/Dockerfile does not start with FROM, or holds too little to compare")
    try:
        at = builder.index(body[0])
    except ValueError:
        at = None
    if at is None or builder[at:at + len(body)] != body:
        got = builder[at:at + len(body)] if at is not None else []
        first = next((want for n, want in enumerate(body) if n >= len(got) or got[n] != want), body[0])
        bad.append("tools/builder/Dockerfile does not hold reference/Dockerfile's instructions line for line; the "
                   "first that differs or is missing: %s" % first)
    if sum(1 for ln in body if re.search(r"\b[0-9a-f]{64}\b", ln)) != 4 or "sha256sum -c" not in " ".join(body):
        bad.append("reference/Dockerfile does not check the ia16 toolchain's four files against four SHA-256s")

    # the audit's compiler: the same moment, source, pin and packages
    snap = one(r"ARG SNAPSHOT=(\S+)$", audit, "tools/audit16/Dockerfile")
    if snap != one(r"ARG SNAPSHOT=(\S+)$", builder, "tools/builder/Dockerfile"):
        bad.append("tools/audit16/Dockerfile's SNAPSHOT is not the builder's")
    for what, pattern in (("bookworm source", r'"deb \S+ bookworm main"'),
                          ("pin of bookworm", r"printf .*Pin: release n=bookworm.*Pin-Priority: 100.*"),
                          ("clang packages", r"apt-get install .*\bclang-14\b.*")):
        a = [ln for ln in audit if re.search(pattern, ln)]
        b = [ln for ln in builder if re.search(pattern, ln)]
        if len(a) != 1 or a != b:
            bad.append("the audit's image and the builder do not have the same one line for the %s: %s / %s"
                       % (what, a, b))

    # the SDK: the README's pin
    with open("README.md", encoding="utf-8") as f:
        pin = re.search(r"OO-2 SDK ([0-9][0-9.]*[0-9])", f.read())
    sdk = one(r"ARG SDK_VERSION=(\S+)$", builder, "tools/builder/Dockerfile")
    if not pin or pin.group(1) != sdk:
        bad.append("the builder's SDK_VERSION is %s, and README.md pins %s" % (sdk, pin.group(1) if pin else "none"))

    for b in bad:
        print("buildertest: " + b)
    if bad:
        return 1
    print("buildertest: the builder image holds the reference's machine (%d instructions' lines), the audit's "
          "clang and SDK %s" % (len(body), sdk))
    return 0


if __name__ == "__main__":
    sys.exit(main())
