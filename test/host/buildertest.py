"""buildertest.py: the gate's builder image is the reference's machine, and holds the audit's compiler (#72).

In a job on the runner the reference's runs and the 16-bit audit are made in place, in the image
tools/builder/Dockerfile describes; at a desk they are made in containers of reference/Dockerfile and
tools/audit16/Dockerfile. The three files are read as text, and this fails when they drift:

- the builder's base is the reference's and the audit's, by the same digest;
- the builder holds every instruction of reference/Dockerfile after its FROM, line for line and in order: the
  snapshot's moment, the packages, the ia16 toolchain's four files with their SHA-256s, their check and their
  install. One line differs, and must: where the four files come from. A desk gives them to the build in a
  folder (reference/Dockerfile's `RUN --mount=type=bind,from=ia16,...`); the builder fetches them with the game
  data (its `RUN` with the three secrets, and gate-data.sh's line). Nothing else may differ;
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

    # the reference's machine: every line after its FROM, in the builder, in the same order. The one line that
    # differs is the header of the toolchain's RUN: there the builder has its RUN with the three secrets.
    def bare(ln):
        return re.sub(r"\s*\\$", "", ln)

    MOUNT = "RUN --mount=type=bind,from=ia16,target=/opt/wolf/ia16"
    SECRETS = ("RUN --mount=type=secret,id=CI_DATA_KEY_ID --mount=type=secret,id=CI_DATA_KEY "
               "--mount=type=secret,id=GATE_DATA")
    if not ref or not ref[0].startswith("FROM ") or len(ref) < 9:
        sys.exit("buildertest: reference/Dockerfile does not start with FROM, or holds too little to compare")
    body = [bare(ln) for ln in ref[1:]]
    if body.count(MOUNT) != 1:
        bad.append("reference/Dockerfile does not take the ia16 toolchain's files by one `%s`" % MOUNT)
    want = [SECRETS if ln == MOUNT else ln for ln in body]
    have = [bare(ln) for ln in builder]
    at = 0
    for ln in want:
        try:
            at = have.index(ln, at) + 1
        except ValueError:
            bad.append("tools/builder/Dockerfile does not hold reference/Dockerfile's instructions line for line, in "
                       "order; the first that differs or is missing: %s" % ln)
            break
    # between the sums and the compiler's version, the builder adds its fetch and the skip, and nothing else
    if not bad:
        first, last = have.index(SECRETS), at
        extra = [ln for ln in have[first:last] if ln not in want]
        if len(extra) != 2 or "gate-data.sh" not in extra[0] or 'if [ "$PRIVATE_DATA" = skip ]' not in extra[1]:
            bad.append("the builder's toolchain step holds lines that are not reference/Dockerfile's, besides its "
                       "fetch and the skip: %s" % extra)
    if sum(1 for ln in body if re.search(r"\b[0-9a-f]{64}\b", ln)) != 4 or "&& sha256sum -c SHA256SUMS" not in body:
        bad.append("reference/Dockerfile does not check the ia16 toolchain's four files against four SHA-256s")
    for path, lines in (("reference/Dockerfile", ref), ("tools/builder/Dockerfile", builder)):
        if any(re.search(r"(wget|curl)\b.*\.deb|launchpad", ln, re.I) for ln in lines):
            bad.append("%s downloads a package file: the ia16 toolchain's files are given to the build" % path)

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
