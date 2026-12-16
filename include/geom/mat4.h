/* geom/mat4.h: 4x4 matrices, column-major, for column vectors.
 *
 * Element [c * 4 + r] is row r of column c, so the translation is in elements 12 to 14, as in
 * the Sandbox framework's SbxMat4 and in GL. geom_mat4_mul(a, b) is a * b, which applies b
 * first. Output pointers may point at an input. */
#ifndef GEOM_MAT4_H
#define GEOM_MAT4_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Clip-space depth range for geom_mat4_perspective. Both are right-handed with the camera
 * looking down -z, and both put clip w = -z in camera space. */
typedef enum GeomClipDepth {
  GEOM_DEPTH_NEG_ONE_TO_ONE = 0, /* GL: near goes to -1 and far to +1 */
  GEOM_DEPTH_ZERO_TO_ONE = 1     /* Direct3D, Vulkan, Metal: near goes to 0 and far to 1 */
} GeomClipDepth;

void geom_mat4_identity(GeomMat4* out);
void geom_mat4_translation(GeomVec3 t, GeomMat4* out);
void geom_mat4_scaling(GeomVec3 s, GeomMat4* out);
/* Rotations about one axis by angle radians, counter-clockwise looking down the axis toward
 * the origin. */
void geom_mat4_rotation_x(float angle, GeomMat4* out);
void geom_mat4_rotation_y(float angle, GeomMat4* out);
void geom_mat4_rotation_z(float angle, GeomMat4* out);

/* Scale first, then the rotation, then the translation. The quaternion needn't be unit length:
 * it's normalized here, and one that's zero, or not finite, is taken as no rotation. This is
 * the arithmetic of the framework's sbx_transform_matrix operation for operation, so the two
 * should agree bit for bit for any finite quaternion. */
void geom_mat4_from_trs(GeomVec3 translation, GeomQuat rotation, GeomVec3 scale, GeomMat4* out);

/* a * b. */
void geom_mat4_mul(const GeomMat4* a, const GeomMat4* b, GeomMat4* out);
/* a * b for two affine matrices (bottom row 0 0 0 1); the result's bottom row is exactly
 * 0 0 0 1. */
void geom_mat4_mul_affine(const GeomMat4* a, const GeomMat4* b, GeomMat4* out);
void geom_mat4_transpose(const GeomMat4* a, GeomMat4* out);
float geom_mat4_determinant(const GeomMat4* a);
/* The general inverse, by cofactors. Returns 0 and writes the identity when the determinant
 * is zero or the result isn't finite. */
int geom_mat4_inverse(const GeomMat4* a, GeomMat4* out);
/* The inverse of an affine matrix (any 3x3 part, a translation, bottom row 0 0 0 1). Cheaper
 * than geom_mat4_inverse; the same failure rule. */
int geom_mat4_affine_inverse(const GeomMat4* a, GeomMat4* out);

/* m * (p, 1), with the bottom row taken to be 0 0 0 1. */
GeomVec3 geom_mat4_transform_point(const GeomMat4* m, GeomVec3 p);
/* m * (d, 0): the upper 3x3 only. */
GeomVec3 geom_mat4_transform_dir(const GeomMat4* m, GeomVec3 d);
/* m * v, all four rows. */
GeomVec4 geom_mat4_transform_v4(const GeomMat4* m, GeomVec4 v);
/* m * (p, 1) divided by its w, for projection matrices. Returns 0, with *out set to zero, when
 * w is zero. */
int geom_mat4_project_point(const GeomMat4* m, GeomVec3 p, GeomVec3* out);
GeomVec3 geom_mat4_get_translation(const GeomMat4* m);

/* A view matrix (world to camera) for a camera at eye looking at target, with up as the
 * rough up direction: the camera looks down its -z with +y up and +x to the right. When eye
 * and target are the same point the camera looks down world -z, and when up is parallel to
 * the view direction another up is picked, so the result is always a rotation and a
 * translation. */
void geom_mat4_look_at(GeomVec3 eye, GeomVec3 target, GeomVec3 up, GeomMat4* out);

/* A perspective projection. fov_y is the full vertical field of view in radians, aspect is
 * width over height, and near and far are positive distances in front of the camera. */
void geom_mat4_perspective(float fov_y, float aspect, float near_plane, float far_plane, GeomClipDepth depth,
                           GeomMat4* out);

#ifdef __cplusplus
}
#endif

#endif
