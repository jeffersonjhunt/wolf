"""S1: compare the card's views with the host's.

    python3 -I compare.py HOST.OUT CARD.LOG

Both runs print "rc: v N WIDTH SUM" a view and "rc: views N changes C all SUM" at the end (main.c). The check
passes only if both ran the same views, every view's sum matches, and the sums differ from view to view (a check
whose sums never change compares nothing). It then prints the card's timings. Exit status 0 on a match, 1 if not.
"""
import re
import sys

VIEW = re.compile(r"rc: v (\d+) (\d+) ([0-9a-f]{8})\b")
TOTAL = re.compile(r"rc: views (\d+) changes (\d+) all ([0-9a-f]{8})\b")


def read(path):
    with open(path, "rb") as f:
        text = f.read().decode("latin-1").replace("\r", "")
    views, total, done = {}, None, False
    timings = []
    for line in text.split("\n"):
        m = VIEW.search(line)
        if m:
            n = int(m.group(1))
            if n in views:
                sys.exit("%s: view %d twice" % (path, n))
            views[n] = (int(m.group(2)), m.group(3))
            continue
        m = TOTAL.search(line)
        if m:
            total = (int(m.group(1)), int(m.group(2)), m.group(3))
            continue
        if "rc: done" in line:
            done = True
        i = line.find("rc: t ")
        if i >= 0:
            timings.append(line[i:])
    if total is None or not done:
        sys.exit("%s: the run didn't finish (no 'rc: views' or 'rc: done' line)" % path)
    if len(views) != total[0] or sorted(views) != list(range(total[0])):
        sys.exit("%s: %d view lines for %d views" % (path, len(views), total[0]))
    return views, total, timings


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: compare.py HOST.OUT CARD.LOG")
    host, htotal, _ = read(sys.argv[1])
    card, ctotal, timings = read(sys.argv[2])
    if len(host) != len(card):
        print("compare: FAIL the host ran %d views, the card %d" % (len(host), len(card)))
        return 1
    if htotal[1] < 2:
        print("compare: FAIL the views' sums never change, so they compare nothing")
        return 1
    bad = [n for n in sorted(host) if host[n] != card[n]]
    for n in bad[:10]:
        print("compare: view %d: host width %d sum %s, card width %d sum %s"
              % (n, host[n][0], host[n][1], card[n][0], card[n][1]))
    if bad or htotal != ctotal:
        print("compare: FAIL %d of %d views differ (host all %s, card all %s); see raycast -d N"
              % (len(bad), len(host), htotal[2], ctotal[2]))
        return 1
    widths = sorted(set(w for w, _ in host.values()))
    print("compare: PASS %d views match (widths %s), %d distinct sums in a row, all %s"
          % (len(host), ", ".join(str(w) for w in widths), htotal[1], htotal[2]))
    for t in timings:
        print(t)
    return 0


if __name__ == "__main__":
    sys.exit(main())
