#!/bin/sh
# Builds the determinism digest and the grid timing for the Wii with devkitPro's CMake toolchain
# and, when WII_RUN is set, runs one in a headless Dolphin through the runner script WII_RUN names
# (called with --card, --out, --dol, --timeout and --video), which must not open a window.
#
#   scripts/run_wii.sh [timeout seconds] [program]
#
# program is geom_determinism_wii unless given; geom_bench_grid_wii runs the grid timing. samebits
# comes from beside geom's folder unless SAMEBITS_DIR says otherwise. WII_ALIGN_SCAN can name a
# script that looks for float loads at odd addresses in an ELF file, which work in Dolphin and trap
# on a real Wii.
#
# The program runs from a card folder laid out by scripts/wii_card.sh, and what it writes to the
# card (bench.txt for the grid timing) is in local/wii/card/apps/geomgrid afterwards.
#
# The build goes to local/build-wii, the run's files to local/wii/run (osreport.txt has the
# program's output), and the digest lines are printed at the end.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
timeout=${1:-600}
program=${2:-geom_determinism_wii}
samebits=${SAMEBITS_DIR:-$here/../samebits}
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITPPC=${DEVKITPPC:-$DEVKITPRO/devkitPPC}
export PATH="$DEVKITPPC/bin:$DEVKITPRO/tools/bin:$PATH"
build=$here/local/build-wii
mkdir -p "$here/local"
cmake -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Wii.cmake" -DCMAKE_BUILD_TYPE=Release \
  -DSAMEBITS_DIR="$samebits" -S "$here" -B "$build" > "$build.configure.log" 2>&1 || { tail -20 "$build.configure.log"; exit 1; }
cmake --build "$build" > "$build.build.log" 2>&1 || { grep -E "error" "$build.build.log" | head -20; exit 1; }
grep -E "warning" "$build.build.log" || true
dol=$build/test/$program.dol
echo "built $dol"
if [ -n "${WII_ALIGN_SCAN:-}" ]; then python3 -I "$WII_ALIGN_SCAN" "$build/test/$program.elf"; fi
[ -n "${WII_RUN:-}" ] || { echo "WII_RUN isn't set, so it wasn't run"; exit 0; }
card=$here/local/wii/card
out=$here/local/wii/run
rm -rf "$card" "$out"
DOL="$dol" "$here/scripts/wii_card.sh" "$card" > /dev/null
python3 -I "$WII_RUN" --card "$card" --out "$out" --dol "$card/apps/geomgrid/boot.dol" --timeout "$timeout" --video Null \
  > "$out.log" 2>&1 || true
grep -E "geom (digest|determinism|wii)|bench_grid" "$out/osreport.txt" || { echo "no output; see $out"; exit 1; }
if [ -f "$card/apps/geomgrid/bench.txt" ]; then echo "bench.txt: $card/apps/geomgrid/bench.txt"; fi
