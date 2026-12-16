/* geom/vec.h: 3- and 4-component vector arithmetic.
 *
 * These are ordinary functions in src/vec.c rather than inline ones, so they're always compiled
 * with geom's own flags (-ffp-contract=off) and give the same bits whatever the caller's
 * compiler does with its own code. */
#ifndef GEOM_VEC_H
#define GEOM_VEC_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

GeomVec3 geom_v3(float x, float y, float z);
GeomVec3 geom_v3_zero(void);
GeomVec3 geom_v3_add(GeomVec3 a, GeomVec3 b);
GeomVec3 geom_v3_sub(GeomVec3 a, GeomVec3 b);
GeomVec3 geom_v3_scale(GeomVec3 a, float s);
GeomVec3 geom_v3_mul(GeomVec3 a, GeomVec3 b); /* component by component */
GeomVec3 geom_v3_neg(GeomVec3 a);
/* a + b * s, as an add of a separately rounded product */
GeomVec3 geom_v3_add_scaled(GeomVec3 a, GeomVec3 b, float s);
float geom_v3_dot(GeomVec3 a, GeomVec3 b);
GeomVec3 geom_v3_cross(GeomVec3 a, GeomVec3 b);
float geom_v3_len_sq(GeomVec3 a);
float geom_v3_len(GeomVec3 a);
float geom_v3_dist_sq(GeomVec3 a, GeomVec3 b);
float geom_v3_dist(GeomVec3 a, GeomVec3 b);
/* a at unit length; the zero vector when a is too short to divide by (length below about
 * 1e-30) or isn't finite. */
GeomVec3 geom_v3_normalize(GeomVec3 a);
/* Like geom_v3_normalize, but returns fallback where that would return zero. */
GeomVec3 geom_v3_normalize_or(GeomVec3 a, GeomVec3 fallback);
/* a + (b - a) * t */
GeomVec3 geom_v3_lerp(GeomVec3 a, GeomVec3 b, float t);
GeomVec3 geom_v3_min(GeomVec3 a, GeomVec3 b);
GeomVec3 geom_v3_max(GeomVec3 a, GeomVec3 b);
GeomVec3 geom_v3_abs(GeomVec3 a);
/* 1 when every component of a equals b's (so -0 equals 0, and NaN equals nothing). */
int geom_v3_equal(GeomVec3 a, GeomVec3 b);

GeomVec4 geom_v4(float x, float y, float z, float w);
GeomVec4 geom_v4_from_v3(GeomVec3 a, float w);
GeomVec3 geom_v4_xyz(GeomVec4 a);
GeomVec4 geom_v4_add(GeomVec4 a, GeomVec4 b);
GeomVec4 geom_v4_sub(GeomVec4 a, GeomVec4 b);
GeomVec4 geom_v4_scale(GeomVec4 a, float s);
float geom_v4_dot(GeomVec4 a, GeomVec4 b);
GeomVec4 geom_v4_lerp(GeomVec4 a, GeomVec4 b, float t);

#ifdef __cplusplus
}
#endif

#endif
