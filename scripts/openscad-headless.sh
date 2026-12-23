#!/bin/bash
# Run this repo's OpenSCAD build on a private virtual display, so that camera
# images and drawings work without a desktop and no window pops up.
# Usage: scripts/openscad-headless.sh model.scad --export-drawing out
# Binary: $OPENSCAD, else <repo>/build/openscad.
# Xvfb: from PATH, else build/lib/Xvfb.
repo="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
bin="${OPENSCAD:-$repo/build/openscad}"
[ -x "$bin" ] || { echo "$0: $bin not found, build the fork first (see README.md)" >&2; exit 127; }
xvfb="$(command -v Xvfb || echo "$repo/build/lib/Xvfb")"
[ -x "$xvfb" ] || { echo "$0: Xvfb not found (sudo apt install xvfb)" >&2; exit 127; }

fifo="$(mktemp -u)"; mkfifo "$fifo" || exit 1
"$xvfb" -displayfd 3 -screen 0 1600x1200x24 -nolisten tcp 3>"$fifo" >/dev/null 2>&1 &
xpid=$!
trap 'kill $xpid 2>/dev/null; rm -f "$fifo"' EXIT
read -r -t 15 num <"$fifo"
[ -n "$num" ] || { echo "$0: Xvfb did not start" >&2; exit 1; }
DISPLAY=":$num" QT_QPA_PLATFORM=xcb "$bin" "$@"
