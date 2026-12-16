/* geom/gamefloat/quat.h: GeomGfQuat functions (spec A4).
 *
 * w is the scalar part. q_mul(a, b) rotates by b, then by a. Angles are in turn units. Outputs
 * may point at an input; functions marked "in place" update their first argument. Spec names
 * are in brackets. */
#ifndef GEOM_GAMEFLOAT_QUAT_H
#define GEOM_GAMEFLOAT_QUAT_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* [q_identity] (0, 0, 0, 1). */
void geom_gf_q_identity(GeomGfQuat* q);
/* [q_negate] All four lanes 0 - lane. */
void geom_gf_q_negate(GeomGfQuat* out, const GeomGfQuat* q);
/* [q_conjugate] x, y, z negated (0 - lane), w = 0 + w. */
void geom_gf_q_conjugate(GeomGfQuat* out, const GeomGfQuat* q);
/* [q_scale] All four lanes times f. */
void geom_gf_q_scale(GeomGfQuat* out, const GeomGfQuat* q, float f);
/* [q_dot] The four products summed w first, then 0 + the sum. */
float geom_gf_q_dot(const GeomGfQuat* a, const GeomGfQuat* b);
/* [q_mul] The Hamilton product a * b. */
void geom_gf_q_mul(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b);
/* [q_normalize] In place: all lanes times 1 / sqrt(|q|^2). A zero quaternion becomes NaN. */
void geom_gf_q_normalize(GeomGfQuat* q);
/* [q_from_matrix] The rotation of m's upper 3x3, which should be orthonormal. */
void geom_gf_q_from_matrix(GeomGfQuat* out, const GeomGfMat4* m);
/* [q_slerp] Spherical interpolation the short way round; nearly equal inputs fall back to a
 * normalized linear blend. */
void geom_gf_q_slerp(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b, float t);
/* [q_nlerp] A normalized linear blend the short way round. */
void geom_gf_q_nlerp(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b, float t);
/* [q_from_axis_angle] The rotation about unit axis by angle (tsincos of half the angle). */
void geom_gf_q_from_axis_angle(GeomGfQuat* out, const GeomGfVec4* axis, float angle);
/* [q_rotate_local_y] q_normalize(q * ry), a turn about q's own y axis. [q_rotate_y]
 * q_normalize(ry * q), about the world y axis. */
void geom_gf_q_rotate_local_y(GeomGfQuat* out, const GeomGfQuat* q, float angle);
void geom_gf_q_rotate_y(GeomGfQuat* out, const GeomGfQuat* q, float angle);
/* [q_rotate_about_row] A turn about row 0, 1 or 2 of q's matrix, applied after q.
 * [q_rotate_x] is row 0. */
void geom_gf_q_rotate_about_row(GeomGfQuat* out, const GeomGfQuat* q, float angle, int row);
void geom_gf_q_rotate_x(GeomGfQuat* out, const GeomGfQuat* q, float angle);
/* [q_from_two_vectors] The rotation taking unit vector a to unit vector b. */
void geom_gf_q_from_two_vectors(GeomGfQuat* out, const GeomGfVec4* a, const GeomGfVec4* b);
/* [q_basis_fwd_up_flat] q_from_matrix(m_basis_fwd_up_flat(fwd, up)). */
void geom_gf_q_basis_fwd_up_flat(GeomGfQuat* out, const GeomGfVec4* fwd, const GeomGfVec4* up);
/* [q_yaw] The heading of q's z axis, in turn units. */
float geom_gf_q_yaw(const GeomGfQuat* q);
/* [q_turn_toward] In place: tilts q's up axis toward target's at tilt_rate, then turns about
 * the new up axis toward target's heading at turn_rate (each skipped unless its rate is above
 * 0). The slow arguments limit each step to 5 * angle / slow. long_way is read only for its
 * sign, against the side target lies on. */
void geom_gf_q_turn_toward(GeomGfQuat* q, const GeomGfQuat* target, float turn_rate, float tilt_rate, int64_t turn_slow,
                           int64_t tilt_slow, float long_way, float dt);

/* [v_rotate_by_quat] v rotated by q; w carried from v. */
void geom_gf_v_rotate_by_quat(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfQuat* q);
/* [v_angle_between] The angle between a and b in turn units, from tacos of the normalized dot
 * product. Parallel gives 0 and opposite gives 0.017257283. */
float geom_gf_v_angle_between(const GeomGfVec4* a, const GeomGfVec4* b);
/* [v_slerp_dir] a turned toward b's direction by the fraction t of the angle between them. */
void geom_gf_v_slerp_dir(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t);

#ifdef __cplusplus
}
#endif

#endif
