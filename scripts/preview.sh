#!/usr/bin/env bash
# Build LogFace and save emulator screenshots of both watches at a fixed time.
# Usage: scripts/preview.sh [out_dir] [time HH:MM:SS]
# Env:   LF_FONT=<index> selects a candidate numeral font (order in scripts/numeral_fonts.py).
#        LF_HANDS=<0..6> selects the hand shape, LF_HOUR_FILL / LF_MINUTE_FILL=<0..2> solid, hollow
#        or lume, LF_HAND_WIDTH=<0..2> small to large, LF_OUTLINE=<0..2> outline color,
#        LF_HALO=<0..2> contrast halo, LF_SECONDS=<0..3> second hand (off, straight, diamond,
#        set-back circle), LF_WINDOW_FROM/TO=<percent> hollow window span (src/c/main.c).
#        LF_SHOW_DISCONNECTED=1 draws the center pin as if the phone were disconnected (the
#        emulator's screenshot link keeps it connected).
#        LF_COMP_SAMPLE=1 (default) shows fixed readings, as the settings page's preview does; set it
#        empty for the watch's own.
#        LF_ROUND_SIZE=<0..2> selects the Pebble Round 2 numeral size (21, 24 or 27 px).
#        PLATFORMS="emery gabbro" (default) limits the screenshots to some watches.
#        PEBBLE_VNC=--vnc (default) for headless machines; set PEBBLE_VNC= on a desktop.
set -euo pipefail
out_dir="${1:-screenshots}"
when="${2:-10:09:30}"
vnc="${PEBBLE_VNC---vnc}"
export LF_COMP_SAMPLE="${LF_COMP_SAMPLE-1}"
mkdir -p "$out_dir"
pebble build >/dev/null
for platform in ${PLATFORMS:-emery gabbro}; do
  pebble install --emulator "$platform" $vnc build/*.pbw >/dev/null \
    || pebble install --emulator "$platform" $vnc build/*.pbw >/dev/null
  sleep 2
  pebble emu-set-time --emulator "$platform" $vnc "$when" >/dev/null
  sleep 2
  pebble screenshot --emulator "$platform" $vnc --no-open "$out_dir/${platform}.png" >/dev/null
  echo "$out_dir/${platform}.png"
done
