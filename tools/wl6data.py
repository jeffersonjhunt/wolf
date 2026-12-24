"""wl6data.py: the game data's list (tools/data.md5), checked, fetched and given to the program.

    python3 -I tools/wl6data.py check DIR      every file in the list is in DIR, at its size and MD5; else fails
    python3 -I tools/wl6data.py fetch DIR      make data: fetches into DIR each file that isn't there or doesn't
                                               match, from WOLF_DATA_URI, and refuses one that doesn't match
    python3 -I tools/wl6data.py header OUT     the list's names and sizes as a C header, for src/wolf3d.c

WOLF_DATA_URI comes from a private settings file outside the repo (docs/BUILD.md, "The game data"): an s3:// folder,
fetched with the aws command, or a local folder. It is never printed: it names a private bucket.

Standard library only. The data and anything made from it stay in private/ and build/, never committed.
"""
import hashlib
import os
import shutil
import subprocess
import sys

LIST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data.md5")


def entries():
    """The list: (name, size, md5) a file, in its order."""
    out = []
    with open(LIST, encoding="ascii") as f:
        for n, line in enumerate(f, 1):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            md5, size, name = line.split()
            if len(md5) != 32 or not size.isdigit():
                sys.exit("wl6data: %s line %d: not 'MD5 SIZE NAME'" % (LIST, n))
            out.append((name, int(size), md5.lower()))
    if not out:
        sys.exit("wl6data: %s lists no files" % LIST)
    return out


def why_not(path, size, md5):
    """None if the file at path is the one listed; else why not."""
    if not os.path.isfile(path):
        return "missing"
    got = os.path.getsize(path)
    if got != size:
        return "%d bytes, not %d" % (got, size)
    h = hashlib.md5()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 16), b""):
            h.update(block)
    if h.hexdigest() != md5:
        return "MD5 %s, not %s" % (h.hexdigest(), md5)
    return None


def check(d):
    bad = 0
    for name, size, md5 in entries():
        why = why_not(os.path.join(d, name), size, md5)
        if why:
            print("data: %s: %s" % (name, why))
            bad += 1
    if bad:
        print("data: %d of %d files missing or wrong: make data, or put your own copy in private/ "
              "(docs/BUILD.md, 'The game data')" % (bad, len(entries())))
        return 1
    print("data: all %d files match tools/data.md5" % len(entries()))
    return 0


def scrub(text, uri):
    """text with the URI, its folder and its bucket replaced: what aws says, made safe to print."""
    bucket, _, key = uri[len("s3://"):].partition("/")
    for secret, mark in ((uri.rstrip("/"), "<WOLF_DATA_URI>"), ("s3://" + bucket, "<WOLF_DATA_URI>"),
                         (key.rstrip("/"), "<WOLF_DATA_URI>"), (bucket, "<bucket>")):
        if secret:
            text = text.replace(secret, mark)
    return " ".join(text.split()) or "(no message)"


def fetch_one(uri, name, part):
    """Copies the file name from the folder uri to part. Never prints uri."""
    src = uri.rstrip("/") + "/" + name
    if uri.startswith("s3://"):
        # aws's own messages name the bucket: they are captured, and the URI and the bucket are replaced before
        # any of it is printed.
        try:
            r = subprocess.run(["aws", "s3", "cp", "--only-show-errors", src, part],
                               stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except FileNotFoundError:
            print("data: %s: no aws command: install the AWS CLI, or set WOLF_DATA_URI to a local folder "
                  "(docs/BUILD.md, 'The game data')" % name)
            return False
        if r.returncode != 0:
            print("data: %s: aws: %s" % (name, scrub(r.stdout.decode("utf-8", "replace"), uri)))
        return r.returncode == 0
    try:
        shutil.copyfile(src, part)
    except OSError as e:
        print("data: %s: %s" % (name, e.strerror))
        return False
    return True


def fetch(d):
    todo = [(n, s, m) for n, s, m in entries() if why_not(os.path.join(d, n), s, m)]
    if not todo:
        print("data: all %d files in place and matching: nothing fetched" % len(entries()))
        return 0
    uri = os.environ.get("WOLF_DATA_URI", "")
    if not uri:
        print("data: %d file(s) to fetch, and WOLF_DATA_URI isn't set: set it from your private settings "
              "(docs/BUILD.md, 'The game data')" % len(todo))
        return 1
    os.makedirs(d, exist_ok=True)
    for name, size, md5 in todo:
        part = os.path.join(d, name + ".part")
        print("data: fetching %s from WOLF_DATA_URI" % name)
        if not fetch_one(uri, name, part):
            if os.path.exists(part):
                os.remove(part)
            print("data: %s: the fetch failed" % name)
            return 1
        why = why_not(part, size, md5)
        if why:
            os.remove(part)
            print("data: %s: refused: %s (tools/data.md5)" % (name, why))
            return 1
        os.replace(part, os.path.join(d, name))
    return check(d)


def header(out):
    e = entries()
    lines = ["/* Made by tools/wl6data.py from tools/data.md5: never edit, never commit. */",
             "#define WL6_FILES %d" % len(e),
             "static const struct wl6file { const char *name; unsigned long size; } wl6files[WL6_FILES] = {"]
    lines += ['    { "%s", %dUL },' % (n, s) for n, s, _ in e]
    lines += ["};", ""]
    with open(out, "w", encoding="ascii") as f:
        f.write("\n".join(lines))
    return 0


def main(argv):
    if len(argv) != 3 or argv[1] not in ("check", "fetch", "header"):
        sys.exit(__doc__)
    return {"check": check, "fetch": fetch, "header": header}[argv[1]](argv[2])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
