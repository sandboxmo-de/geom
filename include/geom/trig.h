/* geom/trig.h: trigonometry that gives the same bits on every platform.
 *
 * The C library's sinf and friends differ between Apple's libm, MinGW's, newlib on the Wii and
 * Emscripten's musl, often by an ulp, so code that must replay identically can't use them. These
 * are geom's own, built only from + - * / and sqrtf, which IEEE 754 defines exactly.
 *
 * Each one takes a float, works in double inside, and rounds to float once at the end. Over the
 * sweeps in test/test_trig.c (about 21 million arguments each) the largest error against
 * double-precision libm is 0.5 ulp to seven decimal places, and all but one result is the
 * correctly rounded float; README.md has the figures. Arguments are reduced exactly for any
 * finite input, so sin(1e30f) is as good as sin(1.0f).
 *
 * Special values follow C99 Annex F: NaN in gives NaN out, sin, cos and tan of infinity are
 * NaN, the inverse functions of an argument outside [-1, 1] are NaN, and geom_atan2f handles
 * signed zeros and infinities the way atan2 does. Which NaN comes out isn't specified. */
#ifndef GEOM_TRIG_H
#define GEOM_TRIG_H

#ifdef __cplusplus
extern "C" {
#endif

#define GEOM_PI 3.14159265358979323846f
#define GEOM_TAU 6.28318530717958647692f
#define GEOM_HALF_PI 1.57079632679489661923f

float geom_sinf(float x);
float geom_cosf(float x);
/* Both at once, with one argument reduction; the results equal geom_sinf's and geom_cosf's. */
void geom_sincosf(float x, float* out_sin, float* out_cos);
float geom_tanf(float x);
/* In [-pi/2, pi/2]. */
float geom_atanf(float x);
/* The angle of (x, y) from the +x axis, in [-pi, pi]. */
float geom_atan2f(float y, float x);
/* In [-pi/2, pi/2]. */
float geom_asinf(float x);
/* In [0, pi]. */
float geom_acosf(float x);

#ifdef __cplusplus
}
#endif

#endif
