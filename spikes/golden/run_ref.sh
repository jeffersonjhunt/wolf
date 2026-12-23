#!/bin/sh
# run_ref.sh EXE RUNDIR [SECONDS]: play id's four demos with the reference build (WOLFREF.EXE) in DOSBox-X,
# headless, recording the screen as video. Inside the wolf-golden image, from the worktree root (/w).
# Writes RUNDIR/GOLDEN.TXT (the checksums), RUNDIR/OUT.TXT (the program's text output) and RUNDIR/capture/*.avi.
# The game data comes from /data (dk.sh mounts the worktree's private/ there) and stays in build/ (never committed).
set -eu
exe=$1 d=$2 secs=${3:-600}
for f in AUDIOHED.WL6 AUDIOT.WL6 CONFIG.WL6 GAMEMAPS.WL6 MAPHEAD.WL6 VGADICT.WL6 VGAGRAPH.WL6 VGAHEAD.WL6 VSWAP.WL6; do
  [ -f /data/$f ] || { echo "run_ref: /data/$f is missing: the game data is needed" >&2; exit 1; }
done
rm -rf "$d" && mkdir -p "$d"
cp "$exe" "$d/WOLFREF.EXE"
cp /data/*.WL6 "$d"/
python3 -I spikes/golden/tools/vidcap.py "$d/VIDCAP.COM"
dosbox-x -conf spikes/golden/dosbox.conf -set "dosbox captures=/w/$d/capture" -nogui -nomenu -time-limit "$secs" \
  -c "mount c /w/$d" -c "c:" -c "VIDCAP.COM" -c "WOLFREF.EXE > OUT.TXT" -c "exit" 2>&1 | head -c 1000000 > "$d/dosbox.log" || true  # a program gone wild can log gigabytes
[ -s "$d/GOLDEN.TXT" ] || { echo "run_ref: no checksums in $d/GOLDEN.TXT" >&2; exit 1; }
grep -c . "$d/GOLDEN.TXT"
grep end "$d/GOLDEN.TXT" || true
