#!/bin/sh
# inside.sh OUT: tools/ref/goldens.sh's part inside the reference image (or, in the gate's builder image, in place:
# the same paths), from its input folder (/w, read-only: reference/,
# this file and tools/data.md5, and nothing else of the worktree), with the game data at /data (read-only). OUT, at
# /w/OUT, is the only place it writes. OUT/wolf3d.tar is id's code as imported. The build runs in the container's own /tmp,
# as id's includes need a case-sensitive file system and the bind mount may not be one.
set -eu
out=$1
w=/tmp/wolfref
# The record of the machine this run used (reference/Dockerfile pins it): its key packages' versions.
dpkg-query -W -f 'goldens: ${Package} ${Version}\n' gcc-ia16-elf binutils-ia16-elf libi86-ia16-elf libnewlib-ia16-elf \
  dosbox-x
sed -n 's/^PRETTY_NAME="\(.*\)"$/goldens: \1/p' /etc/os-release
rm -rf "$w" && mkdir -p "$w/wolf3d"
tar -x -C "$w/wolf3d" -f "$out/wolf3d.tar"
git -C "$w/wolf3d" apply --whitespace=nowarn /w/reference/oo2ref.patch
make -f reference/Makefile SRC="$w/wolf3d/WOLFSRC" OUT="$w/obj" EXTRA="${OO2REF_EXTRA-}" > "$w/make.log" 2>&1 || { tail -40 "$w/make.log"; exit 1; }
cp "$w/obj/WOLFREF.EXE" "$w/obj/WOLFREF.MAP" "$out/"
echo "goldens: WOLFREF.EXE $(sha256sum "$out/WOLFREF.EXE" | cut -c1-16)"

# OO2REF_EXTRA (goldens.sh's EXTRA) is added to the compiler flags; with -DOO2REF_TIMING the run also leaves
# TIMING.BIN, and with -DOO2REF_GOLDEN_DUMP GOLDEN.BIN.
# Only the files tools/data.md5 lists (make goldens has checked them), not whatever else private/ holds.
wl6=$(sed -n 's/^[0-9a-f]\{32\} *[0-9]* *\([A-Z0-9]*\.WL6\)$/\1/p' tools/data.md5)
[ -n "$wl6" ] || { echo "goldens: tools/data.md5 lists no files" >&2; exit 1; }
# runref DIR ARGS: WOLFREF.EXE ARGS in DIR, a DOS folder of its own with the data, its text in DIR/OUT.TXT. The time
# limit only stops a program gone wild; a run cut short fails below, by what it didn't write.
runref () {
  mkdir -p "$1"
  cp "$out/WOLFREF.EXE" "$1"/
  for f in $wl6; do cp "/data/$f" "$1"/; done
  dosbox-x -conf reference/dosbox.conf -nogui -nomenu -time-limit 900 \
    -c "mount c /w/$1" -c "c:" -c "WOLFREF.EXE${2:+ $2} > OUT.TXT" -c "exit" 2>&1 | head -c 1000000 > "$1/dosbox.log" || true  # a program gone wild can log gigabytes
}

# OO2REF_RUNS (make refshots, built with -DOO2REF_SHOTS): the screens' runs, in place of the demos. Each is
# NAME=ARGS, the runs separated by ";": WOLFREF.EXE ARGS (-ooscreens N, and -ookey or -oohelp) in OUT/NAME, which
# keeps SHOT0.BIN (the sign-on) to SHOTN.BIN, each screen as the VGA showed it, and OUT.TXT
# (reference/oo2ref_shots.c).
if [ -n "${OO2REF_RUNS-}" ]; then
  echo "$OO2REF_RUNS" | tr ';' '\n' | while IFS='=' read -r name args; do
    [ -n "$name" ] || continue
    n=$(echo "$args" | sed -n 's/.*-ooscreens \([0-9]*\).*/\1/p')
    [ -n "$n" ] || { echo "refshots: the run $name has no -ooscreens N" >&2; exit 1; }
    runref "$out/$name" "$args"
    i=0
    while [ "$i" -le "$n" ]; do
      [ -s "$out/$name/SHOT$i.BIN" ] || { echo "refshots: the run $name ($args) wrote no SHOT$i.BIN" >&2;
        tr -d '\r' < "$out/$name/OUT.TXT" | tail -5 >&2; tail -5 "$out/$name/dosbox.log" >&2; exit 1; }
      i=$((i + 1))
    done
    [ ! -e "$out/$name/SHOT$i.BIN" ] || { echo "refshots: the run $name went past screen $n" >&2; exit 1; }
    rm -f "$out/$name"/*.WL6 "$out/$name/WOLFREF.EXE"
    tr -d '\r' < "$out/$name/OUT.TXT" | grep '^oo2ref: screen' | sed "s/^oo2ref: /refshots: $name: /"
  done
  exit
fi

# The four demos, headless: the headless DemoLoop plays demos 0 to 3 and quits (reference/README.md). A run cut
# short has no end line for every demo and fails below. Built with -DOO2REF_FRAMES (make refframes), the first
# OO2REF_DEMOS of them (1 if not given), each frame's line in FRAMES.TXT and demo 0's first frame in FRAME0.BIN
# (reference/oo2ref_frames.c).
r=$out/run
demos=4
case "${OO2REF_EXTRA-}" in *OO2REF_FRAMES*) demos=${OO2REF_DEMOS:-1};; esac
if [ "$demos" = 4 ]; then runref "$r" ""; else runref "$r" "-oodemos $demos"; fi
for f in GOLDEN.TXT TABLES.BIN OUT.TXT; do
  [ -s "$r/$f" ] || { echo "goldens: the run wrote no $f" >&2; tail -5 "$r/dosbox.log" >&2; exit 1; }
  cp "$r/$f" "$out/"
done
case "${OO2REF_EXTRA-}" in *OO2REF_GOLDEN_DUMP*)
  [ -s "$r/GOLDEN.BIN" ] || { echo "goldens: the run wrote no GOLDEN.BIN" >&2; exit 1; }
  cp "$r/GOLDEN.BIN" "$out/";;
esac
case "${OO2REF_EXTRA-}" in *OO2REF_TIMING*)
  [ -s "$r/TIMING.BIN" ] || { echo "goldens: the run wrote no TIMING.BIN" >&2; exit 1; }
  cp "$r/TIMING.BIN" "$out/";;
esac
case "${OO2REF_EXTRA-}" in *OO2REF_FRAMES*)
  for f in FRAMES.TXT FRAME0.BIN; do
    [ -s "$r/$f" ] || { echo "refframes: the run wrote no $f" >&2; exit 1; }
    cp "$r/$f" "$out/"
  done
  echo "refframes: $(grep -c . "$out/FRAMES.TXT") frames";;
esac
d=0
while [ "$d" -lt "$demos" ]; do
  grep -q "^$d end " "$out/GOLDEN.TXT" || { echo "goldens: demo $d did not end" >&2; tail -3 "$out/GOLDEN.TXT" >&2; exit 1; }
  d=$((d + 1))
done
echo "goldens: $(grep -c . "$out/GOLDEN.TXT") lines"
grep ' end ' "$out/GOLDEN.TXT" | tr -d '\r' | sed 's/^/goldens: demo /'
tr -d '\r' < "$out/OUT.TXT" | grep '^oo2ref:' | sed 's/^oo2ref: /goldens: /' || true
