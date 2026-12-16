/* geom/gamefloat/float.h: the float rules every other gamefloat function builds on (spec A1).
 *
 * All arithmetic is binary32 with round-to-nearest-even, subnormals kept, and no fused
 * multiply-add (geom's build flags). Spec names are in brackets. */
#ifndef GEOM_GAMEFLOAT_FLOAT_H
#define GEOM_GAMEFLOAT_FLOAT_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The largest finite float, 0x7f7fffff. checked_div returns it, signed, for a zero or NaN
 * divisor. */
#define GEOM_GF_FLOAT_MAX_BITS 0x7f7fffffu

/* [checked_div] a / b, except that a divisor of +0, -0 or NaN gives the largest finite float
 * with sign (sign bit of a) XOR (sign bit of b), read from the bit patterns. */
float geom_gf_checked_div(float a, float b);

/* [to_int] Truncates toward zero to 32 bits and sign-extends. NaN, infinities and anything at
 * or beyond +-2^31 give -2^31. */
int64_t geom_gf_to_int(float f);

/* [to_float] The nearest binary32 to a 64-bit integer, ties to even. Done in integer
 * arithmetic, so it doesn't depend on how a platform converts 64-bit integers. */
float geom_gf_to_float(int64_t i);

/* [negate] 0 - x. Both zeros give +0. */
float geom_gf_negate(float x);

/* [nan_x86] Any NaN becomes the bit pattern 0xffc00000; anything else is returned as is. */
float geom_gf_nan_x86(float f);

/* [max2] a if a > b, else b. [min2] a if a < b, else b. A tie or a NaN gives b. */
float geom_gf_max2(float a, float b);
float geom_gf_min2(float a, float b);

/* [abs_cmp] 0 - x when x < 0, else x. -0 and NaNs come back unchanged. */
float geom_gf_abs_cmp(float x);

/* [sqrt_abs] sqrt(abs_cmp(x)). */
float geom_gf_sqrt_abs(float x);

/* [seek] Moves x toward target by at most rate. */
float geom_gf_seek(float x, float target, float rate);

/* [lerp] a + t * (b - a). */
float geom_gf_lerp(float a, float b, float t);

/* [lerp_clamp] a for t <= 0, b for t >= 1, else (1 - t) * a + t * b. A NaN t takes the last
 * form. */
float geom_gf_lerp_clamp(float a, float b, float t);

/* [lerp_scale] Maps x from [in0, in1] onto [out0, out1], clamped to the ends. */
float geom_gf_lerp_scale(float out0, float out1, float x, float in0, float in1);

/* [itof_nonzero] 1e-11 (0x2d2febff) for 0, else to_float(i). */
float geom_gf_itof_nonzero(int64_t i);

/* [bits_to_float] and its inverse: reinterpret 32 bits. */
float geom_gf_bits_to_float(uint32_t u);
uint32_t geom_gf_float_bits(float f);

/* [rsqrt_plain] 1 / sqrt(x): the root rounded, then a plain division (sqrt(0) gives +inf). */
float geom_gf_rsqrt_plain(float x);

/* [rsqrt_or_zero] s = sqrt(x with its sign bit cleared); +0 if s == 0, else 1 / s. Clearing the
 * sign bit also turns -0 into +0 and clears a NaN's sign. */
float geom_gf_rsqrt_or_zero(float x);

/* Whether f is a NaN, from its bit pattern. */
int geom_gf_isnan(float f);

#ifdef __cplusplus
}
#endif

#endif
