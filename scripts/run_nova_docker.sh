#!/bin/sh
# Builds geom and runs all its tests under ctest on Linux arm64, in lib/jak2's nova-dev docker
# image (Debian trixie, GCC 14), which runs natively on Apple silicon. Nothing is installed:
# the image already has gcc, cmake and ninja. geom and the framework's include folder are
# mounted read-only; the build happens inside the container and goes away with it.
#
#   scripts/run_nova_docker.sh [image]
#
# The log goes to local/nova-ctest.log.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
image=${1:-${NOVA_IMAGE:-nova-dev}}
sandbox=${GEOM_SANDBOX_INCLUDE:-$here/../../os/sandbox/include}
mkdir -p "$here/local"
docker run --rm --platform linux/arm64 --network none \
  -v "$here":/geom:ro -v "$sandbox":/sbx-include:ro "$image" sh -euc '
    gcc --version | head -1
    uname -m
    cmake -S /geom -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=Release -DGEOM_SANDBOX_INCLUDE=/sbx-include >/dev/null
    cmake --build /tmp/b 2>&1 | grep -E "warning|error" || true
    cd /tmp/b && ctest --output-on-failure
    /tmp/b/test/test_trig -v | tail -8
    /tmp/b/test/test_exp -v
    /tmp/b/test/test_determinism
  ' 2>&1 | tee "$here/local/nova-ctest.log"
