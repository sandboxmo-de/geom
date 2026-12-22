#!/bin/sh
# Builds geom and runs all its tests under ctest on Linux arm64, in a Debian trixie arm64
# docker image with GCC 14 (NOVA_IMAGE, default nova-dev), which runs natively on Apple silicon. Nothing is installed:
# the image already has gcc, cmake and ninja. geom and the framework's include folder are
# mounted read-only; the build happens inside the container and goes away with it.
#
# The first build has the defaults, so the fx and f64 modules are in it, and their tests print
# their tables; one more build has GEOM_FX=OFF and one GEOM_F64=OFF. The f64 module is also built
# at -O0, at -O3 with link-time optimization, and with GCC's GNU mode, no geom flags and
# -mcpu=native, where GCC would fuse multiplies and adds if the module's sources didn't stop it.
# When the clean-room spec's vectors are there (GEOM_GF_VECTORS, default
# ../cleanroom-spec/vectors), a second
# build with GEOM_GAMEFLOAT=ON runs the gamefloat tests against them, also mounted read-only.
# Four more builds have GEOM_DTAB=ON, with and without GEOM_DTAB_EXTENDED and GEOM_DTAB_LIBM;
# the libm ones list where glibc differs from the tables. The generator's checks run too, against
# glibc, when the image has python3, and so does the fx generator's.
#
#   scripts/run_nova_docker.sh [image]
#
# The log goes to local/nova-ctest.log.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
image=${1:-${NOVA_IMAGE:-nova-dev}}
sandbox=${GEOM_SANDBOX_INCLUDE:-$here/../../os/sandbox/include}
vectors=${GEOM_GF_VECTORS:-$here/../cleanroom-spec/vectors}
mkdir -p "$here/local"
gf=0
vmount=""
if [ -f "$vectors/a1/fdiv.bin" ]; then
  gf=1
  vmount="-v $vectors:/vectors:ro"
fi
# shellcheck disable=SC2086
docker run --rm --platform linux/arm64 --network none \
  -v "$here":/geom:ro -v "$sandbox":/sbx-include:ro $vmount -e GF=$gf "$image" sh -euc '
    gcc --version | head -1
    uname -m
    cmake -S /geom -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=Release -DGEOM_SANDBOX_INCLUDE=/sbx-include >/dev/null
    cmake --build /tmp/b 2>&1 | grep -E "warning|error" || true
    cd /tmp/b && ctest --output-on-failure
    /tmp/b/test/test_trig -v | tail -8
    /tmp/b/test/test_exp -v
    /tmp/b/test/test_determinism
    /tmp/b/test/test_fx -v
    echo "== GEOM_FX=OFF"
    cmake -S /geom -B /tmp/fxoff -G Ninja -DCMAKE_BUILD_TYPE=Release -DGEOM_SANDBOX_INCLUDE=/sbx-include -DGEOM_FX=OFF >/dev/null
    cmake --build /tmp/fxoff 2>&1 | grep -E "warning|error" || true
    (cd /tmp/fxoff && ctest --output-on-failure | tail -3)
    /tmp/fxoff/test/test_determinism
    echo "== GEOM_F64=OFF"
    cmake -S /geom -B /tmp/f64off -G Ninja -DCMAKE_BUILD_TYPE=Release -DGEOM_SANDBOX_INCLUDE=/sbx-include -DGEOM_F64=OFF >/dev/null
    cmake --build /tmp/f64off 2>&1 | grep -E "warning|error" || true
    (cd /tmp/f64off && ctest --output-on-failure | tail -3)
    /tmp/f64off/test/test_determinism
    /tmp/b/test/test_f64 -v
    for o in "-O0" "-O3 -flto"; do
      echo "== f64 at $o"
      rm -rf /tmp/f64o
      cmake -S /geom -B /tmp/f64o -G Ninja -DCMAKE_BUILD_TYPE=None "-DCMAKE_C_FLAGS=$o" "-DCMAKE_CXX_FLAGS=$o" \
        -DGEOM_SANDBOX_INCLUDE=/sbx-include >/dev/null
      cmake --build /tmp/f64o 2>&1 | grep -E "warning|error" || true
      (cd /tmp/f64o && ctest --output-on-failure | tail -3)
      /tmp/f64o/test/test_determinism | grep -E "f64|determinism"
    done
    echo "== f64 without geom flags, gcc -std=gnu99 -O2 -mcpu=native"
    mkdir -p /tmp/f64raw && cd /tmp/f64raw
    gcc -std=gnu99 -O2 -mcpu=native -I/geom/include -c /geom/src/f64/*.c
    echo "fused instructions in the objects: $(objdump -d *.o | grep -cE "fn?m(add|sub|la|ls)")"
    gcc -std=gnu99 -O2 -I/geom/include -I/geom/test /geom/test/f64/test_f64.c *.o -lm -o t && ./t
    for ext in OFF ON; do
      for libm in OFF ON; do
        echo "== GEOM_DTAB=ON GEOM_DTAB_EXTENDED=$ext GEOM_DTAB_LIBM=$libm"
        b=/tmp/dt$ext$libm
        cmake -S /geom -B $b -G Ninja -DCMAKE_BUILD_TYPE=Release -DGEOM_SANDBOX_INCLUDE=/sbx-include \
          -DGEOM_DTAB=ON -DGEOM_DTAB_EXTENDED=$ext -DGEOM_DTAB_LIBM=$libm >/dev/null
        cmake --build $b 2>&1 | grep -E "warning|error" || true
        (cd $b && ctest --output-on-failure | tail -3)
        $b/test/test_determinism | grep -E "dtab|determinism"
        $b/test/test_dtab -v
        $b/test/test_f64_dtab
      done
    done
    if command -v python3 >/dev/null; then
      echo "== scripts/gen_dtab_tables.py --check, against glibc"
      python3 -I /geom/scripts/gen_dtab_tables.py --check | sed -n "/Against/,\$p"
      echo "== scripts/gen_fx_tables.py --check"
      python3 -I /geom/scripts/gen_fx_tables.py --check
    fi
    if [ "$GF" = 1 ]; then
      for o in -O0 -O2; do
        echo "== GEOM_GAMEFLOAT=ON $o"
        cmake -S /geom -B /tmp/gf$o -G Ninja -DCMAKE_BUILD_TYPE=None -DCMAKE_C_FLAGS=$o -DCMAKE_CXX_FLAGS=$o \
          -DGEOM_SANDBOX_INCLUDE=/sbx-include -DGEOM_GAMEFLOAT=ON -DGEOM_GF_VECTORS=/vectors >/dev/null
        cmake --build /tmp/gf$o 2>&1 | grep -E "warning|error" || true
        (cd /tmp/gf$o && ctest --output-on-failure | tail -3)
        /tmp/gf$o/test/test_determinism
        /tmp/gf$o/test/test_gf_vectors /vectors | grep -E "^area|test_gf"
      done
    fi
  ' 2>&1 | tee "$here/local/nova-ctest.log"
