# Changelog

geom follows semantic versioning. A new function raises the minor number. Any change to what
an existing function returns, and so to a determinism digest, raises the major number, since
code that replays recorded inputs depends on those bits, and so does removing a function. A fix that changes no result raises
the patch number.

## 3.1.0

New functions only. The four digests from 3.0.0 are the same, and `GEOM_F32_REVISION` is still 1.

- `geom/mover.h`, rigid objects that move during a step, given as a pose at each end of it.
  `geom_mover_displacement` and `geom_mover_carry_point` carry a character that stands on one,
  `geom_mover_carry_dir` does the same for a direction, and `geom_sweep_sphere_mover` sweeps a sphere
  against its triangles, including a sphere that stands still. `geom_mover_pose_is_rigid` says
  whether the sweep can use a pose.
- `geom/slide.h`: `geom_slide_sphere` moves a sphere-shaped character and slides it along what it
  hits. The world is a callback, so it can mix triangles, a grid and moving objects.
- `geom/kinds.h`, spheres with bits for what they are and what they look for. `geom_kinds_touching`
  lists the ones a sphere touches, and `geom_kinds_pairs` every pair where one finds the other.
- Three determinism digest sections for them.

## 3.0.0

geom is split into three libraries. No function returns anything different, and `GEOM_F32_REVISION`
is still 1.

- The math functions moved to a new library, samebits: `geom_sinf` and the other float functions,
  the fx module and the f64 module. They're now `sb_sinf`, `sb_fx_sin`, `sb_f64_sin` and so on, in
  `samebits/samebits.h`, `samebits/fx.h` and `samebits/f64.h`. `GEOM_F64_REVISION` is
  `SB_F64_REVISION`, still 2, and `GEOM_FX_REVISION` is `SB_FX_REVISION`, still 1.
- The gamefloat module moved to a new library, goalmath, where `geom_gf_v_dot` is `gm_v_dot` and
  `GeomGfVec4` is `GmVec4`. goalmath isn't published yet, so a project that uses gamefloat can stay on geom 2.1.
- What's left in geom is types, vec, mat4, quat, shapes, query, sweep and grid. It links samebits,
  which it looks for beside its own folder or in `SAMEBITS_DIR`, and uses an existing `samebits`
  target when the project has one. `geom/geom.h` doesn't include samebits's headers.
- The options `GEOM_FX`, `GEOM_F64` and `GEOM_GAMEFLOAT` are gone, with the macros of the same names.
- `GEOM_F32_REVISION` covers only the functions that are still here; samebits has
  `SB_F32_REVISION` for the float functions that moved. The digests for each part are 2.1.0's.
- `GEOM_WII_ROOT` covers geom's square roots only; samebits has the sine and cosine speedups and its own `SB_WII_ROOT`.
- `docs/migrating-3.md` lists every old name with the new one, and `scripts/migrate3.py` renames
  them in a folder of C and C++ files.
- `scripts/run_wii.sh` only builds when `WII_RUN` isn't set, and takes its alignment scan from
  `WII_ALIGN_SCAN`.

## 2.1.2 (2026-12-22)

No result changes.

- `GEOM_WII_ROOT` is on by default. On a Wii, the square root from the processor's estimate gave
  `sqrtf`'s bits for every float in [1, 4) and for 300,000 others.

## 2.1.1 (2026-12-22)

No result changes.

- `geom_mat4_mul` and `geom_mat4_mul_affine` are written out so that a compiler needn't copy or reload
  anything. In Dolphin, which counts instructions, they take 40 to 47% less time on the Wii.
- `geom_sinf` and `geom_cosf` work out only the polynomial they need.
- `GEOM_WII_ROOT`, off by default: square roots on the Wii from the processor's estimate, refined to
  `sqrtf`'s bits (`src/root.h`). The Wii test program compares it with `sqrtf` for every float in [1, 4).
  That passes in Dolphin and hasn't been run on a console, which is why it's off.

## 2.1.0 (2026-12-21)

- `GEOM_F32_REVISION` in `include/geom/geom.h`, for the float functions, and `GEOM_FX_REVISION` in
  `include/geom/fx/fx.h`, for the fx module: integers that go up whenever a function they cover
  gives a different result for any input, as `GEOM_F64_REVISION` does for f64. Both are 1, and no
  result changed.
- `test/revisions.h` lists the digests for each revision, and the digest test fails when the results
  and a revision don't go together.

## 2.0.0 (2026-12-21)

- The dtab module is removed: `include/geom/dtab/`, its functions and tables, and the CMake options
  `GEOM_DTAB`, `GEOM_DTAB_LIBM` and `GEOM_DTAB_EXTENDED`. Its tables covered one module player's
  inputs, and `geom_f64_log`, `geom_f64_sin` and `geom_f64_exp2` give the same bits for all 56,275
  of their entries (1.0.0 checked each one). Code that still needs dtab can stay on 1.0.0 or earlier.
- Removing functions is why this is a major version. Nothing else changes: every other function
  returns what it did in 1.0.0, and `GEOM_F64_REVISION` stays at 2.

## 1.0.0 (2026-12-21)

- `geom_f64_exp2` is correctly rounded: it returns the double nearest to 2^x for every x. When its
  first step, which is the old code, can't tell which double that is, about one time in 23, a
  second one in 128-bit integers can. `docs/f64.md` gives the argument, which rests on Lefèvre and
  Muller's published worst cases for 2^x. About 1 result in 500 changes, by 1 ulp.
- `GEOM_F64_REVISION` is 2, since exp2 returns different bits, and that's also why this is a major
  version. Every other function in geom returns what it did in 0.8.0, `geom_f64_exp` and
  `geom_f64_pow` included.
- With `GEOM_DTAB` built too, `test_f64_dtab` checks f64's log, sin and exp2 against every entry
  of the dtab tables, core and extended. All 56,275 match; with revision 1's exp2, 37 didn't.
- 424 more bytes of tables, 5,912 in all.

## 0.8.0 (2026-12-21)

- `GEOM_F64_REVISION` in `include/geom/f64/f64.h`, an integer that goes up whenever an f64 function
  returns different bits for any argument. Programs that have to agree on results can compare it,
  and replays can record it. It's 1, for the results 0.7.0 gives; no result changed.
- `test/f64/f64_revisions.h` lists the f64 digest for each revision, and the digest test fails when
  the results and the revision don't go together.

## 0.7.0 (2026-12-21)

- A new module, f64 (`-DGEOM_F64`, on by default), in `include/geom/f64/f64.h`: `geom_f64_sin`,
  `_cos`, `_sincos`, `_tan`, `_asin`, `_acos`, `_atan`, `_atan2`, `_exp`, `_exp2`, `_log`, `_log2`
  and `_pow`, in double precision, for any double. The same bits on every platform, C99 Annex F's
  special values, and one bit pattern for every NaN. The largest error found is 0.731 ulp, and
  results that a double holds exactly are exact. 5,488 bytes of tables, from
  `scripts/gen_f64_tables.py`; `docs/f64.md` has the methods and the error analysis.
- With f64 on, the digest test has a section for it, `f64`, after all the others. The other
  digests are unchanged. With `-DGEOM_F64=OFF` the build is the same as 0.6.0's apart from the
  version number.
- The f64 sources stop with an `#error` under `-ffast-math`, which geom has never supported. A
  build that uses it anyway needs `-DGEOM_F64=OFF`.
- `scripts/f64_search.c` looks for the module's largest errors with GNU MPFR, and
  `scripts/gen_f64_vectors.py` checks it against mpmath and writes the cases ctest uses.
  `test/f64/bench_f64.c` times it.

## 0.6.0 (2026-12-17)

- A new module, fx (`-DGEOM_FX`, on by default), in `include/geom/fx/fx.h`: `geom_fx_sin`,
  `geom_fx_cos`, `geom_fx_sincos` and `geom_fx_exp2` in 16.16 fixed point, with angles in Q16
  turns. Integer arithmetic only (int32 and int64 multiplies, adds and shifts), no libm, for
  builds with no FPU. Every result is correctly rounded: sine and cosine on all 65,536 angles,
  exp2 on its whole range, which saturates to INT32_MAX from 15.0 up and gives 0 from -17.0
  down. 2,568 bytes of tables, from `scripts/gen_fx_tables.py`, which also checks a Python copy
  of the arithmetic on every input.
- With fx on, the digest test has a section for it, `fx`, after any dtab sections. The other
  digests are unchanged. With `-DGEOM_FX=OFF` the build is the same as 0.5.0's apart from the
  version number.

## 0.5.0 (2026-12-16)

- `-DGEOM_DTAB_EXTENDED=ON` (with `GEOM_DTAB`, off by default) adds six extended dtab tables,
  425,976 bytes, each with its own id and sha256 pin: the pitch envelope for pe -22783..-1 and
  2049..24832, the inputs where the player's product with some 32-bit period depends on the
  value, and the four cutoff forms for x 128..2047. The core tables are unchanged.
- Ten `_or_libm` functions, such as `geom_dtab_penv_or_libm(pe, &from)`, take any input the
  player can form and return the core table's entry, else the extended table's when it's
  built, else the C library's `log`, `sin` or `exp2`, saying which in `from`. The existing ten
  functions return the same values as in 0.4.0, NaN outside the core domains included.
- `geom_dtab_extended()`, the extended table ids `GEOM_DTAB_TABLE_PENV_LO` to
  `GEOM_DTAB_TABLE_CUT_120_EXT` and `GEOM_DTAB_TABLE_ALL`, and the extended domain macros.
- With the extended tables built, the digest test has an eighth section over them. The other
  seven digests are unchanged.
- The generator's re-checks follow the answers in section 10.5 of the module player's spec: the
  pitch envelope over every int32 period, the cutoff on the stored filter values, and the ln
  check on the gain. They all pass on macOS arm64 and on Linux arm64 (glibc 2.41).

## 0.4.0 (2026-12-16)

- An optional module, dtab (`-DGEOM_DTAB=ON`, off by default), in `include/geom/dtab/`:
  double-precision ln, sin and powers of two over ten small integer domains, read from tables
  of correctly rounded values, for a module player. `scripts/gen_dtab_tables.py`
  generates the tables in integer arithmetic, pins each by sha256, and checks the pins and the
  player's use of each value against the host libm. About 24 KB of tables.
- `-DGEOM_DTAB_LIBM=ON` makes the dtab functions call the C library's `log`, `sin` and `pow`
  instead, to compare a platform's libm with the tables.
- With dtab on, the digest test has a seventh section over its tables. With it off, the build
  and the six digests are unchanged, and only the version number differs from 0.3.0.

## 0.3.0 (2026-12-16)

- An optional module, gamefloat (`-DGEOM_GAMEFLOAT=ON`, off by default), in
  `include/geom/gamefloat/`: a second set of float rules that reproduce an existing engine's
  arithmetic bit for bit, written from a clean-room specification of it. It has its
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
