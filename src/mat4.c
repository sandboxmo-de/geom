/* 4x4 matrices. See geom/mat4.h. */
#include "geom/mat4.h"

#include "geom/vec.h"

#include "samebits/samebits.h"

#include <string.h>

void geom_mat4_identity(GeomMat4* out) {
  memset(out, 0, sizeof *out);
  out->m[0] = out->m[5] = out->m[10] = out->m[15] = 1.0f;
}

void geom_mat4_translation(GeomVec3 t, GeomMat4* out) {
  geom_mat4_identity(out);
  out->m[12] = t.x, out->m[13] = t.y, out->m[14] = t.z;
}

void geom_mat4_scaling(GeomVec3 s, GeomMat4* out) {
  geom_mat4_identity(out);
  out->m[0] = s.x, out->m[5] = s.y, out->m[10] = s.z;
}

/* Fills the 2x2 block of axes i and j (in that order) with a rotation by angle from i toward j. */
static void rotation(int i, int j, float angle, GeomMat4* out) {
  float s, c;
  sb_sincosf(angle, &s, &c);
  geom_mat4_identity(out);
  out->m[i * 4 + i] = c;
  out->m[i * 4 + j] = s;
  out->m[j * 4 + i] = -s;
  out->m[j * 4 + j] = c;
}

void geom_mat4_rotation_x(float angle, GeomMat4* out) { rotation(1, 2, angle, out); }
void geom_mat4_rotation_y(float angle, GeomMat4* out) { rotation(2, 0, angle, out); }
void geom_mat4_rotation_z(float angle, GeomMat4* out) { rotation(0, 1, angle, out); }

void geom_mat4_from_trs(GeomVec3 t, GeomQuat q, GeomVec3 sc, GeomMat4* out) {
  float x = q.x, y = q.y, z = q.z, w = q.w;
  float n = x * x + y * y + z * z + w * w;
  /* 2 / n normalizes without a square root */
  float s = 2.0f;
  if (!(n > 1e-30f && n < 1e30f)) {
    /* zero, too small or large to divide by, or NaN: no rotation. The quaternion's own
     * components go too, since 0 times a NaN would still be NaN. */
    s = 0.0f;
    x = y = z = w = 0.0f;
  } else {
    s = 2.0f / n;
  }
  float xx = s * x * x, yy = s * y * y, zz = s * z * z;
  float xy = s * x * y, xz = s * x * z, yz = s * y * z;
  float wx = s * w * x, wy = s * w * y, wz = s * w * z;
  float* m = out->m;
  m[0] = (1.0f - (yy + zz)) * sc.x, m[1] = (xy + wz) * sc.x, m[2] = (xz - wy) * sc.x, m[3] = 0.0f;
  m[4] = (xy - wz) * sc.y, m[5] = (1.0f - (xx + zz)) * sc.y, m[6] = (yz + wx) * sc.y, m[7] = 0.0f;
  m[8] = (xz + wy) * sc.z, m[9] = (yz - wx) * sc.z, m[10] = (1.0f - (xx + yy)) * sc.z, m[11] = 0.0f;
  m[12] = t.x, m[13] = t.y, m[14] = t.z, m[15] = 1.0f;
}

/* a's elements are read before anything is written, and each column of b before it's written, so out may be either. */
void geom_mat4_mul(const GeomMat4* a, const GeomMat4* b, GeomMat4* out) {
  const float* m = a->m;
  const float a0 = m[0], a1 = m[1], a2 = m[2], a3 = m[3], a4 = m[4], a5 = m[5], a6 = m[6], a7 = m[7];
  const float a8 = m[8], a9 = m[9], a10 = m[10], a11 = m[11], a12 = m[12], a13 = m[13], a14 = m[14], a15 = m[15];
  for (int c = 0; c < 16; c += 4) {
    const float x = b->m[c], y = b->m[c + 1], z = b->m[c + 2], w = b->m[c + 3];
    out->m[c] = a0 * x + a4 * y + a8 * z + a12 * w;
    out->m[c + 1] = a1 * x + a5 * y + a9 * z + a13 * w;
    out->m[c + 2] = a2 * x + a6 * y + a10 * z + a14 * w;
    out->m[c + 3] = a3 * x + a7 * y + a11 * z + a15 * w;
  }
}

void geom_mat4_mul_affine(const GeomMat4* a, const GeomMat4* b, GeomMat4* out) {
  const float* m = a->m;
  const float a0 = m[0], a1 = m[1], a2 = m[2], a4 = m[4], a5 = m[5], a6 = m[6];
  const float a8 = m[8], a9 = m[9], a10 = m[10], a12 = m[12], a13 = m[13], a14 = m[14];
  for (int c = 0; c < 16; c += 4) {
    const float x = b->m[c], y = b->m[c + 1], z = b->m[c + 2];
    float p = a0 * x + a4 * y + a8 * z, q = a1 * x + a5 * y + a9 * z, r = a2 * x + a6 * y + a10 * z;
    if (c == 12) p += a12, q += a13, r += a14;
    out->m[c] = p, out->m[c + 1] = q, out->m[c + 2] = r, out->m[c + 3] = c == 12 ? 1.0f : 0.0f;
  }
}

void geom_mat4_transpose(const GeomMat4* a, GeomMat4* out) {
  GeomMat4 r;
  for (int c = 0; c < 4; c++)
    for (int i = 0; i < 4; i++) r.m[c * 4 + i] = a->m[i * 4 + c];
  *out = r;
}

/* The 2x2 minors of the bottom two rows and of the top two rows, shared by the determinant and
 * the inverse. */
typedef struct Minors {
  float s[6], c[6];
} Minors;

static Minors minors(const float* m) {
  /* m[c * 4 + r]; a{r}{c} below is row r, column c */
#define A(r, c) m[(c) * 4 + (r)]
  Minors k;
  k.s[0] = A(0, 0) * A(1, 1) - A(1, 0) * A(0, 1);
  k.s[1] = A(0, 0) * A(1, 2) - A(1, 0) * A(0, 2);
  k.s[2] = A(0, 0) * A(1, 3) - A(1, 0) * A(0, 3);
  k.s[3] = A(0, 1) * A(1, 2) - A(1, 1) * A(0, 2);
  k.s[4] = A(0, 1) * A(1, 3) - A(1, 1) * A(0, 3);
  k.s[5] = A(0, 2) * A(1, 3) - A(1, 2) * A(0, 3);
  k.c[5] = A(2, 2) * A(3, 3) - A(3, 2) * A(2, 3);
  k.c[4] = A(2, 1) * A(3, 3) - A(3, 1) * A(2, 3);
  k.c[3] = A(2, 1) * A(3, 2) - A(3, 1) * A(2, 2);
  k.c[2] = A(2, 0) * A(3, 3) - A(3, 0) * A(2, 3);
  k.c[1] = A(2, 0) * A(3, 2) - A(3, 0) * A(2, 2);
  k.c[0] = A(2, 0) * A(3, 1) - A(3, 0) * A(2, 1);
#undef A
  return k;
}

static float det_of(const Minors* k) {
  return k->s[0] * k->c[5] - k->s[1] * k->c[4] + k->s[2] * k->c[3] + k->s[3] * k->c[2] - k->s[4] * k->c[1] +
         k->s[5] * k->c[0];
}

float geom_mat4_determinant(const GeomMat4* a) {
  Minors k = minors(a->m);
  return det_of(&k);
}

static int all_finite(const GeomMat4* m) {
  for (int i = 0; i < 16; i++)
    if (!(m->m[i] - m->m[i] == 0.0f)) return 0;
  return 1;
}

int geom_mat4_inverse(const GeomMat4* a, GeomMat4* out) {
  const float* m = a->m;
  Minors k = minors(m);
  float det = det_of(&k);
  if (det == 0.0f || !(det - det == 0.0f)) {
    geom_mat4_identity(out);
    return 0;
  }
  float inv = 1.0f / det;
#define A(r, c) m[(c) * 4 + (r)]
  GeomMat4 r;
#define R(rr, cc) r.m[(cc) * 4 + (rr)]
  R(0, 0) = (A(1, 1) * k.c[5] - A(1, 2) * k.c[4] + A(1, 3) * k.c[3]) * inv;
  R(0, 1) = (-A(0, 1) * k.c[5] + A(0, 2) * k.c[4] - A(0, 3) * k.c[3]) * inv;
  R(0, 2) = (A(3, 1) * k.s[5] - A(3, 2) * k.s[4] + A(3, 3) * k.s[3]) * inv;
  R(0, 3) = (-A(2, 1) * k.s[5] + A(2, 2) * k.s[4] - A(2, 3) * k.s[3]) * inv;
  R(1, 0) = (-A(1, 0) * k.c[5] + A(1, 2) * k.c[2] - A(1, 3) * k.c[1]) * inv;
  R(1, 1) = (A(0, 0) * k.c[5] - A(0, 2) * k.c[2] + A(0, 3) * k.c[1]) * inv;
  R(1, 2) = (-A(3, 0) * k.s[5] + A(3, 2) * k.s[2] - A(3, 3) * k.s[1]) * inv;
  R(1, 3) = (A(2, 0) * k.s[5] - A(2, 2) * k.s[2] + A(2, 3) * k.s[1]) * inv;
  R(2, 0) = (A(1, 0) * k.c[4] - A(1, 1) * k.c[2] + A(1, 3) * k.c[0]) * inv;
  R(2, 1) = (-A(0, 0) * k.c[4] + A(0, 1) * k.c[2] - A(0, 3) * k.c[0]) * inv;
  R(2, 2) = (A(3, 0) * k.s[4] - A(3, 1) * k.s[2] + A(3, 3) * k.s[0]) * inv;
  R(2, 3) = (-A(2, 0) * k.s[4] + A(2, 1) * k.s[2] - A(2, 3) * k.s[0]) * inv;
  R(3, 0) = (-A(1, 0) * k.c[3] + A(1, 1) * k.c[1] - A(1, 2) * k.c[0]) * inv;
  R(3, 1) = (A(0, 0) * k.c[3] - A(0, 1) * k.c[1] + A(0, 2) * k.c[0]) * inv;
  R(3, 2) = (-A(3, 0) * k.s[3] + A(3, 1) * k.s[1] - A(3, 2) * k.s[0]) * inv;
  R(3, 3) = (A(2, 0) * k.s[3] - A(2, 1) * k.s[1] + A(2, 2) * k.s[0]) * inv;
#undef R
#undef A
  if (!all_finite(&r)) {
    geom_mat4_identity(out);
    return 0;
  }
  *out = r;
  return 1;
}

int geom_mat4_affine_inverse(const GeomMat4* a, GeomMat4* out) {
  const float* m = a->m;
  /* the inverse of the 3x3 part is its adjugate over its determinant; the columns of the
   * adjugate's transpose are the cross products of the matrix's columns */
  GeomVec3 c0 = geom_v3(m[0], m[1], m[2]), c1 = geom_v3(m[4], m[5], m[6]), c2 = geom_v3(m[8], m[9], m[10]);
  GeomVec3 r0 = geom_v3_cross(c1, c2), r1 = geom_v3_cross(c2, c0), r2 = geom_v3_cross(c0, c1);
  float det = geom_v3_dot(c0, r0);
  if (det == 0.0f || !(det - det == 0.0f)) {
    geom_mat4_identity(out);
    return 0;
  }
  float inv = 1.0f / det;
  r0 = geom_v3_scale(r0, inv), r1 = geom_v3_scale(r1, inv), r2 = geom_v3_scale(r2, inv);
  /* r0, r1, r2 are the rows of the inverse */
  GeomVec3 t = geom_v3(m[12], m[13], m[14]);
  GeomMat4 r;
  r.m[0] = r0.x, r.m[4] = r0.y, r.m[8] = r0.z;
  r.m[1] = r1.x, r.m[5] = r1.y, r.m[9] = r1.z;
  r.m[2] = r2.x, r.m[6] = r2.y, r.m[10] = r2.z;
  r.m[3] = r.m[7] = r.m[11] = 0.0f;
  r.m[12] = -geom_v3_dot(r0, t);
  r.m[13] = -geom_v3_dot(r1, t);
  r.m[14] = -geom_v3_dot(r2, t);
  r.m[15] = 1.0f;
  if (!all_finite(&r)) {
    geom_mat4_identity(out);
    return 0;
  }
  *out = r;
  return 1;
}

GeomVec3 geom_mat4_transform_point(const GeomMat4* mat, GeomVec3 p) {
  const float* m = mat->m;
  return geom_v3(m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                 m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]);
}

GeomVec3 geom_mat4_transform_dir(const GeomMat4* mat, GeomVec3 d) {
  const float* m = mat->m;
  return geom_v3(m[0] * d.x + m[4] * d.y + m[8] * d.z, m[1] * d.x + m[5] * d.y + m[9] * d.z,
                 m[2] * d.x + m[6] * d.y + m[10] * d.z);
}

GeomVec4 geom_mat4_transform_v4(const GeomMat4* mat, GeomVec4 v) {
  const float* m = mat->m;
  return geom_v4(m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
                 m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
                 m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
                 m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w);
}

int geom_mat4_project_point(const GeomMat4* m, GeomVec3 p, GeomVec3* out) {
  GeomVec4 c = geom_mat4_transform_v4(m, geom_v4_from_v3(p, 1.0f));
  if (c.w == 0.0f) {
    *out = geom_v3_zero();
    return 0;
  }
  float inv = 1.0f / c.w;
  *out = geom_v3(c.x * inv, c.y * inv, c.z * inv);
  return 1;
}

GeomVec3 geom_mat4_get_translation(const GeomMat4* m) { return geom_v3(m->m[12], m->m[13], m->m[14]); }

void geom_mat4_look_at(GeomVec3 eye, GeomVec3 target, GeomVec3 up, GeomMat4* out) {
  GeomVec3 f = geom_v3_normalize_or(geom_v3_sub(target, eye), geom_v3(0.0f, 0.0f, -1.0f));
  GeomVec3 s = geom_v3_normalize(geom_v3_cross(f, up));
  if (s.x == 0.0f && s.y == 0.0f && s.z == 0.0f) {
    /* up is parallel to the view direction, or zero: use whichever world axis is least
     * parallel to f */
    GeomVec3 a = geom_v3_abs(f);
    GeomVec3 alt = a.y <= a.x && a.y <= a.z ? geom_v3(0.0f, 1.0f, 0.0f)
                   : a.z <= a.x             ? geom_v3(0.0f, 0.0f, 1.0f)
                                            : geom_v3(1.0f, 0.0f, 0.0f);
    s = geom_v3_normalize(geom_v3_cross(f, alt));
  }
  GeomVec3 u = geom_v3_cross(s, f);
  float* m = out->m;
  m[0] = s.x, m[4] = s.y, m[8] = s.z;
  m[1] = u.x, m[5] = u.y, m[9] = u.z;
  m[2] = -f.x, m[6] = -f.y, m[10] = -f.z;
  m[3] = m[7] = m[11] = 0.0f;
  m[12] = -geom_v3_dot(s, eye);
  m[13] = -geom_v3_dot(u, eye);
  m[14] = geom_v3_dot(f, eye);
  m[15] = 1.0f;
}

void geom_mat4_perspective(float fov_y, float aspect, float n, float f, GeomClipDepth depth, GeomMat4* out) {
  float y = 1.0f / sb_tanf(fov_y * 0.5f);
  float* m = out->m;
  memset(m, 0, sizeof out->m);
  m[0] = y / aspect;
  m[5] = y;
  m[11] = -1.0f;
  float inv = 1.0f / (n - f);
  if (depth == GEOM_DEPTH_ZERO_TO_ONE) {
    /* z_clip = f (z + n) / (n - f), which over w = -z is 0 at z = -n and 1 at z = -f */
    m[10] = f * inv;
    m[14] = n * f * inv;
  } else {
    m[10] = (f + n) * inv;
    m[14] = 2.0f * n * f * inv;
  }
}
