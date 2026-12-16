/* geom/gamefloat/mat.h: GeomGfMat4 functions (spec A3).
 *
 * Matrices are four rows for row vectors, with the translation in row 3. Angles are in turn
 * units. Outputs may point at an input unless a comment says otherwise. Spec names are in
 * brackets. */
#ifndef GEOM_GAMEFLOAT_MAT_H
#define GEOM_GAMEFLOAT_MAT_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* [m_identity] */
void geom_gf_m_identity(GeomGfMat4* m);
/* [m_transpose] */
void geom_gf_m_transpose(GeomGfMat4* out, const GeomGfMat4* src);
/* [m_mul] a * b, applying a first: row i is v_rows_combine(a.row[i], a.row[i].w, b). */
void geom_gf_m_mul(GeomGfMat4* out, const GeomGfMat4* a, const GeomGfMat4* b);

/* [quat_rows] The three rotation rows of q's matrix, w lanes 0. */
void geom_gf_quat_rows(GeomGfVec4 rows[3], const GeomGfQuat* q);
/* [m_from_quat] quat_rows, with row 3 = (0, 0, 0, 1). */
void geom_gf_m_from_quat(GeomGfMat4* out, const GeomGfQuat* q);
/* [m_from_tq] Rotation rows scaled by tq's scale (all four lanes), translation in row 3. */
void geom_gf_m_from_tq(GeomGfMat4* out, const GeomGfTransformQ* tq);
/* [q_axis_x], [q_axis_y], [q_axis_z] Row 0, 1 or 2 of m_from_quat(q). */
void geom_gf_q_axis_x(GeomGfVec4* out, const GeomGfQuat* q);
void geom_gf_q_axis_y(GeomGfVec4* out, const GeomGfQuat* q);
void geom_gf_q_axis_z(GeomGfVec4* out, const GeomGfQuat* q);

/* [m_axis_sin_cos] The rotation about unit axis by the angle with sine s and cosine c. An axis
 * whose x, y and z are all +0 (bit pattern zero) gives the identity. */
void geom_gf_m_axis_sin_cos(GeomGfMat4* out, const GeomGfVec4* axis, float s, float c);
/* [m_axis_angle] m_axis_sin_cos(axis, tsin(angle), tcos(angle)). */
void geom_gf_m_axis_angle(GeomGfMat4* out, const GeomGfVec4* axis, float angle);
/* [m_rotate_x] The rotation about the x axis. */
void geom_gf_m_rotate_x(GeomGfMat4* out, float angle);

/* [m_align] The rotation taking unit vector a to unit vector b. */
void geom_gf_m_align(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b);
/* [m_align_max] m_align limited to max_angle. */
void geom_gf_m_align_max(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float max_angle);
/* [m_align_max_partial] A fraction t of the rotation, worked out on the cosine, limited to
 * max_angle. */
void geom_gf_m_align_max_partial(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float max_angle, float t);
/* [m_align_partial_linear] A fraction t of the angle; the identity when a and b are within
 * acos(0.9999) of parallel or antiparallel. */
void geom_gf_m_align_partial_linear(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t);
/* [m_align_smooth] A rate-limited step of the rotation from a to b: at most rate * dt, and at
 * most 5 * angle / slow. long_way (0 or 1) turns the other way round. */
void geom_gf_m_align_smooth(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float rate, int64_t slow, float dt,
                            int long_way);

/* [m_basis_fwd_down] Rows right, up, forward from a forward vector (pitch kept) and a down
 * vector. */
void geom_gf_m_basis_fwd_down(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* down);
/* [m_basis_fwd_down_flat] The same with the pitch taken out. */
void geom_gf_m_basis_fwd_down_flat(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* down);
/* [m_basis_fwd_up_flat] m_basis_fwd_down_flat(fwd, v_negate(up)). */
void geom_gf_m_basis_fwd_up_flat(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* up);

/* [m_get_trans] Row 3's xyz divided by its w (plain division); w = 1. */
void geom_gf_m_get_trans(GeomGfVec4* out, const GeomGfMat4* m);
/* [m_get_scale] The lengths of rows 0 to 2; w = 1. */
void geom_gf_m_get_scale(GeomGfVec4* out, const GeomGfMat4* m);
/* [m_set_scale] In place: rows 0 to 2 normalized to s.x, s.y, s.z. */
void geom_gf_m_set_scale(GeomGfMat4* m, const GeomGfVec4* s);
/* [m_get_quat] The rotation of m, with the rows' scale taken out first. */
void geom_gf_m_get_quat(GeomGfQuat* out, const GeomGfMat4* m);
/* [m_set_quat] In place: replaces the rotation by q's, keeping each row's length. Row 3 is
 * left alone. */
void geom_gf_m_set_quat(GeomGfMat4* m, const GeomGfQuat* q);

/* [v_warp_to_surface] v transformed by m_align(m.row[1], normal). */
void geom_gf_v_warp_to_surface(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfVec4* normal, const GeomGfMat4* m);

#ifdef __cplusplus
}
#endif

#endif
