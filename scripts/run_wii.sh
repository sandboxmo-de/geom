#!/bin/sh
# Builds the determinism digest for the Wii with devkitPro's CMake toolchain and runs it in a
# headless Dolphin through lib/jak2's tools/wii_run.py (which never opens a window).
#
#   scripts/run_wii.sh [timeout seconds] [program]
#
# program is geom_determinism_wii unless given; geom_bench_grid_wii runs the grid timing.
#
# The build goes to local/build-wii, the run's files to local/wii/run (osreport.txt has the
# program's output), and the digest lines are printed at the end.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
timeout=${1:-600}
program=${2:-geom_determinism_wii}
jak2=${JAK2_DIR:-$here/../jak2}
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export DEVKITPPC=${DEVKITPPC:-$DEVKITPRO/devkitPPC}
export PATH="$DEVKITPPC/bin:$DEVKITPRO/tools/bin:$PATH"
build=$here/local/build-wii
cmake -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Wii.cmake" -DCMAKE_BUILD_TYPE=Release \
  -S "$here" -B "$build" > "$build.configure.log" 2>&1 || { tail -20 "$build.configure.log"; exit 1; }
cmake --build "$build" > "$build.build.log" 2>&1 || { grep -E "error" "$build.build.log" | head -20; exit 1; }
dol=$build/test/$program.dol
# a float load at an odd address works in Dolphin and traps on a real Wii; the Wii platform
# repo's scan looks for them when it's there
scan=$here/../../platforms/wii/tools/wii_align_scan.py
if [ -f "$scan" ]; then python3 -I "$scan" "$build/test/$program.elf" || true; fi
card=$here/local/wii/card
out=$here/local/wii/run
rm -rf "$card" "$out"
mkdir -p "$card"
python3 -I "$jak2/tools/wii_run.py" --card "$card" --out "$out" --dol "$dol" --timeout "$timeout" --video Null \
  > "$out.log" 2>&1 || true
grep -E "geom (digest|determinism|wii)|bench_grid" "$out/osreport.txt" || { echo "no output; see $out"; exit 1; }
