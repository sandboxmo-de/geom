/* Rigid objects that move during a step. See geom/mover.h.
 *
 * Both the displacement and the sweep's relative move are written in terms of the differences
 * between the two poses, so that what doesn't change cancels exactly instead of leaving a
 * rounding error the size of the coordinates. */
#include "geom/mover.h"

#include "geom/mat4.h"
#include "geom/quat.h"
#include "geom/vec.h"

static int finite_f(float f) { return f - f == 0.0f; }
static int finite_v(GeomVec3 v) { return finite_f(v.x) && finite_f(v.y) && finite_f(v.z); }

static GeomVec3 column(const GeomMat4* m, int c) { return geom_v3(m->m[c * 4], m->m[c * 4 + 1], m->m[c * 4 + 2]); }

/* The inverse of the upper 3x3, with no translation. */
static int inverse_3x3(const GeomMat4* m, GeomMat4* out) {
  GeomMat4 r = *m;
  r.m[12] = r.m[13] = r.m[14] = 0.0f;
  return geom_mat4_affine_inverse(&r, out);
}

/* (a - b) * v, with the 3x3 parts only. */
static GeomVec3 transform_diff(const GeomMat4* a, const GeomMat4* b, GeomVec3 v) {
  GeomMat4 d;
  for (int i = 0; i < 16; i++) d.m[i] = a->m[i] - b->m[i];
  return geom_mat4_transform_dir(&d, v);
}

int geom_mover_pose_is_rigid(const GeomMat4* pose) {
  const float tol = 1e-3f;
  GeomVec3 c[3];
  for (int i = 0; i < 3; i++) c[i] = column(pose, i);
  for (int i = 0; i < 3; i++) {
    float l = geom_v3_dot(c[i], c[i]), d = geom_v3_dot(c[i], c[(i + 1) % 3]);
    if (!(l >= 1.0f - tol && l <= 1.0f + tol && d >= -tol && d <= tol)) return 0;
  }
  return geom_v3_dot(geom_v3_cross(c[0], c[1]), c[2]) > 0.0f && finite_v(geom_mat4_get_translation(pose));
}

/* How much a direction fixed to the object changes. */
static GeomVec3 dir_change(const GeomMat4* from, const GeomMat4* to, GeomVec3 d) {
  GeomMat4 inv;
  if (!inverse_3x3(from, &inv)) return geom_v3_zero();
  GeomVec3 r = transform_diff(to, from, geom_mat4_transform_dir(&inv, d));
  return finite_v(r) ? r : geom_v3_zero();
}

GeomVec3 geom_mover_displacement(const GeomMat4* from, const GeomMat4* to, GeomVec3 p) {
  GeomMat4 inv;
  if (!inverse_3x3(from, &inv)) return geom_v3_zero();
  GeomVec3 t0 = geom_mat4_get_translation(from), t1 = geom_mat4_get_translation(to);
  GeomVec3 local = geom_mat4_transform_dir(&inv, geom_v3_sub(p, t0));
  GeomVec3 r = geom_v3_add(transform_diff(to, from, local), geom_v3_sub(t1, t0));
  return finite_v(r) ? r : geom_v3_zero();
}

GeomVec3 geom_mover_carry_point(const GeomMat4* from, const GeomMat4* to, GeomVec3 p) {
  return geom_v3_add(p, geom_mover_displacement(from, to, p));
}

GeomVec3 geom_mover_carry_dir(const GeomMat4* from, const GeomMat4* to, GeomVec3 d) {
  return geom_v3_add(d, dir_change(from, to, d));
}

int geom_sweep_sphere_mover(GeomVec3 center, float radius, GeomVec3 move, const GeomMat4* from, const GeomMat4* to,
                            const void* tris, size_t stride, const uint32_t* list, uint32_t count,
                            GeomSweepHit* out) {
  if (!geom_mover_pose_is_rigid(from) || !geom_mover_pose_is_rigid(to)) return 0;
  GeomMat4 inv0, inv1;
  if (!inverse_3x3(from, &inv0) || !inverse_3x3(to, &inv1)) return 0;
  GeomVec3 t0 = geom_mat4_get_translation(from), t1 = geom_mat4_get_translation(to);

  /* With r the center relative to the object's origin at the start, the object-space start is
   * inv0 * r and the end is inv1 * (r + rel), where rel is the move relative to the origin. */
  GeomVec3 r = geom_v3_sub(center, t0);
  GeomVec3 rel = geom_v3_sub(move, geom_v3_sub(t1, t0));
  GeomVec3 start = geom_mat4_transform_dir(&inv0, r);
  GeomVec3 path = geom_v3_add(geom_mat4_transform_dir(&inv1, rel), transform_diff(&inv1, &inv0, r));
  if (!finite_v(start) || !finite_v(path) || !finite_v(move) || !finite_f(radius)) return 0;

  GeomSweepHit h;
  if (!geom_sweep_sphere_list(start, radius, path, tris, stride, list, count, &h)) return 0;
  if (!out) return 1;

  /* Back to world space: through the start pose, then by the fraction t of the turn from the
   * start pose to the end pose. */
  GeomVec3 to_point = geom_v3_sub(h.point, geom_v3_add_scaled(start, path, h.t));
  to_point = geom_mat4_transform_dir(from, to_point);
  GeomVec3 n = geom_mat4_transform_dir(from, h.normal);
  int turns = 0;
  for (int i = 0; i < 11; i++) turns |= i % 4 != 3 && from->m[i] != to->m[i];
  if (turns) {
    GeomMat4 turn;
    geom_mat4_mul_affine(to, &inv0, &turn);
    GeomQuat q = geom_quat_slerp(geom_quat_identity(), geom_quat_from_mat4(&turn), h.t);
    to_point = geom_quat_rotate(q, to_point);
    n = geom_quat_rotate(q, n);
  }
  h.point = geom_v3_add(geom_v3_add_scaled(center, move, h.t), to_point);
  h.normal = geom_v3_normalize_or(n, geom_v3(0.0f, 1.0f, 0.0f));
  *out = h;
  return 1;
}
