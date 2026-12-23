#!/bin/sh
# run_orig.sh SECONDS: record the original WOLF3D.EXE's attract loop (its demos) in DOSBox-X, as video.
# Inside the wolf-golden image, from the worktree root (/w). Writes build/golden/orig/capture/*.avi.
# The game data comes from /data (dk.sh mounts the worktree's private/ there) and stays in build/ (never committed).
set -eu
secs=${1:-480}
d=build/golden/orig
for f in WOLF3D.EXE AUDIOHED.WL6 AUDIOT.WL6 CONFIG.WL6 GAMEMAPS.WL6 MAPHEAD.WL6 VGADICT.WL6 VGAGRAPH.WL6 VGAHEAD.WL6 VSWAP.WL6; do
  [ -f /data/$f ] || { echo "run_orig: /data/$f is missing: the game data is needed" >&2; exit 1; }
done
rm -rf "$d" && mkdir -p "$d"
cp /data/WOLF3D.EXE /data/*.WL6 "$d"/
python3 -I spikes/golden/tools/vidcap.py "$d/VIDCAP.COM"
# One key at 4 s answers the sign-on screen's "Press a key"; after that nothing is pressed, so the game runs its
# attract loop: title, credits, high scores, then demo 0, 1, 2, 3 in turn.
dosbox-x -conf spikes/golden/dosbox.conf -set "dosbox captures=/w/$d/capture" -nogui -nomenu -time-limit "$secs" \
  -c "mount c /w/$d" -c "c:" -c "VIDCAP.COM" -c "AUTOTYPE -w 4 space" -c "WOLF3D.EXE" 2>&1 | head -c 1000000 > "$d/dosbox.log" || true  # a program gone wild can log gigabytes
ls "$d"/capture/*.avi
