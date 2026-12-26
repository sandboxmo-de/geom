# geom

Vectors and collision in C99 that give the same bits on every platform. geom has vectors, 4x4
matrices, quaternions, shape tests, sphere sweeps against still and moving triangles, a slide for
sphere-shaped characters, and a uniform grid over static triangles. It was written for the Sandbox
framework's core and is meant for any project that needs a simulation to replay identically on
macOS, Windows, Linux, the Wii and the web.

geom doesn't allocate and has no global state. It needs the C library's `sqrtf` and the samebits
library, whose sine, cosine, tangent and arctangent are under geom's rotations. It compiles as C99
and as C++11.

samebits also has the rest of the elementary functions, in single precision, double precision and
fixed point. geom's headers don't include its headers, so code that calls them includes
`samebits/samebits.h`, `samebits/fx.h` or `samebits/f64.h` itself; linking geom is enough to find
them. Code written for geom 2 needs some renaming, which `docs/migrating-3.md` lists and
`scripts/migrate3.py` does.

## Conventions

- Right-handed, y up, meters, radians.
- `GeomVec3` is three floats, 12 bytes, 4-byte aligned, with the layout of the framework's
  `SbxVec3`. `GeomVec4` and `GeomQuat` are four floats.
- `GeomMat4` is 16 floats, column-major, with the translation in elements 12 to 14, for column
  vectors (`M * p`), with the layout of `SbxMat4`. `geom_mat4_mul(a, b)` is `a * b`, which
  applies `b` first.
- Quaternions are stored x, y, z, w. `geom_quat_mul(a, b)` applies `b` first.
- Triangles are counter-clockwise seen from the front. Sweeps and ray tests are two-sided
  unless a function says otherwise.
- Nothing needs more than 4-byte alignment. The Wii traps on a misaligned float load, so this
  matters there.
- Output pointers may point at an input.

`test/test_layout.c` checks the layout against the framework's own headers with static asserts,
including that the framework's `SbxWorldTri` can be passed straight to geom's strided sweep and
grid functions.

## Modules

Headers are in `include/geom/`. `geom/geom.h` includes all of them, and each header documents
its functions.

| Header | What's in it |
| --- | --- |
| `types.h` | `GeomVec3`, `GeomVec4`, `GeomQuat`, `GeomMat4`, `GeomAabb`, `GeomSphere`, `GeomPlane`, `GeomTri`, `GeomRay`, `GeomSegment` |
| `vec.h` | `geom_v3_*`: add, sub, scale, mul, neg, add_scaled, dot, cross, len, len_sq, dist, dist_sq, normalize, normalize_or, lerp, min, max, abs, equal. `geom_v4_*`: add, sub, scale, dot, lerp, from_v3, xyz |
| `mat4.h` | identity, translation, scaling, rotation_x/y/z, from_trs, mul, mul_affine, transpose, determinant, inverse, affine_inverse, transform_point, transform_dir, transform_v4, project_point, get_translation, look_at, perspective (GL's -1..1 depth or 0..1, chosen explicitly) |
| `quat.h` | identity, mul, conjugate, inverse, dot, normalize, from_axis_angle, from_mat4, to_mat4, rotate, slerp, nlerp |
| `shapes.h` | AABB (from points, triangle or sphere; union, expand, overlap, contains, closest point), sphere overlap tests, planes, triangle normal, area and degeneracy, rays, segment closest point |
| `query.h` | `geom_ray_tri`, `geom_segment_tri`, `geom_ray_aabb`, `geom_segment_aabb`, `geom_closest_point_tri`, `geom_sphere_tri` |
| `sweep.h` | `geom_sweep_sphere_tri`, `_tris` (an array), `_mesh` (vertices and indices), `_list` (strided records and an index list, such as `sbx_world_tris_in_box`'s output over `sbx_world_static`'s array), `geom_sweep_sphere_sphere` |
| `grid.h` | `geom_grid_refs_needed`, `geom_grid_build` into caller memory, `geom_grid_box`, `geom_grid_path` (a segment or swept sphere), `geom_grid_ray`, `geom_grid_sweep_sphere` |
| `mover.h` | Rigid objects with a pose at each end of a step: `geom_mover_displacement`, `geom_mover_carry_point`, `geom_mover_carry_dir`, `geom_mover_pose_is_rigid`, `geom_sweep_sphere_mover` |
| `slide.h` | `geom_slide_sphere`: collide and slide in one call, against a world given as a sweep callback |
| `kinds.h` | Spheres with bits for what they are and what they look for: `geom_kinds_touching`, `geom_kinds_pairs` |

A sweep returns the earliest time of impact in [0, 1], the contact point, the unit normal from
the contact toward the sphere's center, which triangle, and which feature of it (face, edge or
corner). A sphere that starts out touching a triangle is a hit at t = 0, flagged
`started_inside`, unless it's moving away from it.

`geom_sweep_sphere_mover` is exact for objects that slide and an approximation for ones that turn;
`geom/mover.h` has the bound on its error. `geom/slide.h` lists what a slide guarantees.

## Determinism

### Build flags

geom gives identical results only when no multiply and add are fused into one rounding.

| Compiler | Flag |
| --- | --- |
| GCC, Clang, Emscripten, devkitPPC | `-ffp-contract=off` |
| clang-cl | `/clang:-ffp-contract=off` |
| MSVC | `/fp:precise` (the default), and never `/fp:contract` or `/fp:fast` |

geom's CMake target sets the right one as a PUBLIC compile option, so it applies to geom's sources
and to every target that links geom. **If you compile geom's `.c` files into your own project
without its CMake target, you must add the flag yourself.** Without it, GCC fuses by default in its
GNU modes, and Clang does on ARM. A fused multiply-add on the Wii or on arm64 then changes the
results, and the determinism digests stop matching. Building by hand with `-ffp-contract=fast`
changes every digest but the last on macOS arm64. Never build geom with `-ffast-math` or anything
that implies it. The MSVC line hasn't been tested, since no MSVC is at hand; the Windows build here
uses llvm-mingw's Clang.

### Floating-point environment

geom assumes round-to-nearest and IEEE denormals (no flush to zero). libogc starts a Wii
program's main thread with FPSCR[NI] set, which flushes denormals. Clear it with
`__asm__ volatile("mtfsb0 29")` on each thread that uses geom, as `test/wii/wii_main.c` does.
With NI left set, results that go through a denormal differ from the other platforms'.

### The digest test

`test/determinism.c` runs every function over a large fixed set of inputs and hashes the bit
patterns of the results with FNV-1a, in seven sections: vectors, matrices and quaternions; shapes
and queries; sweeps; the grid; moving objects; slides; and spheres by kind. Inputs come from integer
arithmetic only, with one random draw per statement, since C doesn't fix the order a call's
arguments are evaluated in. NaNs are hashed as one value. The expected digests are in
`test/revisions.h`. samebits has a digest test of its own for the functions in it.

| Platform | Compiler | How it ran | Result |
| --- | --- | --- | --- |
| macOS arm64 | Apple Clang 21 | ctest, debug and release, and with the address and undefined-behavior sanitizers | all match |
| macOS x86_64 | Apple Clang 21 | ctest under Rosetta | all match |
| Windows x64 | llvm-mingw Clang | ctest, every program under CrossOver | all match |
| Linux arm64 | GCC 14.2 | ctest in Docker, at `-O0`, `-O2` and `-O3 -flto` | all match |
| Wii | devkitPPC GCC | the digest test, in headless Dolphin | all match |
| WebAssembly | Emscripten 6.0.13 | ctest under node | all match |

The table is for 3.1.0. Dolphin emulates Broadway's FPU closely, but a run on a real Wii would settle it.

If a change to geom is meant to change results, raise the revision below, add the new digests
from one platform and confirm the others match them.

### Revisions

`GEOM_F32_REVISION` in `geom/geom.h` is an integer that goes up by one when any geom function gives a
different result for any input, and stays put otherwise, new functions included. Rotations also
depend on samebits's trigonometry, which has its own number, `SB_F32_REVISION`. Programs that have to
agree on every result, such as peers in a networked game, can compare both when they connect, and a
replay can record them.

The digest test fails when results change and the number doesn't. The digests are samples, so
anyone changing the arithmetic raises the number unless they can show that no result moves. The
sign and payload of a NaN aren't covered, since the hardware picks them.

## Building

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cd build && ctest --output-on-failure
```

CMake looks for samebits in a `samebits` folder beside geom's, or wherever `SAMEBITS_DIR` says. In a
project that has already added a `samebits` target, geom links that one.

Tests build by default when geom is the top-level project. In another project,
`add_subdirectory(geom)` and link `geom` (or `geom::geom`). samebits and the flag above come with it.

`test_layout` needs the framework's headers and is skipped when it doesn't find them. Point
`GEOM_SANDBOX_INCLUDE` at the framework's include folder if they're somewhere other than the
default in `test/CMakeLists.txt`. They're only read for the layout checks; geom itself doesn't
depend on the framework.

`test_cxx` compiles every geom source as C++11 into a separate library and runs a C++
program against it.

Other platforms:

- `scripts/run_nova_docker.sh [image]`: Linux arm64 in a Debian trixie arm64 docker image with
  gcc, cmake and ninja (`NOVA_IMAGE`, default `nova-dev`).
- `scripts/run_wii.sh`: builds the digest test as a DOL with devkitPro's Wii toolchain and, when
  `WII_RUN` names a runner script, runs it in headless Dolphin. `scripts/run_wii.sh 600 geom_bench_grid_wii` runs the grid timing.
- `scripts/wii_card.sh [dir]`: lays out `apps/geomgrid/{boot.dol,meta.xml}` for the Homebrew
  Channel (default `local/card`). The timing shows its result on the TV and writes
  `sd:/apps/geomgrid/bench.txt`; started from a loader it waits for HOME or RESET.
- Windows: configure with an llvm-mingw toolchain file and run the test programs under Wine or
  CrossOver.
- Emscripten: `emcmake cmake -S . -B build-wasm`, then `ctest` in that folder.

## The grid and the framework's world.c

`geom/grid.h` starts from the grid in the framework's `src/world.c`. These are kept:

- The layout: a grid over x and z with the same number of cells along each side (64 by
  default), cell sizes from the triangles' extent, a minimum span of 0.001, and points beyond
  the edge clamped into the edge cells. `cell_start` has one more entry than there are cells,
  and each cell lists its triangles in increasing index order.
- The build: a triangle goes in every cell its x-z bounding box touches. When the entries won't
  fit it fails with the grid left empty (`GEOM_GRID_FULL`, like `SBX_ERR_FULL`).
- Box queries return the same triangles in the same order as `sbx_world_tris_in_box`.
  `test/test_grid.c` checks this against a copy of world.c's stamp-based loop over 2000 random
  boxes.
- `geom_grid_ray` is `sbx_world_ray`'s static half: the same Möller-Trumbore test and
  tolerance, the earliest t with the first visited winning a tie, and the normal turned toward
  the segment's start with the `back` flag.

These are different:

1. **No stamps.** world.c keeps a stamp per triangle so a query reports each one once, and the
   query writes to the world. geom reports a triangle only from the first cell, in visiting
   order, that both lists it and is in the query's area, which it finds from the triangle's
   corners. Queries take a `const GeomGrid*`, can run at the same time on several threads, and
   need no per-triangle memory.
2. **Caller memory.** world.c takes its arrays from an arena and sizes the entry list as
   `max_tri_refs`, or four times `max_tris`. geom takes `cell_start` and `refs` from the caller,
   and `geom_grid_refs_needed` gives the exact count first.
3. **Paths visit fewer cells.** world.c's ray visits every cell in the segment's x-z bounding
   box. `geom_grid_path`, `geom_grid_ray` and `geom_grid_sweep_sphere` visit, row by row, only
   the cells within the radius (plus a hundredth of a cell for rounding) of the path. On a long
   diagonal that's far fewer cells. The order is still row-major, but a triangle's first visited
   cell can come later than in world.c. When two triangles are hit at exactly the same t, the
   tie can go to a different one.
4. **Paths filter by bounding box.** Path candidates have to touch the swept volume's bounding
   box. world.c's ray tests every triangle in its cells.
5. **Flags are optional.** The records can be any struct that starts with three corners.
   `flags_offset` names where a `uint32_t` of flags sits for `skip_flags`, so `SbxWorldTri`
   works as is (`offsetof(SbxWorldTri, flags)`).
6. **NaN handling.** world.c's ray test lets a NaN determinant or t through as a hit
   candidate. geom rejects them, and a path query with a NaN or infinite end finds nothing.
7. **Normals elsewhere.** `geom_grid_ray` computes its normal the way world.c does, dividing by
   the length. `geom_tri_normal` and the sweeps multiply by the reciprocal of the length, which
   can differ in the last bit.

The solids, water, bodies and touch list in world.c are outside geom's scope.

### Box query timing

`test/bench_grid.c` times `geom_grid_box` against the copy of world.c's stamp loop that
`test/test_grid.c` uses. It isn't part of ctest; run `build/test/bench_grid` by hand. The mesh
is 40,200 triangles over 640 m by 640 m (terrain quads, props bunched in clusters, mid-sized
pieces and a few large walls), in 64 by 64 cells of 10 m, with 200,000 boxes of 1 to 4 m placed
where a player would be. A box visits 1.5 cells and 40 list entries on average and finds 3
triangles. The program checks that all the queries return the same lists in the same order.

The test's copy calls `geom_aabb_from_points` and `geom_aabb_overlap` for each entry. world.c
may compile to something tighter, so the program also times the stamp loop with that test
written out in place. Nanoseconds per box, best of 7 passes on macOS arm64 (Apple Clang, -O3),
and best of 5 over 20,000 boxes on a Wii and in Dolphin (`scripts/run_wii.sh 600 geom_bench_grid_wii`).
The Wii column was measured with geom 0.2.1; two runs a day apart agreed to within 1 ns.

| Query | macOS arm64 | Wii | Wii in Dolphin |
| --- | ---: | ---: | ---: |
| `geom_grid_box` | 335 | 9,076 | 4,400 |
| stamp loop, as in `test_grid.c` | 740 | 32,865 | 29,000 |
| stamp loop, box test in place | 270 | 7,484 | 2,160 |

Dolphin advances the Wii's time base by its own count of emulated cycles. It doesn't model
Broadway's caches or pipeline, and this mesh (1.8 MB of triangles) is far bigger than
Broadway's 256 KB L2, so the Dolphin column is closer to an instruction count than a time. On the
Wii, waiting for memory takes a large share of every query, and `geom_grid_box` is about 20% behind
the in-place stamp loop where Dolphin has it at twice the time.

`geom_grid_box` tests each entry against the box first and only then checks whether the
triangle belongs to an earlier cell. That check is free in the box's first row and column,
which is most of the cells a player-sized box covers. Most of the time goes to the box test
itself: of the 40 entries a box visits, 36 are distinct triangles, and the stamp loop tests all
of those too, so the remaining gap to the in-place stamp loop is in that per-entry test.
Storing each triangle's cell range at build time would only save work on the 3 or so entries
that pass it, which isn't worth asking callers for more memory.

## Versions

`geom/geom.h` defines `GEOM_VERSION_MAJOR`, `GEOM_VERSION_MINOR`, `GEOM_VERSION_PATCH`, the
string `GEOM_VERSION` and `GEOM_VERSION_NUMBER` (major << 16 | minor << 8 | patch), and
`geom_version()` returns the number the library was built with. CHANGELOG.md lists the releases,
and each is tagged `vX.Y.Z`.

New functions arrive in a minor release. Any change to a determinism digest means a major
release, even when the change is a fix, because a digest only moves when some existing function
returns different bits, and that breaks replays recorded against the old ones. Removing a function is a
major release too. A change that
leaves every result alone, such as making something faster, is a patch release.

## License

MIT; see LICENSE. docs/provenance.md says what each module was written from.
