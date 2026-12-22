/* Quaternions. See geom/quat.h. */
#include "geom/quat.h"

#include "geom/mat4.h"
#include "geom/trig.h"
#include "geom/vec.h"

#include "root.h"

GeomQuat geom_quat(float x, float y, float z, float w) {
  GeomQuat q;
  q.x = x, q.y = y, q.z = z, q.w = w;
  return q;
}

GeomQuat geom_quat_identity(void) { return geom_quat(0.0f, 0.0f, 0.0f, 1.0f); }

GeomQuat geom_quat_mul(GeomQuat a, GeomQuat b) {
  return geom_quat(a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                   a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
}

GeomQuat geom_quat_conjugate(GeomQuat q) { return geom_quat(-q.x, -q.y, -q.z, q.w); }

float geom_quat_dot(GeomQuat a, GeomQuat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

GeomQuat geom_quat_inverse(GeomQuat q) {
  float n = geom_quat_dot(q, q);
  if (!(n > 1e-30f && n < 1e30f)) return geom_quat_identity();
  float inv = 1.0f / n;
  return geom_quat(-q.x * inv, -q.y * inv, -q.z * inv, q.w * inv);
}

GeomQuat geom_quat_normalize(GeomQuat q) {
  float n = geom_quat_dot(q, q);
  if (!(n > 1e-30f && n < 1e30f)) return geom_quat_identity();
  float inv = 1.0f / geom__root(n);
  return geom_quat(q.x * inv, q.y * inv, q.z * inv, q.w * inv);
}

GeomQuat geom_quat_from_axis_angle(GeomVec3 axis, float angle) {
  GeomVec3 a = geom_v3_normalize(axis);
  if (a.x == 0.0f && a.y == 0.0f && a.z == 0.0f) return geom_quat_identity();
  float s, c;
  geom_sincosf(angle * 0.5f, &s, &c);
  return geom_quat(a.x * s, a.y * s, a.z * s, c);
}

GeomQuat geom_quat_from_mat4(const GeomMat4* mat) {
  const float* m = mat->m;
#define A(r, c) m[(c) * 4 + (r)]
  float m00 = A(0, 0), m11 = A(1, 1), m22 = A(2, 2);
  float trace = m00 + m11 + m22;
  GeomQuat q;
  if (trace >= m00 && trace >= m11 && trace >= m22) {
    float s = geom__root(trace + 1.0f) * 2.0f;
    q = geom_quat((A(2, 1) - A(1, 2)) / s, (A(0, 2) - A(2, 0)) / s, (A(1, 0) - A(0, 1)) / s, s * 0.25f);
  } else if (m00 >= m11 && m00 >= m22) {
    float s = geom__root(1.0f + m00 - m11 - m22) * 2.0f;
    q = geom_quat(s * 0.25f, (A(0, 1) + A(1, 0)) / s, (A(0, 2) + A(2, 0)) / s, (A(2, 1) - A(1, 2)) / s);
  } else if (m11 >= m22) {
    float s = geom__root(1.0f + m11 - m00 - m22) * 2.0f;
    q = geom_quat((A(0, 1) + A(1, 0)) / s, s * 0.25f, (A(1, 2) + A(2, 1)) / s, (A(0, 2) - A(2, 0)) / s);
  } else {
    float s = geom__root(1.0f + m22 - m00 - m11) * 2.0f;
    q = geom_quat((A(0, 2) + A(2, 0)) / s, (A(1, 2) + A(2, 1)) / s, s * 0.25f, (A(1, 0) - A(0, 1)) / s);
  }
#undef A
  if (q.w < 0.0f) q = geom_quat(-q.x, -q.y, -q.z, -q.w);
  return geom_quat_normalize(q);
}

void geom_quat_to_mat4(GeomQuat q, GeomMat4* out) {
  geom_mat4_from_trs(geom_v3_zero(), q, geom_v3(1.0f, 1.0f, 1.0f), out);
}

GeomVec3 geom_quat_rotate(GeomQuat q, GeomVec3 v) {
  /* v + w t + u x t, with u the vector part and t = 2 u x v */
  GeomVec3 u = geom_v3(q.x, q.y, q.z);
  GeomVec3 t = geom_v3_scale(geom_v3_cross(u, v), 2.0f);
  return geom_v3_add(geom_v3_add(v, geom_v3_scale(t, q.w)), geom_v3_cross(u, t));
}

GeomQuat geom_quat_nlerp(GeomQuat a, GeomQuat b, float t) {
  if (geom_quat_dot(a, b) < 0.0f) b = geom_quat(-b.x, -b.y, -b.z, -b.w);
  return geom_quat_normalize(geom_quat(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
                                       a.w + (b.w - a.w) * t));
}

GeomQuat geom_quat_slerp(GeomQuat a, GeomQuat b, float t) {
  float d = geom_quat_dot(a, b);
  if (d < 0.0f) {
    b = geom_quat(-b.x, -b.y, -b.z, -b.w);
    d = -d;
  }
  if (!(d < 0.9999995f)) return geom_quat_nlerp(a, b, t);
  /* the angle between them from the chord lengths, which stays accurate near 0 where acos
   * of the dot product doesn't */
  GeomQuat diff = geom_quat(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w);
  GeomQuat sum = geom_quat(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w);
  float theta = 2.0f * geom_atan2f(geom__root(geom_quat_dot(diff, diff)), geom__root(geom_quat_dot(sum, sum)));
  float inv = 1.0f / geom_sinf(theta);
  float s0 = geom_sinf((1.0f - t) * theta) * inv;
  float s1 = geom_sinf(t * theta) * inv;
  return geom_quat_normalize(
      geom_quat(a.x * s0 + b.x * s1, a.y * s0 + b.y * s1, a.z * s0 + b.z * s1, a.w * s0 + b.w * s1));
}
