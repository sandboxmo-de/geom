#!/bin/sh
# Builds geom and runs all its tests under ctest on Linux arm64, at -O0, -O2 and -O3 with link-time
# optimization, in a Debian trixie arm64 docker image with GCC 14 (NOVA_IMAGE, default nova-dev),
# which runs natively on Apple silicon. Nothing is installed: the image already has gcc, cmake and
# ninja. geom, samebits (SAMEBITS_DIR, default beside geom's folder) and the framework's include
# folder (GEOM_SANDBOX_INCLUDE), when it's there, are mounted read-only; the builds happen inside
# the container and go away with it.
#
#   scripts/run_nova_docker.sh [image]
#
# The log goes to local/nova-ctest.log.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
image=${1:-${NOVA_IMAGE:-nova-dev}}
samebits=$(cd "${SAMEBITS_DIR:-$here/../samebits}" && pwd)
sandbox=${GEOM_SANDBOX_INCLUDE:-$here/../../os/sandbox/include}
mkdir -p "$here/local"
smount=""
if [ -f "$sandbox/sbx/base.h" ]; then smount="-v $sandbox:/sbx-include:ro"; fi
# shellcheck disable=SC2086
docker run --rm --platform linux/arm64 --network none \
  -v "$here":/geom:ro -v "$samebits":/samebits:ro $smount "$image" sh -euc '
    gcc --version | head -1
    uname -m
    for o in "-O0" "-O2" "-O3 -flto"; do
      echo "== $o"
      rm -rf /tmp/b
      cmake -S /geom -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=None "-DCMAKE_C_FLAGS=$o" "-DCMAKE_CXX_FLAGS=$o" \
        -DSAMEBITS_DIR=/samebits -DGEOM_SANDBOX_INCLUDE=/sbx-include >/dev/null
      cmake --build /tmp/b 2>&1 | grep -E "warning|error" || true
      (cd /tmp/b && ctest --output-on-failure)
      /tmp/b/test/test_determinism
    done
  ' 2>&1 | tee "$here/local/nova-ctest.log"
