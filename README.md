# geom

Math and collision in C99 that give the same bits on every platform. geom has vectors, 4x4
matrices, quaternions, trigonometry and a base-2 exponential written without libm, the usual
elementary functions in double precision, sine, cosine and 2^x in 16.16 fixed point for builds
with no floating point, shape tests, sphere sweeps against triangles, and a uniform grid over
static triangles. It was written for the Sandbox framework's
core (os/sandbox) and is meant for any project that needs a simulation to replay identically on
macOS, Windows, Linux, the Wii and the web.

geom doesn't allocate, has no global state and needs nothing but the C library's `sqrtf`. It
compiles as C99 and as C++11.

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
| `trig.h` | `geom_sinf`, `geom_cosf`, `geom_sincosf`, `geom_tanf`, `geom_atanf`, `geom_atan2f`, `geom_asinf`, `geom_acosf` |
| `exp.h` | `geom_exp2f` |
| `shapes.h` | AABB (from points, triangle or sphere; union, expand, overlap, contains, closest point), sphere overlap tests, planes, triangle normal, area and degeneracy, rays, segment closest point |
| `query.h` | `geom_ray_tri`, `geom_segment_tri`, `geom_ray_aabb`, `geom_segment_aabb`, `geom_closest_point_tri`, `geom_sphere_tri` |
| `sweep.h` | `geom_sweep_sphere_tri`, `_tris` (an array), `_mesh` (vertices and indices), `_list` (strided records and an index list, such as `sbx_world_tris_in_box`'s output over `sbx_world_static`'s array), `geom_sweep_sphere_sphere` |
| `fx/fx.h` | `geom_fx_sin`, `geom_fx_cos`, `geom_fx_sincos`, `geom_fx_exp2` in 16.16 fixed point (not included by `geom.h`) |
| `f64/f64.h` | `geom_f64_sin`, `_cos`, `_sincos`, `_tan`, `_asin`, `_acos`, `_atan`, `_atan2`, `_exp`, `_exp2`, `_log`, `_log2`, `_pow` in double precision (not included by `geom.h`) |
| `grid.h` | `geom_grid_refs_needed`, `geom_grid_build` into caller memory, `geom_grid_box`, `geom_grid_path` (a segment or swept sphere), `geom_grid_ray`, `geom_grid_sweep_sphere` |

A sweep returns the earliest time of impact in [0, 1], the contact point, the unit normal from
the contact toward the sphere's center, which triangle, and which feature of it (face, edge or
corner). A sphere that starts out touching a triangle is a hit at t = 0, flagged
`started_inside`, unless it's moving away from it.

## The fx module

`include/geom/fx/fx.h` (prefix `geom_fx_`) has sine, cosine and 2^x in 16.16 fixed point, for
builds with no floating point at all, such as an ARM7TDMI with no FPU. It uses only int32 and
int64 multiplies, adds and shifts, and 2,568 bytes of constant tables: no floats, no division
and no libm. Every result is the correctly rounded Q16 value, on every input.

It's built by default (`GEOM_FX`, ON). Unlike gamefloat and dtab it isn't tied to one engine or
one player, it's small, and it has no platform differences to opt into, so a fixed-point build
can use it without setting anything; a program that doesn't call it doesn't link it, since geom
is a static library. With `-DGEOM_FX=OFF` the library's objects are byte for byte the ones
0.5.0 built, apart from the version number in `version.c`.

| Function | Value | Input | Result |
| --- | --- | --- | --- |
| `geom_fx_sin(t)`, `geom_fx_cos(t)` | sin, cos of 2 pi t / 65536 | any int32; 65536 is a turn, only the low 16 bits matter | -65536..65536 |
| `geom_fx_sincos(t, &s, &c)` | both, the same values | as above | |
| `geom_fx_exp2(x)` | 2^(x / 65536) | any int32 | 0..INT32_MAX |

exp2 is correctly rounded for x in -1114111..983039 (`GEOM_FX_EXP2_MIN` to `GEOM_FX_EXP2_MAX`,
-17 + 2^-16 to 15 - 2^-16), where the result goes from 1 to 2,147,460,935. From x = 983040
(15.0) up the true value is at least 2^31 and the result saturates to INT32_MAX. At x = -1114112
(-17.0) the value is exactly half a unit, which rounds to even, to 0, and below that it's 0 too.
Integer exponents give their power of two exactly. sin(0) is 0, sin of a quarter turn is
exactly 65536, sin(-t) = -sin(t) and cos(t) = sin(t + 16384) for every t, and both repeat every
65536.

**How.** Sine folds the angle into the first quarter turn, x = 64 i + r with r in -32..31, and
uses sin(a + d) = sin a - sin a (1 - cos d) + cos a sin d with a = 2 pi i / 1024 from a
256-entry table and the two small terms of d = 2 pi r / 65536 from 33-entry tables. It adds that
up in Q62 in a uint64 and rounds once. 2^x splits x into its integer part k and 16 fraction bits,
takes 2^(fraction) as the product of three Q63 table entries (6, 5 and 5 bits of the fraction)
with two 64 x 64-bit high products built from 32 x 32-bit ones, and shifts by k with rounding.

| Table | Entries | Bytes |
| --- | --- | ---: |
| sin(2 pi i / 1024) in Q40, as 32 + 8 bits | 256 | 1,280 |
| sin d in Q40, 1 - cos d in Q48 | 2 x 33 | 264 |
| 2^(h / 64), 2^(m / 2048), 2^(l / 65536) in Q63 | 64 + 32 + 32 | 1,024 |

The sine table needs its 8 extra bits. With sin a in Q32 alone, four angles in a turn (3679
turns and its mirror images, where sin x * 65536 is within 6e-6 of a half) come out one unit off.
The low bytes cost 256 bytes and one byte load.

**Checks.** `scripts/gen_fx_tables.py` works out the references in integer arithmetic: pi from
Machin's formula, ln 2 from 2 atanh(1/3), sin and e^x from their Taylor series, all with 128
fraction bits and an error bound, and it stops if any rounding can't be decided from them. With
mpmath installed it compares every reference with mpmath at 200 bits. It writes the tables, then
runs a Python copy of `src/fx/fx.c`'s integer arithmetic, which gives the C code's bits, on all
65,536 angles for each of sine and cosine, every exp2 input from -18.0 up to 16.0 (2,228,224
of them), and 200,005 int32 values spread over the whole range, and fails if any result differs
from the correctly rounded one. None does: the max error is 0 units for all three functions. It
writes FNV-1a digests of the correctly rounded results to `test/fx/fx_expected.h`, and
`test/fx/test_fx.c` checks the C functions against them block by block, on every angle and every
exp2 input in [-18, 16), along with the properties above. As a second opinion the test also
rounds the host libm's double `sin`, `cos` and `exp2`; on macOS arm64 and on Linux arm64 (glibc)
that agrees on every input too.

**No floating point.** `src/fx/fx.c` built with `clang --target=armv4t-none-eabi
-mcpu=arm7tdmi -mfloat-abi=soft -ffreestanding` at -O0, -O2 and -Os has no floating-point or
coprocessor instructions and, in ARM mode, no calls at all; the 64-bit products are `umull` and
`umlal`, and the code is 640 bytes at -O2. In Thumb mode, which has no long multiply, it calls
the compiler's integer helpers `__aeabi_lmul`, `__aeabi_llsl` and `__aeabi_llsr`, and nothing
else.

## The f64 module

`include/geom/f64/f64.h` (prefix `geom_f64_`) has the elementary functions of a C library in double
precision, with the same bits on every platform: `sin`, `cos`, `sincos`, `tan`, `asin`, `acos`,
`atan`, `atan2`, `exp`, `exp2`, `log`, `log2` and `pow`. It's for code that computes in doubles and
has to agree across platforms, such as an evaluator for user-written expressions.

It's built by default (`GEOM_F64`, ON), for the reasons fx is: it isn't tied to one engine or
player, there are no platform differences to opt into, and a program that doesn't call it doesn't
link it. It's bigger than fx, with 5.9 KB of tables and about 13.6 KB of code on arm64. With
`-DGEOM_F64=OFF` the library's objects are byte for byte the ones 0.6.0 built, apart from the
version number in `version.c`.

- Any double is a valid argument: subnormals, infinities, NaNs, and angles up to the largest
  double, reduced with as many bits of pi as they need. Special values follow C99 Annex F, signed
  zeros included. errno isn't touched, and the exception flags mean nothing.
- **NaNs.** Every NaN returned is `GEOM_F64_NAN_BITS`, 0x7FF8000000000000, whatever NaN came in.
  Processors choose the sign and payload of a NaN differently, so passing one through would break
  the promise of equal bits.
- **Exact results.** Whenever the exact result is a double, that's what's returned: `pow(x, y)` for
  any such x and y (`pow(3, 33)`, `pow(2.25, 1.5)`, `pow(x, 1)`), `exp2(n)` down to 2^-1074,
  `log2` of every power of two, `exp(0)`, `log(1)`, `cos(0)`, `acos(1)`.
- Subnormal results are rounded once.

| Function | Max error found, ulp | Before the last rounding | Not correctly rounded |
| --- | ---: | ---: | ---: |
| sin | 0.670 | 0.172 | 0.36% |
| cos | 0.670 | 0.171 | 0.25% |
| tan | 0.672 | 0.174 | 0.44% |
| asin | 0.731 | 0.235 | 1.63% |
| acos | 0.686 | 0.200 | 0.72% |
| atan | 0.647 | 0.148 | 0.42% |
| atan2 | 0.665 | 0.148 | 0.30% |
| exp | 0.517 | 0.017 | 0.18% |
| exp2 | 0.500 | 0.019 | 0 |
| log | 0.504 | 0.004 | 0.06% |
| log2 | 0.503 | 0.003 | 0.05% |
| pow | 0.557 | 0.062 | 0.18% |

These are the largest from 40 million inputs a function (160 million for asin and pow) against MPFR
and 3 million against mpmath, picked in each function's hard regions as well as over its whole
domain; the last column is from the 3 million. "Before the last rounding" is the error of the
two-part sum each function ends with, from the MPFR run; 0.5 plus that is about as large as an
error can get. These are measurements, not proofs, except for exp2.

**exp2 is correctly rounded**: it returns the double nearest to 2^x, for every x. Its first step is
good to a proved 0.0202 ulp, which decides all but about 4% of arguments. The rest go to a second
step in 128-bit integers, proved to be good to 2^-121 of the result's leading bit. By Lefèvre and
Muller's exhaustive search, 2^-113 is enough for every double. `docs/f64.md` has that argument, the
methods of all the functions, the error analysis and the search.

**How.** Tables of 128 entries or fewer and short polynomials, with double-double arithmetic where
53 bits aren't enough: Cody and Waite's and Payne and Hanek's argument reductions, and Tang-style
table methods for the exponentials and logarithms. pow carries ln x to about 67 bits. There's no
fused multiply-add, and `sqrtf` is the only library call.

**Speed.** `build/test/bench_f64`, on an M1 Pro, in ns: over an array, and with each argument waiting
for the last result. libm is macOS's. exp2's figures are averages: 4.5 ns (22 chained) when the
first step decides, and 34 (59 chained) when it doesn't.

| Function | Arguments | geom | libm | geom, chained | libm, chained |
| --- | --- | ---: | ---: | ---: | ---: |
| sin | -0.7 to 0.7 | 7.7 | 1.8 | 31 | 16 |
| sin | -100 to 100 | 12.3 | 4.7 | 43 | 25 |
| sin | 1e7 to 1e9 | 29.2 | 8.3 | 71 | 31 |
| cos | -100 to 100 | 10.6 | 4.7 | 42 | 26 |
| sincos | -100 to 100 | 16.8 | 9.5 | 48 | 28 |
| tan | -100 to 100 | 20.6 | 4.6 | 65 | 27 |
| asin | -1 to 1 | 9.1 | 5.8 | 32 | 28 |
| acos | -1 to 1 | 10.4 | 6.3 | 31 | 26 |
| atan | -5 to 5 | 5.5 | 5.8 | 33 | 26 |
| atan2 | -5 to 5 | 12.1 | 16.9 | 38 | 33 |
| exp | -20 to 20 | 4.1 | 3.5 | 23 | 19 |
| exp2 | -20 to 20 | 7.1 | 2.2 | 25 | 16 |
| log | 0.01 to 100 | 4.9 | 2.7 | 25 | 17 |
| log2 | 0.01 to 100 | 8.1 | 2.7 | 36 | 17 |
| pow | 0.01 to 20 | 20.2 | 9.3 | 54 | 34 |

**Checks.** `test_f64` compares 24,000 results with bits worked out by `scripts/gen_f64_vectors.py`
from mpmath, the largest errors found among them, then the special values, the exact cases and the
symmetries. With `GEOM_DTAB` built, `test_f64_dtab` compares log, sin and exp2 with every entry of
the dtab tables. The digest test has a section for the module.

**Revision.** `GEOM_F64_REVISION` is an integer that goes up whenever any f64 function returns
different bits for any argument, even when the change is a fix. Changes that keep every bit don't
move it, and neither do new functions. Peers in a networked game can compare it, and a replay can
record it. `test/f64/f64_revisions.h` lists the digest of each revision, and the digest test fails
when the results change and the number doesn't. The digest is a sample of about 460,000 inputs,
so anyone changing the module's arithmetic raises the number unless they can show that no result moves.

## The gamefloat module

`-DGEOM_GAMEFLOAT=ON` adds an optional module in `include/geom/gamefloat/` (include
`geom/gamefloat/gamefloat.h`; the prefix is `geom_gf_`). It reproduces another engine's float
arithmetic bit for bit: binary32 in a fixed operation order, a division that gives the largest
float for a zero or NaN divisor, angles in turn units (65536 to a turn) with short sine and
arctangent polynomials, matrices for row vectors, quaternions, a 23-bit shift-register random
generator and a damped oscillator. It was written from a clean-room specification of that
arithmetic (sections a1 to a6, which aren't published), not from that engine's code, and none of geom's own
arithmetic is used in it: geom's functions round differently on purpose.

| Header | What's in it |
| --- | --- |
| `gamefloat/types.h` | `GeomGfVec4`, `GeomGfQuat`, `GeomGfMat4`, `GeomGfTransformQ`, all 16-byte aligned, and `GEOM_GF_ALIGN(n)` for consumers' own structs |
| `gamefloat/float.h` | checked division, float/int conversion, negate, min2/max2, abs_cmp, sqrt_abs, seek, the lerps, the two reciprocal square roots |
| `gamefloat/vec.h` | vector operations, normalizing, cross products, seeking, row-vector transforms, ray against plane |
| `gamefloat/mat.h` | products, quaternion to matrix, axis-angle, the align builders, the basis builders, scale and rotation get/set |
| `gamefloat/quat.h` | products, normalizing, matrix to quaternion, slerp and nlerp, axis turns, the rate-limited turn toward a target |
| `gamefloat/trig.h` | turn-unit sine, cosine, tangent, arcsine, arccosine and arctangent; angle wrapping and seeking |
| `gamefloat/units.h` | game units, the random generator, the damped oscillator |

`GeomGfMat4` holds the same 16 floats as a `GeomMat4` for the same transform (row vectors here,
column vectors there), and `types.h` checks that and the shared field order with static asserts.

The spec's vector files are checked by `test/gamefloat/test_gf_vectors.c` (point
`GEOM_GF_VECTORS` at the spec's `vectors` folder; without it that test is skipped), and
`test/gamefloat/test_gamefloat.c` covers what they don't. All 501,718 records match on macOS
arm64 (-O0 and -O2), Linux arm64 (GCC 14, `scripts/run_nova_docker.sh`, -O0 and -O2), Windows
x64 under CrossOver (-O0 and -O2), Emscripten under node (-O0 and -O2) and the Wii in Dolphin
(`scripts/run_wii.sh 1500 geom_gamefloat_wii`, which reads every vector file from the SD card).

**NaN signs.** A NaN that the arithmetic makes from non-NaN operands (inf - inf, 0 * inf) is
positive on arm64, the PowerPC and the usual WebAssembly hosts, and negative on x86. Only the
checked division reads a NaN's sign (for its result's sign when the divisor is a NaN). Where a
NaN made inside a gamefloat function can reach a checked division, and none of that function's
own inputs was a NaN, the function gives it the arm64 bits first, so x86 answers the same. A NaN
passed in by the caller keeps its sign.

## The dtab module

`-DGEOM_DTAB=ON` adds an optional module in `include/geom/dtab/` (include
`geom/dtab/dtab.h`; the prefix is `geom_dtab_`). It gives double-precision ln, sin and powers
of two over small fixed integer domains, read from generated tables, so a module player's
mixer and filter get the same bits on every platform whatever the C library does. It was
written for libtabby's player, against section 10 of libtabby's player spec, which names each
call, its input domain and the exact double argument the player forms.

| Function | Value | Domain | Entries |
| --- | --- | --- | ---: |
| `geom_dtab_ln(n)` | ln n | 1..67 | 67 |
| `geom_dtab_sin(i)` | sin(i K) | 0..127 | 128 |
| `geom_dtab_arp(k)` | 2^(-k/12) | 0..15 | 16 |
| `geom_dtab_penv(pe)` | 2^(-(pe - 1024)/768) | 0..2048 | 2049 |
| `geom_dtab_res_c1(r)`, `geom_dtab_res_c(r)` | 2^(r C1), 2^(-r C) | 0..127 | 2 x 128 |
| `geom_dtab_cut_c2(x)`, `_c3`, `_24`, `_120` | 2^(x C2), 2^(x C3), 2^(-x/24), 2^(-x/120) | 0..127 | 4 x 128 |

That's 3,028 doubles, 24,224 bytes. The header gives K, C1, C, C2 and C3 as macros and says how
each argument is formed. An input outside its domain gives a NaN. `geom_dtab_table(id)` returns
a table with its first input, count, values and sha256 pin, for code that wants to check the
copy it links.

**How the tables are made.** `scripts/gen_dtab_tables.py` computes every entry in integer
arithmetic: ln 2 from 2 atanh(1/3), ln n by splitting off a power of two and an atanh series,
2^t as 2^floor(t) times e^(f ln 2) by its Taylor series, and sin by its Taylor series, each as
a fixed-point integer with a bound on its error. It rounds both ends of that interval to
double and takes more bits until they agree, so each entry is the correctly rounded double of
the exact function at the exact double argument. It writes `src/dtab/dtab_tables.h`, the pins
in `include/geom/dtab/sha256.h` and the test's bit patterns in `test/dtab/dtab_expected.h`;
`--check` compares instead of writing. It uses nothing outside Python's standard library.

**Pins.** Each table's sha256 is taken over its entries as little-endian doubles in input
order. The spec's own domain tool hashes the same way over ten domains, with mpmath at 200
bits. Five of those domains are exactly a table here (ln, sin, arp and the two resonance
forms), and those pins are equal to the tool's hashes. For the pitch envelope and the four
cutoff forms the tool's domains are wider (pe -32768..32767, x 0..2047); the generator hashes
its own values over those wider domains too and checks them against the tool's hashes. All
ten match.

| Table | sha256 |
| --- | --- |
| ln | `545e4f5659bb05e679e910a6b8b3066dca3033a9582a0827d83d37f9370eb358` |
| sin | `d28921a0d996503b7f39c7335067b6698f805c8ddef090fbc2eb96edee7f6f65` |
| arp | `4f0aa5e5aa5633879fd4af144fb55a52a6f638c7f7bd05b3b3a684a70ece0250` |
| penv | `bc0f42e71d6bba5016f4f87543378c7ead06b50d7c37448e7774a0c607209ba8` |
| res_c1 | `620864c4074f622e81ba634693893b9347f94d375823d4d18ccafce2cb811691` |
| res_c | `d4e39ffe04f29f02ef6593fc90a11d6835445d6873ac37b2c5237ca0450dda82` |
| cut_c2 | `ff9392e4d6af4926ce2bbf2bd52af53e585070e49fa28a8c5758d9441c25a4e9` |
| cut_c3 | `1e9422051a410a02dbbf7e3527517f72db598bcd4bebf23b06b2a6773fa23dbe` |
| cut_24 | `e3abc7238beb0cbecb917298140508bfd68627e070c6da01705baa3310c43183` |
| cut_120 | `1b281ddccb3c873d9104b0e1fc9099b1681957e1b7b4ddfe602a4e06905e1c48` |

**The extended tables.** MO3's raw envelope nodes can give the pitch envelope any 16-bit pe
and the cutoff any x up to 2047. `-DGEOM_DTAB_EXTENDED=ON` (with `GEOM_DTAB`) adds six tables
for the part of that the player needs, 53,247 doubles, 425,976 bytes:

| Table | Inputs | Entries | sha256 |
| --- | --- | ---: | --- |
| penv_lo | pe -22783..-1 | 22,783 | `739e0059616c8498ad3e4e1ee3d75e1a02a8297a639da436cfdeba041b10a23c` |
| penv_hi | pe 2049..24832 | 22,784 | `73de29b95e719e0597ab1f7a1d84b8b8b3f2b1ec79e1c8b6710f1177d412936c` |
| cut_c2_ext | x 128..2047 | 1,920 | `889966b5be7ee122be63a9478211ac974bdade3ad98fa7dcc57832cd56c7c2ee` |
| cut_c3_ext | x 128..2047 | 1,920 | `d9d1beb8aa7e5e031dd0eb37ab21fbeb8bffc697a1826509700f70116de92508` |
| cut_24_ext | x 128..2047 | 1,920 | `20e06485762862a481caf08804aff1228cd07d0d0988dfb7690d0c599debea0d` |
| cut_120_ext | x 128..2047 | 1,920 | `d60fb75d213287bfd22db585f35182a8d0f0e54068aecc166c6a7e2bb312bc3d` |

The player multiplies a pitch-envelope power by a period that can be any 32-bit integer, 0 and
negative ones included, and saturates the truncated product to the int32 range. Below pe -22783
the power is at least 2^31, so every nonzero period saturates whatever the value's last bits
are; above pe 24832 it's below 2^-31, so every period gives 0. The tables cover the pe in
between. The ten functions above still read only the core tables and still give NaN outside
them; the extended tables are read by the functions below.

Built on macOS arm64 with Apple Clang at -O2 (`size` on `dtab.c.o`, and the whole library):

| Build | Table bytes | `dtab.c.o` | `libgeom.a` |
| --- | ---: | ---: | ---: |
| without dtab | | | 55,928 |
| `GEOM_DTAB` | 24,224 | 30,776 | 87,432 |
| `GEOM_DTAB` and `GEOM_DTAB_EXTENDED` | 450,200 | 458,080 | 514,736 |

**A table, otherwise the C library.** The `_or_libm` functions (`geom_dtab_penv_or_libm(pe,
&from)` and one for each of the other nine) take any input the player can form: pe
-32768..32767, cutoff x 0..2047, and the core domains for the rest. They return the core
table's entry, else the extended table's when it's built, else the C library's `log`, `sin` or
`exp2` of the same argument, and NaN for an input the player can't form. `from` gets
`GEOM_DTAB_FROM_CORE`, `_EXTENDED`, `_LIBM` or `_NONE`. They call `exp2` rather than `pow`
because the player's reference build did (Clang turned its `pow(2.0, t)` into `exp2(t)`), and
call it through a volatile function pointer so it stays the call that's written.

**The player's re-checks.** The generator also compares every table, core and extended, with
the host's libm, both `pow` and `exp2`, and for each difference works out what the player does
with the value, following section 10.5 of the spec: the pitch envelope's and the arpeggio's
truncated product with every int32 period, the stored cutoff values at every rate
4000..192000 (for the 1.x extended form, the three filter coefficients at every resonance too),
the resonance rounded to float, and the gain from ln n for every amp and mixing level. On the
reference Mac (macOS arm64):

| Table | `pow` differs at | `exp2` differs at | What the player gets |
| --- | --- | --- | --- |
| sin | i = 5, 89, 107 (`sin`) | | multiplied by 0 |
| penv | pe = 792, 1121, 1137 | pe = 320, 912, 1137 | the same product for every period of magnitude below 11,628,726 |
| penv_lo, penv_hi | 52 inputs | 12 inputs | the same product below 3,223,757 (`pow`) and 6,165,639 (`exp2`) |
| res_c1 | r = 13 | | the same float |
| cut_c2_ext | x = 794, 891, 1151, 1430, 1500, 1708 | x = 375, 794, 887, 1151, 1500, 1708, 2023 | the same stored value at every rate |
| cut_c3_ext | x = 658, 700 | x = 658, 1456, 1689 | the same stored value at every rate |
| everything else | | | |

The pitch envelope can't be the same for every period: a one-ulp difference in a power shows
up in the product once the period is large enough. The generator finds the smallest period
magnitude where it does and fails if that's below the spec's bound (11,628,726 for the core
table, 924,615 for the rest). Trying 2^31 periods one by one is too slow in Python, so it
solves for the periods where an integer could fall between the two products, a linear
congruence in exact integers, and checks each with the real double arithmetic.

**The libm option.** `-DGEOM_DTAB_LIBM=ON` (with `GEOM_DTAB`, otherwise it does nothing) makes
the ten functions call the C library's `log`, `sin` and `pow` on the same arguments instead of
reading the tables, and makes the `_or_libm` functions take every value from the C library,
with `exp2` for the powers of two. `pow` too goes through a volatile function pointer, so the
compiler can't substitute `exp2`. The tables, their pins and the digest don't change. It's
there to compare a platform's libm with the tables, and `test_dtab` lists every difference it
finds (`-v` for all of them, with the `exp2` differences). `geom_dtab_libm()` and
`geom_dtab_extended()` say how the library was built. The option needs the C library's `log`,
`sin`, `pow` and `exp2`, and the `_or_libm` functions need `exp2` without it, where the rest
of geom needs only `sqrtf`.

| Platform | libm | Differs from the core tables |
| --- | --- | --- |
| macOS arm64 | Apple's | `sin` at i = 5, 89, 107; `pow` at pe = 792, 1121, 1137 and r = 13 (res_c1); `exp2` at pe = 320, 912, 1137 |
| Linux arm64 (Debian trixie) | glibc 2.41 | `pow` at pe = 792, 1137 and r = 39 (res_c1); `exp2` at pe = 320 and x = 36 (cut_120) |

The generator writes the same four files on both, and its re-checks pass against glibc too.

`test/dtab/test_dtab.c` checks each table's sha256 against its pin, every core entry against
the generator's bit patterns, each function against its table (or against libm, with the
option), NaN outside each domain, and for every input the player can form, and a few past each
end, where each `_or_libm` function takes its value from and that it's the right value. The
digest test gets a seventh section over the core tables when the module is built, and an
eighth over the extended tables when they are; it's a section of its own so the seventh's
value doesn't depend on the option. `docs/cleanroom-log-tables.md` lists what was read to
write the module, the questions asked of the spec and its answers.

## Determinism

### Build flags

geom gives identical results only when no multiply and add are fused into one rounding.

| Compiler | Flag |
| --- | --- |
| GCC, Clang, Emscripten, devkitPPC | `-ffp-contract=off` |
| clang-cl | `/clang:-ffp-contract=off` |
| MSVC | `/fp:precise` (the default), and never `/fp:contract` or `/fp:fast` |

geom's CMake target sets the right one as a PUBLIC compile option, so it applies to geom's
sources and to every target that links geom. **If you compile geom's `.c` files into your own
project without its CMake target, you must add the flag yourself.** Without it, GCC fuses by
default in its GNU modes, and Clang does on ARM. A fused multiply-add on the Wii or on arm64
then changes the results, and the determinism digests stop matching. Building by hand with
`-ffp-contract=fast` changes four of the six digests (all but trig and exp2) on macOS arm64. Never build geom with `-ffast-math` or
anything that implies it. The MSVC line hasn't been tested, since no MSVC is at hand; the
Windows build here uses llvm-mingw's Clang.

### Floating-point environment

geom assumes round-to-nearest and IEEE denormals (no flush to zero). libogc starts a Wii
program's main thread with FPSCR[NI] set, which flushes denormals. Clear it with
`__asm__ volatile("mtfsb0 29")` on each thread that uses geom, as `test/wii/wii_main.c` does.
With NI left set, the trig digest no longer matches.

### Trigonometry

The C library's `sinf` and its relatives differ between platforms in the last bit, so geom has
its own. They're built from `+ - * /` and `sqrtf`, all of which IEEE 754 defines exactly. Each
function works in double inside and rounds to float once at the end. Doubles are IEEE binary64
on every target here, the Wii's Broadway included.

- sin, cos and tan reduce the argument to [-pi/4, pi/4]. Below 2^18 they use Cody and Waite's
  method with pi/2 split into three doubles. From 2^18 up they use Payne and Hanek's, done
  exactly in 64-bit integer arithmetic with a 96-bit window of 2/pi. The result is accurate
  for every finite float, 1e38 included.
- atan reduces to atan(i/8) plus a short series. asin and acos go through atan, with
  sqrt(1 - x^2) from `sqrtf` and one Newton step in double.
- The constants come from `scripts/gen_trig_constants.py`, which works pi out from Machin's
  formula in integer arithmetic.

Accuracy against the C library's double-precision functions on macOS arm64. The sweeps cover
4 million evenly spaced arguments in the main range, every 251st float bit pattern of both
signs, dense runs around 2^18, 1e9 and 1e30, and the floats nearest multiples of pi/2 up to
8.5e37 (`test/test_trig.c`, run with `-v`):

| Function | Arguments | Max error | Not the correctly rounded float |
| --- | ---: | ---: | ---: |
| sin | 21,245,616 | 0.5000000 ulp | 1 |
| cos | 21,245,616 | 0.4999999 ulp | 0 |
| tan | 21,245,616 | 0.4999999 ulp | 0 |
| atan | 21,044,583 | 0.4999999 ulp | 0 |
| atan2 | 288,233,136 pairs | 0.5000000 ulp | 0 |
| asin | 21,044,583 | 0.5000000 ulp | 0 |
| acos | 21,044,583 | 0.5000000 ulp | 0 |

The one sin result that isn't the rounded reference is at x = -2.48638916, where the true value
sits within about 1e-7 ulp of halfway between two floats. The test fails if any function goes
over 0.52 ulp. Linux arm64 (glibc), Windows (UCRT) and Emscripten (musl) give the same table
against their own libm.

Special values follow C99 Annex F. Which NaN comes out of a NaN result isn't specified, since
hardware differs on a NaN's sign and payload.

### Exponential

`geom_exp2f` is built the same way: `+ - * /` in double and one rounding to float. It splits x
into the nearest integer k and a remainder r in [-1/2, 1/2], computes 2^r as 1 + r q(r) with a
degree-10 polynomial q, and multiplies by 2^k, which it puts together from the exponent bits.
q is a Chebyshev economization of the Taylor series of (2^r - 1) / r, fitted by
`scripts/gen_exp_constants.py` with ln 2 summed from its atanh series in exact rationals. The
fit's error is about 2e-17 of the result. Because r = 0 for integer x, every integer gives its
power of two exactly, and exp2f(0) is exactly 1. From x = 128 up the result is +infinity; below
-126 it goes through the denormals and reaches +0 at x = -150, where 2^-150 is a tie that rounds
to even.

Every float in [-150, 128] of both signs, against the C library's double `exp2`
(`test/test_exp.c`, run with `-v`; the default ctest run takes every 61st):

| Arguments | Count | Max error | Not the correctly rounded float |
| --- | ---: | ---: | ---: |
| [-150, 128] | 2,249,588,738 | 0.5000000 ulp | 0 |
| [-10, 10] | 2,185,232,386 | 0.5000000 ulp | 0 |

So on every float in that range it gives the correctly rounded result. macOS arm64, Linux
arm64 (glibc), Windows (UCRT) and Emscripten (musl) all give this table against their own libm.

### The digest test

`test/determinism.c` runs every function over a large fixed set of inputs and hashes the bit
patterns of the results with FNV-1a, in six sections: trig; vectors, matrices and quaternions;
shapes and queries; sweeps; the grid; and exp2. With `GEOM_DTAB` on there's a seventh over the
dtab tables, the same with or without `GEOM_DTAB_LIBM`, and with `GEOM_DTAB_EXTENDED` an eighth
over the extended tables. The trig section alone covers 2^20 bit patterns spread over all
floats and 2^19 evenly spaced arguments. Inputs come from integer arithmetic only, with one
random draw per statement, since C doesn't fix the order a call's arguments are evaluated in.
NaNs are hashed as one value. The expected digests are checked into the test.

With `GEOM_FX` on (the default) a section called `fx` hashes the fx functions
over every angle in a turn, every exp2 input in [-18, 16) and 2^16 int32 values
spread over the whole range. It draws nothing from the random generator, so its digest,
`8a72371365641b2e`, is the same whichever other modules are built, and
`scripts/gen_fx_tables.py` prints the same value from its correctly rounded references.

With `GEOM_F64` on (the default) the last section, `f64`, hashes every f64 function over all pairs
of 24 special values and about 460,000 other arguments: bit patterns spread over all doubles,
numbers of ordinary size, and numbers close to 1, in [-1, 1) and in [-745, 745). NaNs go in as they
are there, since the module returns only one. It draws nothing from the random generator either,
and its digest is `999ef51538d5f74d` for revision 2.

| Platform | Compiler | How it ran | Result |
| --- | --- | --- | --- |
| macOS arm64 | Apple Clang 21 | ctest, at -O0, -O2 and -O3 | all match |
| Linux arm64 (Debian trixie, as for the Retroid Nova) | GCC 14.2 | `scripts/run_nova_docker.sh`, all of ctest in a Debian trixie arm64 image | all match |
| Windows x64 | llvm-mingw Clang | every test program under CrossOver | all match |
| WebAssembly | Emscripten 6.0.13 | ctest under node | all match |
| Wii (Broadway) | devkitPPC GCC | `scripts/run_wii.sh`, in headless Dolphin | all match |

The fx section and the f64 section of revision 2 have run on all of these: macOS arm64
and Linux arm64 at -O0, -O2 or -O3, and -O3 with link-time optimization, with and without the
other modules; WebAssembly at -O0 and -O2; Windows; and the Wii in Dolphin. They've also run as
x86_64 on macOS under Rosetta, at -O0, at -O3, and built with `-mfma -mavx2`, where the library has no
fused instructions in it.

The Wii run was in Dolphin only. Dolphin emulates Broadway's FPU closely, but a run on a real
Wii would settle it.

If a change to geom is meant to change results, update the digests in `test/determinism.c` from
one platform and confirm the others match the new values. For the f64 section, raise
`GEOM_F64_REVISION` and add its digest to `test/f64/f64_revisions.h` instead of replacing one.

## Building

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cd build && ctest --output-on-failure
```

`-DGEOM_FX=OFF` and `-DGEOM_F64=OFF` leave out those modules; `-DGEOM_GAMEFLOAT=ON` and `-DGEOM_DTAB=ON` add the
other two optional modules.

Tests build by default when geom is the top-level project. In another project,
`add_subdirectory(geom)` and link `geom` (or `geom::geom`). The flag above comes with it.

`test_layout` needs the framework's headers and is skipped when it doesn't find them. Point
`GEOM_SANDBOX_INCLUDE` at `os/sandbox/include` if they're somewhere other than
`../../os/sandbox/include`. They're only read for the layout checks; geom itself doesn't
depend on the framework.

`test_cxx` compiles every geom source as C++11 into a separate library and runs a C++
program against it.

Other platforms:

- `scripts/run_nova_docker.sh [image]`: Linux arm64 in a Debian trixie arm64 docker image with
  gcc, cmake and ninja (`NOVA_IMAGE`, default `nova-dev`).
- `scripts/run_wii.sh`: builds the digest test as a DOL with devkitPro's Wii toolchain and runs
  it in headless Dolphin, through a runner script given by `WII_RUN` that takes wii_run.py's
  arguments. `scripts/run_wii.sh 600 geom_bench_grid_wii` runs the grid timing.
- `scripts/wii_card.sh [dir]`: lays out `apps/geomgrid/{boot.dol,meta.xml}` for the Homebrew
  Channel (default `local/card`). The timing shows its result on the TV and writes
  `sd:/apps/geomgrid/bench.txt`; started from a loader it waits for HOME or RESET.
- Windows: configure with an llvm-mingw toolchain file and run the test programs under Wine or
  CrossOver.
- Emscripten: `emcmake cmake -S . -B build-wasm`, then `ctest` in that folder.

## The grid and the framework's world.c

`geom/grid.h` starts from the grid in os/sandbox `src/world.c`. These are kept:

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
and best of 5 over 20,000 boxes in Dolphin (`scripts/run_wii.sh 600 geom_bench_grid_wii`):

| Query | macOS arm64 | Wii in Dolphin |
| --- | ---: | ---: |
| `geom_grid_box` | 335 | 4,400 |
| stamp loop, as in `test_grid.c` | 740 | 29,000 |
| stamp loop, box test in place | 270 | 2,160 |

Dolphin advances the Wii's time base by its own count of emulated cycles. It doesn't model
Broadway's caches or pipeline, and this mesh (1.8 MB of triangles) is far bigger than
Broadway's 256 KB L2, so the Dolphin column is closer to an instruction count than a time. Only
the ordering in it means much.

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
returns different bits, and that breaks replays recorded against the old ones. A change that
leaves every result alone, such as making something faster, is a patch release.

## License

MIT; see LICENSE. docs/provenance.md says what each module was written from.
