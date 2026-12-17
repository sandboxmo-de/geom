# Changelog

geom follows semantic versioning. A new function raises the minor number. Any change to what
an existing function returns, and so to a determinism digest, raises the major number, since
code that replays recorded inputs depends on those bits. A fix that changes no result raises
the patch number.

## Unreleased

- An optional module, gamefloat (`-DGEOM_GAMEFLOAT=ON`, off by default), in
  `include/geom/gamefloat/`: a second set of float rules that reproduce an existing engine's
  arithmetic bit for bit, written from the clean-room spec in `lib/cleanroom-spec`. It has its
  own 16-byte-aligned types, a checked division, turn-unit trigonometry, row-vector matrices,
  quaternions, a shift-register random generator and a damped oscillator. With the option off
  the build is unchanged; with it on, the six digests are unchanged too.
- The Wii grid benchmark runs from the Homebrew Channel: it shows the result on the TV, writes
  `sd:/apps/geomgrid/bench.txt` and waits for HOME or RESET. `scripts/wii_card.sh` lays out the
  card folder. The Wii targets build with `-mstrict-align`. The library's results are unchanged.
- The grid's box query is about 10% faster on arm64 (329 to 295 ns a box in bench_grid on an
  M-series Mac); the build and the path query use the same min and max. The digests are unchanged. Triangles with a NaN coordinate are
  now documented as unsupported input; they can be listed and found differently than before.

## 0.2.1 (2026-12-16)

- `GEOM_VERSION_NUMBER` has no casts, so `#if GEOM_VERSION_NUMBER >= ...` works. Its value is
  unchanged.

## 0.2.0 (2026-12-16)

- `geom_exp2f` in the new `geom/exp.h`: 2^x over the whole float range, correctly rounded on
  every float in [-150, 128] against double libm, with integer x exact.
- A sixth determinism digest section for exp2. The other five digests are unchanged.
- `GEOM_VERSION_MAJOR`, `_MINOR`, `_PATCH`, `GEOM_VERSION`, `GEOM_VERSION_NUMBER` and
  `geom_version()`.
- `geom_grid_box` tests each list entry against the box before working out whether the triangle
  was already reported from an earlier cell. Same results in the same order; about 16% faster
  on the Mac for player-sized boxes, and a third of the emulated cycles in Dolphin.
  `test/bench_grid.c` times it.

## 0.1.0

The first release: vectors, 4x4 matrices, quaternions, trigonometry without libm, shape tests,
sphere sweeps, and the uniform grid, with five determinism digest sections.
