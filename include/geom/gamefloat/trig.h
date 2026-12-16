/* geom/gamefloat/trig.h: turn-unit trigonometry and angle wrapping (spec A5).
 *
 * Angles are in turn units, 65536 to a full turn, unless a name says radians. The sines and
 * arctangents are short odd polynomials evaluated in a fixed order. They're less accurate than
 * geom's trig.h and give different bits on purpose; use them where results have to match the
 * engine this module reproduces. Spec names are in brackets. */
#ifndef GEOM_GAMEFLOAT_TRIG_H
#define GEOM_GAMEFLOAT_TRIG_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* [ang_wrap] The low 16 bits of to_int(a), as a signed value: [-32768, 32767], fraction
 * dropped. */
float geom_gf_ang_wrap(float a);
/* [ang_diff] b - a, wrapped to 16 bits. */
float geom_gf_ang_diff(float a, float b);
/* [ang_sub] a - b, wrapped to 16 bits. */
float geom_gf_ang_sub(float a, float b);
/* [ang_seek] Moves v toward target by at most max_step the short way round, in 16-bit
 * wrapping arithmetic. */
float geom_gf_ang_seek(float v, float target, float max_step);

/* [tsin], [tcos] = tsin(16384 + a), [ttan] = checked_div(tsin, tcos). */
float geom_gf_tsin(float a);
float geom_gf_tcos(float a);
float geom_gf_ttan(float a);
/* [tsincos] Sine and cosine from a second pair of polynomials; the sine can differ from tsin's
 * in the last bit. */
void geom_gf_tsincos(float a, float* s, float* c);

/* [sin_poly] The sine polynomial of a radian argument, no range reduction. [v_sin_rad] applies
 * it to all four lanes. */
float geom_gf_sin_poly(float x);
void geom_gf_v_sin_rad(GeomGfVec4* out, const GeomGfVec4* v);

/* [tatan_oct] The angle of (x, y) for x, y >= 0, in turn units. y comes first. */
float geom_gf_tatan_oct(float y, float x);
/* [tatan2] The full-circle arctangent in turn units, y first as in C's atan2. (0, 0) gives 0. */
float geom_gf_tatan2(float y, float x);
/* [tasin] In turn units; |x| > 1 gives +-16383.9961. */
float geom_gf_tasin(float x);
/* [tacos] 16384 - tasin(x), with an exact 0 replaced by 1e-11. */
float geom_gf_tacos(float x);
/* [atan_rad_series] About atan(x) + pi/4, in radians, for the reduced argument slerp uses. */
float geom_gf_atan_rad_series(float x);

/* [v_yaw] tatan2(v.x, v.z). [v_pitch] tatan2(v.y, the x-z length). */
float geom_gf_v_yaw(const GeomGfVec4* v);
float geom_gf_v_pitch(const GeomGfVec4* v);
/* [v_rotate_y] v rotated about the y axis by angle, through a quaternion and its matrix. */
void geom_gf_v_rotate_y(GeomGfVec4* out, const GeomGfVec4* v, float angle);

#ifdef __cplusplus
}
#endif

#endif
