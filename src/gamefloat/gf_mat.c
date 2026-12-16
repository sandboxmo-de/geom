/* Matrices for row vectors (spec A3). */
#include "gf_internal.h"

static void set4(GeomGfVec4* v, float x, float y, float z, float w) {
  v->x = x;
  v->y = y;
  v->z = z;
  v->w = w;
}

static int q_ok(const GeomGfQuat* q) { return !(gf_nan(q->x) || gf_nan(q->y) || gf_nan(q->z) || gf_nan(q->w)); }

void geom_gf_m_identity(GeomGfMat4* m) {
  set4(&m->row[0], 1.0f, 0.0f, 0.0f, 0.0f);
  set4(&m->row[1], 0.0f, 1.0f, 0.0f, 0.0f);
  set4(&m->row[2], 0.0f, 0.0f, 1.0f, 0.0f);
  set4(&m->row[3], 0.0f, 0.0f, 0.0f, 1.0f);
}

void geom_gf_m_transpose(GeomGfMat4* out, const GeomGfMat4* src) {
  GeomGfMat4 r;
  const float* s = &src->row[0].x;
  float* d = &r.row[0].x;
  int i, j;
  for (i = 0; i < 4; i++)
    for (j = 0; j < 4; j++) d[4 * i + j] = s[4 * j + i];
  *out = r;
}

void geom_gf_m_mul(GeomGfMat4* out, const GeomGfMat4* a, const GeomGfMat4* b) {
  GeomGfMat4 r;
  int i;
  for (i = 0; i < 4; i++) geom_gf_v_rows_combine(&r.row[i], &a->row[i], a->row[i].w, b);
  *out = r;
}

void geom_gf_quat_rows(GeomGfVec4 rows[3], const GeomGfQuat* q) {
  float dx = q->x + q->x, dy = q->y + q->y, dz = q->z + q->z;
  GeomGfVec4 r[3];
  int i;
  set4(&r[0], 0.0f + q->w, 0.0f + q->z, 0.0f - q->y, 0.0f);
  set4(&r[1], 0.0f - q->z, 0.0f + q->w, 0.0f + q->x, 0.0f);
  set4(&r[2], 0.0f + q->y, 0.0f - q->x, 0.0f + q->w, 0.0f);
  for (i = 0; i < 3; i++) {
    float x = (dy * r[i].z) - (r[i].y * dz);
    float y = (dz * r[i].x) - (r[i].z * dx);
    float z = (dx * r[i].y) - (r[i].x * dy);
    set4(&r[i], x, y, z, 0.0f);
  }
  r[0].x = r[0].x + 1.0f;
  r[1].y = r[1].y + 1.0f;
  r[2].z = r[2].z + 1.0f;
  rows[0] = r[0];
  rows[1] = r[1];
  rows[2] = r[2];
}

void geom_gf_m_from_quat(GeomGfMat4* out, const GeomGfQuat* q) {
  GeomGfVec4 rows[3];
  geom_gf_quat_rows(rows, q);
  out->row[0] = rows[0];
  out->row[1] = rows[1];
  out->row[2] = rows[2];
  set4(&out->row[3], 0.0f, 0.0f, 0.0f, 1.0f);
}

static void scale4(GeomGfVec4* v, float s) { set4(v, v->x * s, v->y * s, v->z * s, v->w * s); }

void geom_gf_m_from_tq(GeomGfMat4* out, const GeomGfTransformQ* tq) {
  GeomGfMat4 m;
  geom_gf_m_from_quat(&m, &tq->rot);
  scale4(&m.row[0], tq->scale.x);
  scale4(&m.row[1], tq->scale.y);
  scale4(&m.row[2], tq->scale.z);
  set4(&m.row[3], tq->trans.x, tq->trans.y, tq->trans.z, 1.0f);
  *out = m;
}

static void q_axis(GeomGfVec4* out, const GeomGfQuat* q, int i) {
  GeomGfVec4 rows[3];
  geom_gf_quat_rows(rows, q);
  *out = rows[i];
}

void geom_gf_q_axis_x(GeomGfVec4* out, const GeomGfQuat* q) { q_axis(out, q, 0); }
void geom_gf_q_axis_y(GeomGfVec4* out, const GeomGfQuat* q) { q_axis(out, q, 1); }
void geom_gf_q_axis_z(GeomGfVec4* out, const GeomGfQuat* q) { q_axis(out, q, 2); }

void geom_gf_m_axis_sin_cos(GeomGfMat4* out, const GeomGfVec4* axis, float s, float c) {
  if ((gf_bits(axis->x) | gf_bits(axis->y) | gf_bits(axis->z)) == 0u) {
    geom_gf_m_identity(out);
    return;
  }
  float ax = axis->x, ay = axis->y, az = axis->z;
  float k = 1.0f - c;
  float pc = 0.0f + c;
  float sa_x = ax * s, sa_y = ay * s, sa_z = az * s;
  float b[3];
  b[0] = ax * k;
  b[1] = ay * k;
  b[2] = az * k;
  float t0[3], t1[3], t2[3];
  t0[0] = 0.0f + pc;
  t0[1] = 0.0f - sa_z;
  t0[2] = 0.0f + sa_y;
  t1[0] = 0.0f + sa_z;
  t1[1] = 0.0f + pc;
  t1[2] = 0.0f - sa_x;
  t2[0] = 0.0f - sa_y;
  t2[1] = 0.0f + sa_x;
  t2[2] = 0.0f + pc;
  GeomGfMat4 m;
  float* r0 = &m.row[0].x;
  float* r1 = &m.row[1].x;
  float* r2 = &m.row[2].x;
  int j;
  for (j = 0; j < 3; j++) {
    r0[j] = (b[j] * ax) + t0[j];
    r1[j] = (b[j] * ay) + t1[j];
    r2[j] = (b[j] * az) + t2[j];
  }
  m.row[0].w = 0.0f;
  m.row[1].w = 0.0f;
  m.row[2].w = 0.0f;
  set4(&m.row[3], 0.0f, 0.0f, 0.0f, 1.0f);
  *out = m;
}

void geom_gf_m_axis_angle(GeomGfMat4* out, const GeomGfVec4* axis, float angle) {
  geom_gf_m_axis_sin_cos(out, axis, geom_gf_tsin(angle), geom_gf_tcos(angle));
}

void geom_gf_m_rotate_x(GeomGfMat4* out, float angle) {
  float s = geom_gf_tsin(angle);
  float c = geom_gf_tcos(angle);
  GeomGfMat4 m;
  memset(&m, 0, sizeof m);
  m.row[0].x = 1.0f;
  m.row[1].y = c;
  m.row[1].z = s;
  m.row[2].y = geom_gf_negate(s);
  m.row[2].z = c;
  m.row[3].w = 1.0f;
  *out = m;
}

/* Steps shared by the align builders: the unit axis from v_cross(b, a), and c = v_dot(a, b). */
static float align_axis(GeomGfVec4* axis, const GeomGfVec4* a, const GeomGfVec4* b, int ok) {
  geom_gf_v_cross(axis, b, a);
  gf_v_normalize_len_ok(axis, 1.0f, ok);
  return geom_gf_v_dot(a, b);
}

static int ab_ok(const GeomGfVec4* a, const GeomGfVec4* b) { return gf_v3_ok(a) && gf_v3_ok(b); }

static void m_align_ok(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, int ok) {
  GeomGfVec4 axis;
  float c = align_axis(&axis, a, b, ok);
  float s = geom_gf_sqrt_abs(1.0f - (c * c));
  geom_gf_m_axis_sin_cos(out, &axis, s, c);
}

void geom_gf_m_align(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b) { m_align_ok(out, a, b, ab_ok(a, b)); }

void geom_gf_m_align_max(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float max_angle) {
  GeomGfVec4 axis;
  float c = align_axis(&axis, a, b, ab_ok(a, b));
  float cmax = geom_gf_tcos(max_angle);
  if (c < cmax) {
    geom_gf_m_axis_sin_cos(out, &axis, geom_gf_tsin(max_angle), cmax);
    return;
  }
  geom_gf_m_axis_sin_cos(out, &axis, geom_gf_sqrt_abs(1.0f - (c * c)), c);
}

void geom_gf_m_align_max_partial(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float max_angle, float t) {
  GeomGfVec4 axis;
  float c = align_axis(&axis, a, b, ab_ok(a, b));
  float cmax = geom_gf_tcos(max_angle);
  float cp = 1.0f + ((-1.0f + c) * t);
  if (cp < cmax) {
    geom_gf_m_axis_sin_cos(out, &axis, geom_gf_tsin(max_angle), cmax);
    return;
  }
  geom_gf_m_axis_sin_cos(out, &axis, geom_gf_sqrt_abs(1.0f - (cp * cp)), cp);
}

void gf_m_align_partial_linear_ok(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t, int ok) {
  GeomGfVec4 axis;
  float c = align_axis(&axis, a, b, ok);
  if (gf_from_bits(0x3f7ff972u) < geom_gf_abs_cmp(c)) {
    geom_gf_m_identity(out);
    return;
  }
  float c2 = geom_gf_tcos(t * geom_gf_tacos(c));
  geom_gf_m_axis_sin_cos(out, &axis, geom_gf_sqrt_abs(1.0f - (c2 * c2)), c2);
}

void geom_gf_m_align_partial_linear(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t) {
  gf_m_align_partial_linear_ok(out, a, b, t, ab_ok(a, b));
}

void gf_m_align_smooth_ok(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float rate, int64_t slow, float dt,
                          int long_way, int ok) {
  GeomGfVec4 axis;
  float c = align_axis(&axis, a, b, ok);
  float ang = geom_gf_tacos(c);
  if (long_way) ang = geom_gf_negate(ang);
  float lim = geom_gf_min2(rate * dt, gf_cdiv(5.0f * geom_gf_abs_cmp(ang), geom_gf_itof_nonzero(slow), ok));
  float f = geom_gf_max2(geom_gf_min2(ang, lim), geom_gf_negate(lim));
  geom_gf_m_axis_sin_cos(out, &axis, geom_gf_tsin(f), geom_gf_tcos(f));
}

void geom_gf_m_align_smooth(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float rate, int64_t slow, float dt,
                            int long_way) {
  gf_m_align_smooth_ok(out, a, b, rate, slow, dt, long_way, ab_ok(a, b));
}

static void basis_finish(GeomGfMat4* m) {
  set4(&m->row[3], 0.0f, 0.0f, 0.0f, 0.0f);
  m->row[0].w = 0.0f;
  m->row[1].w = 0.0f;
  m->row[2].w = 0.0f;
  m->row[3].w = 1.0f;
}

void geom_gf_m_basis_fwd_down(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* down) {
  int ok = ab_ok(fwd, down);
  GeomGfMat4 m;
  gf_v_normalize_copy_ok(&m.row[2], fwd, 1.0f, ok);
  geom_gf_v_cross(&m.row[0], &m.row[2], down);
  gf_v_normalize_len_ok(&m.row[0], 1.0f, ok);
  geom_gf_v_cross(&m.row[1], fwd, &m.row[0]);
  gf_v_normalize_len_ok(&m.row[1], 1.0f, ok);
  basis_finish(&m);
  *out = m;
}

static void basis_fwd_down_flat_ok(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* down, int ok) {
  GeomGfMat4 m;
  gf_v_normalize_copy_ok(&m.row[1], down, 1.0f, ok);
  geom_gf_v_negate(&m.row[1], &m.row[1]);
  geom_gf_v_cross(&m.row[0], &m.row[1], fwd);
  gf_v_normalize_len_ok(&m.row[0], 1.0f, ok);
  geom_gf_v_cross(&m.row[2], &m.row[0], &m.row[1]);
  gf_v_normalize_len_ok(&m.row[2], 1.0f, ok);
  basis_finish(&m);
  *out = m;
}

void geom_gf_m_basis_fwd_down_flat(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* down) {
  basis_fwd_down_flat_ok(out, fwd, down, ab_ok(fwd, down));
}

void gf_m_basis_fwd_up_flat_ok(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* up, int ok) {
  GeomGfVec4 down;
  geom_gf_v_negate(&down, up);
  basis_fwd_down_flat_ok(out, fwd, &down, ok);
}

void geom_gf_m_basis_fwd_up_flat(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* up) {
  gf_m_basis_fwd_up_flat_ok(out, fwd, up, ab_ok(fwd, up));
}

void geom_gf_m_get_trans(GeomGfVec4* out, const GeomGfMat4* m) {
  const GeomGfVec4* t = &m->row[3];
  float q = 1.0f / t->w;
  set4(out, t->x * q, t->y * q, t->z * q, 1.0f);
}

void geom_gf_m_get_scale(GeomGfVec4* out, const GeomGfMat4* m) {
  float x = geom_gf_v_length(&m->row[0]);
  float y = geom_gf_v_length(&m->row[1]);
  float z = geom_gf_v_length(&m->row[2]);
  set4(out, x, y, z, 1.0f);
}

void geom_gf_m_set_scale(GeomGfMat4* m, const GeomGfVec4* s) {
  float sx = s->x, sy = s->y, sz = s->z;
  geom_gf_v_normalize(&m->row[0], sx);
  geom_gf_v_normalize(&m->row[1], sy);
  geom_gf_v_normalize(&m->row[2], sz);
}

void geom_gf_m_get_quat(GeomGfQuat* out, const GeomGfMat4* m) {
  GeomGfMat4 c = *m;
  int ok = gf_m3_ok(m);
  gf_v_normalize_len_ok(&c.row[0], 1.0f, ok);
  gf_v_normalize_len_ok(&c.row[1], 1.0f, ok);
  gf_v_normalize_len_ok(&c.row[2], 1.0f, ok);
  gf_q_from_matrix_ok(out, &c, ok);
}

void geom_gf_m_set_quat(GeomGfMat4* m, const GeomGfQuat* q) {
  int ok = gf_m3_ok(m) && q_ok(q);
  GeomGfVec4 s;
  GeomGfMat4 r;
  geom_gf_m_get_scale(&s, m);
  geom_gf_m_from_quat(&r, q);
  gf_v_normalize_copy_ok(&m->row[0], &r.row[0], s.x, ok);
  gf_v_normalize_copy_ok(&m->row[1], &r.row[1], s.y, ok);
  gf_v_normalize_copy_ok(&m->row[2], &r.row[2], s.z, ok);
  m->row[0].w = 0.0f;
  m->row[1].w = 0.0f;
  m->row[2].w = 0.0f;
}

void geom_gf_v_warp_to_surface(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfVec4* normal, const GeomGfMat4* m) {
  GeomGfMat4 r;
  m_align_ok(&r, &m->row[1], normal, ab_ok(&m->row[1], normal));
  geom_gf_v_transform(out, v, &r);
}
