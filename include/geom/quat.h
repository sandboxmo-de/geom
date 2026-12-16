/* geom/quat.h: rotation quaternions, stored x, y, z, w.
 *
 * geom_quat_mul(a, b) is the rotation b followed by a, matching geom_mat4_mul's order. Functions
 * that need a unit quaternion say so; the rest take any. */
#ifndef GEOM_QUAT_H
#define GEOM_QUAT_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

GeomQuat geom_quat(float x, float y, float z, float w);
GeomQuat geom_quat_identity(void);
GeomQuat geom_quat_mul(GeomQuat a, GeomQuat b);
GeomQuat geom_quat_conjugate(GeomQuat q);
/* The conjugate over the squared length; identity for a zero quaternion. */
GeomQuat geom_quat_inverse(GeomQuat q);
float geom_quat_dot(GeomQuat a, GeomQuat b);
/* q at unit length; identity when q is zero or not finite. */
GeomQuat geom_quat_normalize(GeomQuat q);
/* A rotation by angle radians about axis, counter-clockwise looking down the axis toward the
 * origin. The axis is normalized here; a zero axis gives the identity. */
GeomQuat geom_quat_from_axis_angle(GeomVec3 axis, float angle);
/* The rotation in the upper 3x3 of m, which should be orthonormal (a scale is not removed).
 * Shepperd's method: it takes the square root of the largest of the four diagonal sums. The
 * result has w >= 0 and is normalized. */
GeomQuat geom_quat_from_mat4(const GeomMat4* m);
/* The rotation matrix, with no translation. A q that isn't unit length is normalized as in
 * geom_mat4_from_trs. */
void geom_quat_to_mat4(GeomQuat q, GeomMat4* out);
/* q applied to v. q must be unit length. */
GeomVec3 geom_quat_rotate(GeomQuat q, GeomVec3 v);
/* Spherical interpolation from a (t = 0) to b (t = 1), the short way round, at constant angular
 * speed. Both should be unit length. When the rotations are within about 0.1 degree of each other it
 * falls back to geom_quat_nlerp, where the two agree to float precision. */
GeomQuat geom_quat_slerp(GeomQuat a, GeomQuat b, float t);
/* Linear interpolation the short way round, normalized. */
GeomQuat geom_quat_nlerp(GeomQuat a, GeomQuat b, float t);

#ifdef __cplusplus
}
#endif

#endif
