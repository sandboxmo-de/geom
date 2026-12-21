# Where geom's code comes from

geom is original work under the MIT license (LICENSE). It was written from standard
mathematics, textbook algorithms and the Sandbox framework's own MIT code. No code from game
decompilations, from OpenGOAL, or from any other project with an incompatible license was
opened, read or copied while writing it, and geom's core modules use no constants or names from
those sources.

The optional gamefloat module is different in one respect. It reproduces an existing engine's
arithmetic, so its constants (polynomial coefficients, thresholds, the units) are that engine's,
as the clean-room spec gives them, as bit patterns. The spec was written by someone who read the
engine's code; whoever wrote gamefloat read only the spec. Its names are neutral ones.

The optional dtab module is similar. Its domains and its five constants are a module player's,
as libtabby's player spec gives them; its values are the ordinary functions at those
arguments, correctly rounded. The spec's author read the player; whoever wrote dtab read only
the spec and its domain tool.

| Module | Written from |
| --- | --- |
| `vec` | Ordinary vector algebra. |
| `mat4` | Ordinary linear algebra. The general inverse is the cofactor (adjugate) expansion by 2x2 minors of the top and bottom row pairs, as in any linear algebra text. The affine inverse uses the identity that the rows of a 3x3 inverse are cross products of the columns over the determinant. `look_at` and `perspective` are the usual right-handed view and projection matrices, as documented for OpenGL's `gluLookAt` and `glFrustum`, with the zero-to-one depth variant derived from the same equations. `from_trs` follows the arithmetic of the framework's `sbx_transform_matrix` (os/sandbox src/transform.c, MIT) operation for operation, so the two should agree bit for bit. The exception is a quaternion with a NaN in it, which gives geom the identity rotation. |
| `quat` | Hamilton's quaternion product and the standard rotation formulas. `from_mat4` is Shepperd's method (1978). `slerp` is Shoemake's (1985), with the angle taken from chord lengths by `atan2`. |
| `trig` | Argument reduction by Cody and Waite's method (1980) and by Payne and Hanek's (1983), written here in 64-bit integer arithmetic. The polynomials are truncated Taylor series. atan reduces to atan(i/8) plus a short series using the tangent subtraction formula, and asin and acos go through atan. Every constant is computed by `scripts/gen_trig_constants.py`, which derives pi from Machin's formula in integer arithmetic. |
| `exp` | Reduction to the nearest integer and a remainder in [-1/2, 1/2], and a polynomial for 2^r on the remainder, fitted by Chebyshev economization (Lanczos, 1938) of the Taylor series of (2^r - 1) / r. ln 2 comes from the series 2 atanh(1/3). `scripts/gen_exp_constants.py` computes the fit in exact rational arithmetic. |
| `shapes` | Ordinary geometry. |
| `query` | Möller and Trumbore's ray-triangle test (1997), with the determinant tolerance of the framework's world.c. The slab test for rays and boxes. Ericson's closest point on a triangle by Voronoi regions (*Real-Time Collision Detection*, 2005, section 5.1.5). |
| `sweep` | The face, edge and vertex sweep of a sphere against a triangle as described by Ericson (section 5.5.6) and in Fauerby's paper *Improved Collision Detection and Response* (2003). The edge quadratic is derived again here in cross-product form. The sphere-sphere sweep is the textbook relative-motion quadratic. |
| `grid` | The uniform grid in the framework's world.c (os/sandbox, MIT, offered by its owner for this purpose): its cell layout, extent rules, build and box-query semantics. The stateless de-duplication and the row-clipped path traversal are new here. |
| `fx` | Original work, written for geom. The sine uses the angle-addition formula with a table at 256 points of a quarter turn and the small-angle terms from two more tables; 2^x is a product of three table entries for the fraction bits and a shift for the integer part. Both are textbook table methods. The table entries and the references they're checked against come from `scripts/gen_fx_tables.py`, which derives pi from Machin's formula, ln 2 from 2 atanh(1/3), and sin and e^x from their Taylor series, in integer arithmetic. No other fixed-point library was consulted. |
| `f64` | Original work, written for geom from textbook methods: Cody and Waite's argument reduction and half-angle identity (*Software Manual for the Elementary Functions*, 1980), Payne and Hanek's reduction (1983), Tang's table-driven exponential and logarithm (1989, 1990), Dekker's and Knuth's exact sums and products with Veltkamp's splitting, and Newton's iteration for the square root. The tables for sine, cosine and arctangent use the angle-addition formulas. No C library's or other math library's source was opened or copied, and no constants were taken from one: every constant, table and polynomial comes from `scripts/gen_f64_tables.py`, which derives pi from Machin's formula, ln 2 from 2 atanh(1/3) and the rest from Taylor and Euler series in exact arithmetic, and fits polynomials by Chebyshev economization. mpmath and GNU MPFR were only called, to compare results (`scripts/gen_f64_vectors.py`, `scripts/f64_search.c`). |
| `gamefloat` (optional) | A clean-room specification (its conventions section and sections a1 to a6, not published) and its test vectors, which describe another engine's arithmetic as behavior: operation order, constants as bit patterns, special cases. The implementer read only the spec, the vectors and geom; the record of what was read, in order, is `docs/cleanroom-log.md` in lib/gamecollide, which was written in the same session. |
| `dtab` (optional) | Section 10 of libtabby's player spec, which gives each function's input domain, the constants and the exact double arguments, what the player does with each value (section 10.5, which the generator's re-checks follow), and the spec's two tools, which give the hashes the pins are checked against and the figures the re-checks are compared with. The values are the exact functions, correctly rounded: ln 2 from the series 2 atanh(1/3), ln n from the atanh series after splitting off a power of two, 2^t from the Taylor series of e^x, sin from its Taylor series, all in integer arithmetic in `scripts/gen_dtab_tables.py`. The smallest-period search solves a linear congruence by the usual Euclid-like recursion. No player source was read. The record of what was read, in order, is `docs/cleanroom-log-tables.md`. |
| Tests | Written for geom. The trig accuracy test uses the host C library's double-precision functions as a reference, and only in the test. The f64 cases in `test/f64/f64_expected.h` are rounded from mpmath's results. |
