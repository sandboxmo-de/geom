/* geom/gamefloat/vec.h: GeomGfVec4 operations in a fixed operation order (spec A2).
 *
 * "xyz" results set x, y and z; each function says what it does to w. Outputs may point at an
 * input. Functions marked "in place" update their first argument. Spec names are in brackets. */
#ifndef GEOM_GAMEFLOAT_VEC_H
#define GEOM_GAMEFLOAT_VEC_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* [v_zero] (0, 0, 0, 0). [v_reset] (0, 0, 0, 1). */
void geom_gf_v_zero(GeomGfVec4* v);
void geom_gf_v_reset(GeomGfVec4* v);

/* [v_length] sqrt((x*x + y*y) + z*z). w is ignored. */
float geom_gf_v_length(const GeomGfVec4* a);
/* [v_distance] v_length(b - a). */
float geom_gf_v_distance(const GeomGfVec4* a, const GeomGfVec4* b);
/* [v_xz_distance] The distance in the x-z plane. */
float geom_gf_v_xz_distance(const GeomGfVec4* a, const GeomGfVec4* b);
/* [v_dot] ((0 + ax*bx) + ay*by) + az*bz. Starting from 0 turns a -0 result into +0. */
float geom_gf_v_dot(const GeomGfVec4* a, const GeomGfVec4* b);

/* [v_add], [v_sub], [v_mul], [v_scale]: xyz a+b, a-b, a*b, a*s; w = 1. */
void geom_gf_v_add(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b);
void geom_gf_v_sub(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b);
void geom_gf_v_mul(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b);
void geom_gf_v_scale(GeomGfVec4* out, const GeomGfVec4* a, float s);
/* [v_div_scalar] xyz a * (1 / f), plain division; w = 1. */
void geom_gf_v_div_scalar(GeomGfVec4* out, const GeomGfVec4* a, float f);
/* [v_add_scaled] xyz (b * s) + a; w = 1. */
void geom_gf_v_add_scaled(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float s);
/* [v_integrate] p = v_add_scaled(p, vel, dt), in place. */
void geom_gf_v_integrate(GeomGfVec4* p, const GeomGfVec4* vel, float dt);
/* [v_sub_scaled] xyz a - (b * s); w = 1. */
void geom_gf_v_sub_scaled(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float s);
/* [v_negate] xyz 0 - a; w = 1. */
void geom_gf_v_negate(GeomGfVec4* out, const GeomGfVec4* a);

/* [v_normalize] In place: xyz times checked_div(len, v_length(v)). w is left alone. A zero
 * vector stays zero. */
void geom_gf_v_normalize(GeomGfVec4* v, float len);
/* [v_normalize_len] v_normalize, returning the length before. */
float geom_gf_v_normalize_len(GeomGfVec4* v, float len);
/* [v_normalize_copy] dst = src scaled to len, w = 1. A zero-length src is copied as is (then
 * w = 1). */
void geom_gf_v_normalize_copy(GeomGfVec4* dst, const GeomGfVec4* src, float len);
/* [v_xz_normalize] In place: scales x and z so that the x-z length is len, unless it's zero.
 * y and w are left alone. */
void geom_gf_v_xz_normalize(GeomGfVec4* v, float len);

/* [v_cross] The cross product. w = p - p with p = a.x * b.x: +0, or NaN when p isn't
 * finite. */
void geom_gf_v_cross(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b);
/* [v_cross3] The same x, y, z with the given w. */
void geom_gf_v_cross3(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float w);
/* [v_flatten] v_cross(n, v_cross(src, n)): src without its component along unit n. */
void geom_gf_v_flatten(GeomGfVec4* out, const GeomGfVec4* src, const GeomGfVec4* n);
/* [v_reflect_flat] xyz v_flatten(src, n) + n; w from the flatten. */
void geom_gf_v_reflect_flat(GeomGfVec4* out, const GeomGfVec4* src, const GeomGfVec4* n);

/* [v_seek] In place: each of x, y, z moves toward target by at most rate; w = 1. */
void geom_gf_v_seek(GeomGfVec4* v, const GeomGfVec4* target, float rate);
/* [v_seek_smooth] In place: moves by alpha times the difference, at most max_step in length.
 * w is left alone. */
void geom_gf_v_seek_smooth(GeomGfVec4* v, const GeomGfVec4* target, float max_step, float alpha);

/* [v_lerp] xyz a + (b - a) * t; w = 1. */
void geom_gf_v_lerp(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t);
/* [v_lerp_clamp] A copy of a for t <= 0, of b for t >= 1 (w included), else v_lerp. */
void geom_gf_v_lerp_clamp(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t);

/* [v_rows_combine] All four lanes: ((row0*v.x + row1*v.y) + row2*v.z) + row3*w. */
void geom_gf_v_rows_combine(GeomGfVec4* out, const GeomGfVec4* v, float w, const GeomGfMat4* m);
/* [v_transform] v_rows_combine(v, v.w, m). */
void geom_gf_v_transform(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfMat4* m);

/* [ray_plane] The distance along dir, in units of dir, to the plane through point with the
 * given normal; -1 when dir is parallel to the plane or the dot product is NaN. */
float geom_gf_ray_plane(const GeomGfVec4* origin, const GeomGfVec4* dir, const GeomGfVec4* point, const GeomGfVec4* normal);

#ifdef __cplusplus
}
#endif

#endif
