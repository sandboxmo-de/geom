#!/bin/sh
# Lays out an SD card folder for the grid benchmark (built by scripts/run_wii.sh):
#
#   scripts/wii_card.sh [card dir]
#
#   <card>/apps/geomgrid/boot.dol, meta.xml    what the Homebrew Channel lists
#
# The card defaults to local/card. A run on the console writes bench.txt next to boot.dol.
# An icon.png goes in the same folder when one is supplied.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
card=${1:-$here/local/card}
dol=${DOL:-$here/local/build-wii/test/geom_bench_grid_wii.dol}
[ -f "$dol" ] || { echo "no $dol; build it with scripts/run_wii.sh 600 geom_bench_grid_wii" >&2; exit 1; }
app=$card/apps/geomgrid
mkdir -p "$app"
cp "$dol" "$app/boot.dol"
cp "$here/test/wii/meta.xml" "$app/meta.xml"
echo "card folder: $app"
