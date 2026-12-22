/* Vectors, matrices and quaternions. */
#include "check.h"
#include <string.h>

#include "samebits/samebits.h"

static void mat_near(const GeomMat4* a, const GeomMat4* b, float eps) {
  for (int i = 0; i < 16; i++) CHECK_NEAR(a->m[i], b->m[i], eps);
}

static void test_vec(void) {
  GeomVec3 a = geom_v3(1, 2, 3), b = geom_v3(4, -5, 6);
  CHECK_V3(geom_v3_add(a, b), 5, -3, 9, 0);
  CHECK_V3(geom_v3_sub(a, b), -3, 7, -3, 0);
  CHECK_V3(geom_v3_cross(geom_v3(1, 0, 0), geom_v3(0, 1, 0)), 0, 0, 1, 0);
  CHECK_NEAR(geom_v3_dot(a, b), 4 - 10 + 18, 0);
  CHECK_NEAR(geom_v3_len(geom_v3(3, 4, 0)), 5, 0);
  CHECK_V3(geom_v3_normalize(geom_v3(0, 0, 7)), 0, 0, 1, 0);
  /* zero, tiny, huge, infinite and NaN */
  CHECK_V3(geom_v3_normalize(geom_v3_zero()), 0, 0, 0, 0);
  CHECK_V3(geom_v3_normalize(geom_v3(1e-30f, 0, 0)), 0, 0, 0, 0);
  CHECK_V3(geom_v3_normalize(geom_v3(3e38f, 3e38f, 0)), 0.70710678f, 0.70710678f, 0, 1e-6);
  CHECK_V3(geom_v3_normalize(geom_v3(1e20f, 0, 0)), 1, 0, 0, 0);
  CHECK_V3(geom_v3_normalize(geom_v3(INFINITY, 0, 0)), 0, 0, 0, 0);
  CHECK_V3(geom_v3_normalize(geom_v3(NAN, 1, 0)), 0, 0, 0, 0);
  CHECK_V3(geom_v3_normalize_or(geom_v3_zero(), geom_v3(0, 1, 0)), 0, 1, 0, 0);
  CHECK_V3(geom_v3_lerp(a, b, 0.5f), 2.5f, -1.5f, 4.5f, 0);
  CHECK_V3(geom_v3_min(a, b), 1, -5, 3, 0);
  CHECK_V3(geom_v3_max(a, b), 4, 2, 6, 0);
  GeomVec4 v = geom_v4(1, 2, 3, 4);
  CHECK_NEAR(geom_v4_dot(v, v), 30, 0);
  CHECK(geom_v3_equal(geom_v4_xyz(geom_v4_from_v3(a, 9)), a));
}

static void test_mat4(void) {
  GeomMat4 id, t, r, s, m, inv, prod;
  geom_mat4_identity(&id);
  geom_mat4_translation(geom_v3(1, 2, 3), &t);
  CHECK(t.m[12] == 1 && t.m[13] == 2 && t.m[14] == 3);
  CHECK_V3(geom_mat4_transform_point(&t, geom_v3(1, 1, 1)), 2, 3, 4, 0);
  CHECK_V3(geom_mat4_transform_dir(&t, geom_v3(1, 1, 1)), 1, 1, 1, 0);

  /* rotations go counter-clockwise: x to y about z, y to z about x, z to x about y */
  geom_mat4_rotation_z(SB_HALF_PI, &r);
  CHECK_V3(geom_mat4_transform_dir(&r, geom_v3(1, 0, 0)), 0, 1, 0, 1e-7);
  geom_mat4_rotation_x(SB_HALF_PI, &r);
  CHECK_V3(geom_mat4_transform_dir(&r, geom_v3(0, 1, 0)), 0, 0, 1, 1e-7);
  geom_mat4_rotation_y(SB_HALF_PI, &r);
  CHECK_V3(geom_mat4_transform_dir(&r, geom_v3(0, 0, 1)), 1, 0, 0, 1e-7);

  /* TRS: scale, then rotate, then translate */
  GeomQuat q = geom_quat_from_axis_angle(geom_v3(0, 1, 0), SB_HALF_PI);
  geom_mat4_from_trs(geom_v3(10, 0, 0), q, geom_v3(2, 2, 2), &m);
  CHECK_V3(geom_mat4_transform_point(&m, geom_v3(0, 0, 1)), 12, 0, 0, 1e-6);
  /* matches the product of the pieces */
  geom_mat4_scaling(geom_v3(2, 2, 2), &s);
  geom_quat_to_mat4(q, &r);
  geom_mat4_translation(geom_v3(10, 0, 0), &t);
  geom_mat4_mul(&r, &s, &prod);
  geom_mat4_mul(&t, &prod, &prod); /* the output may be an input */
  mat_near(&prod, &m, 1e-6f);
  /* an unnormalized or zero quaternion */
  GeomMat4 m2;
  geom_mat4_from_trs(geom_v3(10, 0, 0), geom_quat(0, 3, 0, 3), geom_v3(2, 2, 2), &m2);
  mat_near(&m2, &m, 1e-6f);
  geom_mat4_from_trs(geom_v3_zero(), geom_quat(0, 0, 0, 0), geom_v3(1, 1, 1), &m2);
  mat_near(&m2, &id, 0);
  geom_mat4_from_trs(geom_v3_zero(), geom_quat(NAN, 0, 0, 1), geom_v3(1, 1, 1), &m2);
  mat_near(&m2, &id, 0);

  /* inverses */
  CHECK(geom_mat4_inverse(&m, &inv));
  geom_mat4_mul(&m, &inv, &prod);
  mat_near(&prod, &id, 1e-6f);
  CHECK(geom_mat4_affine_inverse(&m, &inv));
  geom_mat4_mul(&inv, &m, &prod);
  mat_near(&prod, &id, 1e-6f);
  GeomMat4 gen = {{2, 1, 0, 1, 0, 3, 1, 0, 1, 0, 4, 2, 1, 2, 0, 5}};
  CHECK(geom_mat4_inverse(&gen, &inv));
  geom_mat4_mul(&gen, &inv, &prod);
  mat_near(&prod, &id, 1e-5f);
  CHECK_NEAR(geom_mat4_determinant(&id), 1, 0);
  GeomMat4 zero;
  memset(&zero, 0, sizeof zero);
  CHECK(!geom_mat4_inverse(&zero, &inv));
  mat_near(&inv, &id, 0);
  CHECK(!geom_mat4_affine_inverse(&zero, &inv));

  geom_mat4_transpose(&gen, &prod);
  CHECK(prod.m[1] == gen.m[4] && prod.m[12] == gen.m[3]);

  /* look_at: the eye goes to the origin, the target onto -z */
  GeomMat4 view;
  geom_mat4_look_at(geom_v3(0, 0, 5), geom_v3(0, 0, 0), geom_v3(0, 1, 0), &view);
  CHECK_V3(geom_mat4_transform_point(&view, geom_v3(0, 0, 5)), 0, 0, 0, 1e-6);
  CHECK_V3(geom_mat4_transform_point(&view, geom_v3(0, 0, 0)), 0, 0, -5, 1e-6);
  geom_mat4_look_at(geom_v3(1, 2, 3), geom_v3(4, -1, 7), geom_v3(0, 1, 0), &view);
  GeomVec3 tv = geom_mat4_transform_point(&view, geom_v3(4, -1, 7));
  CHECK_NEAR(tv.x, 0, 1e-5);
  CHECK_NEAR(tv.y, 0, 1e-5);
  CHECK(tv.z < 0);
  /* degenerate: up along the view direction, and eye on the target */
  geom_mat4_look_at(geom_v3(0, 5, 0), geom_v3(0, 0, 0), geom_v3(0, 1, 0), &view);
  for (int i = 0; i < 16; i++) CHECK(isfinite(view.m[i]));
  CHECK(geom_mat4_affine_inverse(&view, &inv));
  geom_mat4_look_at(geom_v3(1, 1, 1), geom_v3(1, 1, 1), geom_v3(0, 0, 0), &view);
  for (int i = 0; i < 16; i++) CHECK(isfinite(view.m[i]));

  /* perspective: near and far land on the right depths in both conventions */
  GeomMat4 proj;
  GeomVec3 c;
  geom_mat4_perspective(SB_HALF_PI, 2.0f, 0.5f, 100.0f, GEOM_DEPTH_NEG_ONE_TO_ONE, &proj);
  CHECK(geom_mat4_project_point(&proj, geom_v3(0, 0, -0.5f), &c));
  CHECK_NEAR(c.z, -1, 1e-6);
  geom_mat4_project_point(&proj, geom_v3(0, 0, -100), &c);
  CHECK_NEAR(c.z, 1, 1e-5);
  geom_mat4_project_point(&proj, geom_v3(1, 1, -1), &c); /* 45 degrees up is the top edge */
  CHECK_NEAR(c.y, 1, 1e-6);
  CHECK_NEAR(c.x, 0.5f, 1e-6);
  geom_mat4_perspective(SB_HALF_PI, 2.0f, 0.5f, 100.0f, GEOM_DEPTH_ZERO_TO_ONE, &proj);
  geom_mat4_project_point(&proj, geom_v3(0, 0, -0.5f), &c);
  CHECK_NEAR(c.z, 0, 1e-6);
  geom_mat4_project_point(&proj, geom_v3(0, 0, -100), &c);
  CHECK_NEAR(c.z, 1, 1e-5);
  CHECK(!geom_mat4_project_point(&proj, geom_v3(1, 1, 0), &c));
}

static void test_quat(void) {
  GeomQuat a = geom_quat_from_axis_angle(geom_v3(0, 0, 2), SB_HALF_PI);
  CHECK_V3(geom_quat_rotate(a, geom_v3(1, 0, 0)), 0, 1, 0, 1e-7);
  CHECK(geom_quat_from_axis_angle(geom_v3_zero(), 1.0f).w == 1.0f);
  /* mul applies the right one first */
  GeomQuat b = geom_quat_from_axis_angle(geom_v3(1, 0, 0), SB_HALF_PI);
  GeomVec3 v = geom_v3(0, 1, 0);
  GeomVec3 seq = geom_quat_rotate(a, geom_quat_rotate(b, v));
  GeomVec3 comb = geom_quat_rotate(geom_quat_mul(a, b), v);
  CHECK_V3(comb, seq.x, seq.y, seq.z, 1e-6);
  /* and agrees with matrices */
  GeomMat4 ma, mb, mab;
  geom_quat_to_mat4(a, &ma);
  geom_quat_to_mat4(b, &mb);
  geom_mat4_mul(&ma, &mb, &mab);
  GeomVec3 mv = geom_mat4_transform_dir(&mab, v);
  CHECK_V3(mv, seq.x, seq.y, seq.z, 1e-6);

  /* matrix round trips through all four branches of Shepperd's method */
  float angles[4] = {0.3f, 3.0f, 3.1f, -2.9f};
  GeomVec3 axes[4] = {geom_v3(1, 2, 3), geom_v3(1, 0.1f, 0.1f), geom_v3(0.1f, 1, 0.2f), geom_v3(0.1f, 0.2f, 1)};
  for (int i = 0; i < 4; i++) {
    GeomQuat q = geom_quat_from_axis_angle(axes[i], angles[i]);
    if (q.w < 0) q = geom_quat(-q.x, -q.y, -q.z, -q.w);
    GeomMat4 m;
    geom_quat_to_mat4(q, &m);
    GeomQuat back = geom_quat_from_mat4(&m);
    CHECK_NEAR(back.x, q.x, 1e-6);
    CHECK_NEAR(back.y, q.y, 1e-6);
    CHECK_NEAR(back.z, q.z, 1e-6);
    CHECK_NEAR(back.w, q.w, 1e-6);
  }
  GeomMat4 zero;
  memset(&zero, 0, sizeof zero);
  GeomQuat zq = geom_quat_from_mat4(&zero);
  CHECK(isfinite(zq.x) && isfinite(zq.w));

  /* slerp: constant speed, the short way, and the close-together fallback */
  GeomQuat q0 = geom_quat_identity();
  GeomQuat q1 = geom_quat_from_axis_angle(geom_v3(0, 1, 0), 2.0f);
  GeomQuat h = geom_quat_slerp(q0, q1, 0.25f);
  GeomQuat ex = geom_quat_from_axis_angle(geom_v3(0, 1, 0), 0.5f);
  CHECK_NEAR(h.y, ex.y, 1e-6);
  CHECK_NEAR(h.w, ex.w, 1e-6);
  GeomQuat neg = geom_quat(-q1.x, -q1.y, -q1.z, -q1.w);
  h = geom_quat_slerp(q0, neg, 0.25f);
  CHECK_NEAR(fabsf(h.y), ex.y, 1e-6);
  GeomQuat tiny = geom_quat_from_axis_angle(geom_v3(0, 1, 0), 1e-5f);
  h = geom_quat_slerp(q0, tiny, 0.5f);
  CHECK(isfinite(h.x) && isfinite(h.w));
  CHECK_NEAR(geom_quat_dot(h, h), 1, 1e-6);
  h = geom_quat_slerp(q0, q0, 0.5f);
  CHECK(h.w == 1.0f);
  h = geom_quat_nlerp(q0, q1, 1.0f);
  CHECK_NEAR(h.y, q1.y, 1e-6);
  GeomQuat inv = geom_quat_inverse(geom_quat(0, 0, 0, 2));
  CHECK_NEAR(inv.w, 0.5f, 0);
  CHECK(geom_quat_inverse(geom_quat(0, 0, 0, 0)).w == 1.0f);
  CHECK(geom_quat_normalize(geom_quat(NAN, 0, 0, 0)).w == 1.0f);
}

/* The products against the plain triple loop, to the bit, also when the output is an input. */
static void test_products(void) {
  uint32_t seed = 9;
  for (int t = 0; t < 2000; t++) {
    GeomMat4 a, b, full, affine, got;
    for (int i = 0; i < 16; i++) {
      a.m[i] = (float)(int32_t)(seed = seed * 1664525u + 1013904223u) * (t & 1 ? 1e-9f : 3e-30f);
      b.m[i] = (float)(int32_t)(seed = seed * 1664525u + 1013904223u) * 1e-9f;
    }
    for (int c = 0; c < 4; c++)
      for (int i = 0; i < 4; i++) {
        const float* v = &b.m[4 * c];
        full.m[4 * c + i] = a.m[i] * v[0] + a.m[4 + i] * v[1] + a.m[8 + i] * v[2] + a.m[12 + i] * v[3];
        affine.m[4 * c + i] = i == 3 ? (c == 3 ? 1.0f : 0.0f) : a.m[i] * v[0] + a.m[4 + i] * v[1] + a.m[8 + i] * v[2];
        if (c == 3 && i < 3) affine.m[12 + i] += a.m[12 + i];
      }
    geom_mat4_mul(&a, &b, &got);
    CHECK(!memcmp(&got, &full, sizeof got));
    got = a, geom_mat4_mul(&got, &b, &got);
    CHECK(!memcmp(&got, &full, sizeof got));
    got = b, geom_mat4_mul(&a, &got, &got);
    CHECK(!memcmp(&got, &full, sizeof got));
    geom_mat4_mul_affine(&a, &b, &got);
    CHECK(!memcmp(&got, &affine, sizeof got));
    got = a, geom_mat4_mul_affine(&got, &b, &got);
    CHECK(!memcmp(&got, &affine, sizeof got));
    got = b, geom_mat4_mul_affine(&a, &got, &got);
    CHECK(!memcmp(&got, &affine, sizeof got));
  }
}

int main(void) {
  test_products();
  test_vec();
  test_mat4();
  test_quat();
  return check_done("test_vec_mat_quat");
}
