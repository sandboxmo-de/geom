/* Quaternions (spec A4). */
#include "gf_internal.h"

static void setq(GeomGfQuat* q, float x, float y, float z, float w) {
  q->x = x;
  q->y = y;
  q->z = z;
  q->w = w;
}

static int q_ok(const GeomGfQuat* q) { return !(gf_nan(q->x) || gf_nan(q->y) || gf_nan(q->z) || gf_nan(q->w)); }

void geom_gf_q_identity(GeomGfQuat* q) { setq(q, 0.0f, 0.0f, 0.0f, 1.0f); }

void geom_gf_q_negate(GeomGfQuat* out, const GeomGfQuat* q) {
  setq(out, 0.0f - q->x, 0.0f - q->y, 0.0f - q->z, 0.0f - q->w);
}

void geom_gf_q_conjugate(GeomGfQuat* out, const GeomGfQuat* q) {
  setq(out, 0.0f - q->x, 0.0f - q->y, 0.0f - q->z, 0.0f + q->w);
}

void geom_gf_q_scale(GeomGfQuat* out, const GeomGfQuat* q, float f) { setq(out, q->x * f, q->y * f, q->z * f, q->w * f); }

float geom_gf_q_dot(const GeomGfQuat* a, const GeomGfQuat* b) {
  float px = a->x * b->x;
  float py = a->y * b->y;
  float pz = a->z * b->z;
  float pw = a->w * b->w;
  float s = pw + pz;
  s = s + py;
  s = s + px;
  return 0.0f + s;
}

void geom_gf_q_mul(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b) {
  float cx = (a->y * b->z) - (a->z * b->y);
  float cy = (a->z * b->x) - (a->x * b->z);
  float cz = (a->x * b->y) - (a->y * b->x);
  float ex = (a->x * b->w) + (b->x * a->w);
  float ey = (a->y * b->w) + (b->y * a->w);
  float ez = (a->z * b->w) + (b->z * a->w);
  float p = a->w * b->w;
  float ew = p + p;
  ew = ew - p;
  ew = ew - (a->z * b->z);
  ew = ew - (a->y * b->y);
  ew = ew - (a->x * b->x);
  setq(out, ex + cx, ey + cy, ez + cz, ew + 0.0f);
}

void geom_gf_q_normalize(GeomGfQuat* q) {
  float sx = q->x * q->x;
  float sy = q->y * q->y;
  float sz = q->z * q->z;
  float sw = q->w * q->w;
  float s = ((sw + sz) + sy) + sx;
  float k = geom_gf_rsqrt_plain(s);
  setq(q, q->x * k, q->y * k, q->z * k, q->w * k);
}

void gf_q_from_matrix_ok(GeomGfQuat* out, const GeomGfMat4* m, int ok) {
  /* e[r][c] is lane c of row r */
  float e[3][3];
  int r, c;
  for (r = 0; r < 3; r++) {
    const float* row = &m->row[r].x;
    for (c = 0; c < 3; c++) e[r][c] = row[c];
  }
  float tr = (e[0][0] + e[1][1]) + e[2][2];
  if (0.0f < tr) {
    float s = sqrtf(1.0f + tr);
    float w = s / 2.0f;
    float k = gf_cdiv(0.5f, s, ok);
    setq(out, k * (e[1][2] - e[2][1]), k * (e[2][0] - e[0][2]), k * (e[0][1] - e[1][0]), w);
    return;
  }
  int i = 0, j = 1, k = 2;
  if (e[0][0] < e[1][1]) {
    i = 1;
    j = 2;
    k = 0;
  }
  if (e[i][i] < e[2][2]) {
    i = 2;
    j = 0;
    k = 1;
  }
  float q[3];
  float s = geom_gf_sqrt_abs((1.0f - (e[j][j] + e[k][k])) + e[i][i]);
  q[i] = s / 2.0f;
  if (s != 0.0f) s = gf_cdiv(0.5f, s, ok);
  float w = (e[j][k] - e[k][j]) * s;
  q[j] = (e[i][j] + e[j][i]) * s;
  q[k] = (e[i][k] + e[k][i]) * s;
  setq(out, q[0], q[1], q[2], w);
}

void geom_gf_q_from_matrix(GeomGfQuat* out, const GeomGfMat4* m) { gf_q_from_matrix_ok(out, m, gf_m3_ok(m)); }

static void blend(GeomGfQuat* out, const GeomGfQuat* a, float wa, const GeomGfQuat* b, float wb) {
  setq(out, (a->x * wa) + (b->x * wb), (a->y * wa) + (b->y * wb), (a->z * wa) + (b->z * wb), (a->w * wa) + (b->w * wb));
}

void geom_gf_q_slerp(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b, float t) {
  int ok = q_ok(a) && q_ok(b);
  float f = geom_gf_q_dot(a, b);
  float sign = 1.0f;
  if (f < 0.0f) {
    f = geom_gf_negate(f);
    sign = -1.0f;
  }
  if ((1.0f - f) < gf_from_bits(0x38d1b717u)) {
    float wa = 1.0f - t;
    float wb = t * sign;
    GeomGfQuat r;
    blend(&r, a, wa, b, wb);
    geom_gf_q_normalize(&r);
    *out = r;
    return;
  }
  float s = sqrtf(1.0f - (f * f));
  float x = gf_cdiv(s - f, s + f, ok);
  float inv = gf_cdiv(1.0f, s, ok);
  float ang = geom_gf_atan_rad_series(x);
  float u = (1.0f - t) * ang;
  float v = (t * ang) * sign;
  float su = geom_gf_sin_poly(u);
  float sv = geom_gf_sin_poly(v);
  float wa = su * inv;
  float wb = sv * inv;
  blend(out, a, wa, b, wb);
}

void geom_gf_q_nlerp(GeomGfQuat* out, const GeomGfQuat* a, const GeomGfQuat* b, float t) {
  float sign = geom_gf_q_dot(a, b) < 0.0f ? -1.0f : 1.0f;
  float wa = 1.0f - t;
  float wb = t * sign;
  GeomGfQuat r;
  blend(&r, a, wa, b, wb);
  geom_gf_q_normalize(&r);
  *out = r;
}

void geom_gf_q_from_axis_angle(GeomGfQuat* out, const GeomGfVec4* axis, float angle) {
  float h = angle / 2.0f;
  float s, c;
  geom_gf_tsincos(h, &s, &c);
  setq(out, axis->x * s, axis->y * s, axis->z * s, c);
}

static const GeomGfVec4 y_axis = {0.0f, 1.0f, 0.0f, 1.0f};

void geom_gf_q_rotate_local_y(GeomGfQuat* out, const GeomGfQuat* q, float angle) {
  GeomGfQuat r;
  geom_gf_q_from_axis_angle(&r, &y_axis, angle);
  geom_gf_q_mul(&r, q, &r);
  geom_gf_q_normalize(&r);
  *out = r;
}

void geom_gf_q_rotate_y(GeomGfQuat* out, const GeomGfQuat* q, float angle) {
  GeomGfQuat r;
  geom_gf_q_from_axis_angle(&r, &y_axis, angle);
  geom_gf_q_mul(&r, &r, q);
  geom_gf_q_normalize(&r);
  *out = r;
}

void geom_gf_q_rotate_about_row(GeomGfQuat* out, const GeomGfQuat* q, float angle, int row) {
  GeomGfMat4 m;
  GeomGfQuat r;
  geom_gf_m_from_quat(&m, q);
  geom_gf_q_from_axis_angle(&r, &m.row[row], angle);
  geom_gf_q_mul(&r, &r, q);
  geom_gf_q_normalize(&r);
  *out = r;
}

void geom_gf_q_rotate_x(GeomGfQuat* out, const GeomGfQuat* q, float angle) { geom_gf_q_rotate_about_row(out, q, angle, 0); }

void geom_gf_q_from_two_vectors(GeomGfQuat* out, const GeomGfVec4* a, const GeomGfVec4* b) {
  int ok = gf_v3_ok(a) && gf_v3_ok(b);
  GeomGfVec4 c;
  geom_gf_v_cross(&c, a, b);
  float len = geom_gf_v_length(&c);
  float d = geom_gf_v_dot(a, b);
  float k = gf_cdiv(geom_gf_sqrt_abs(0.5f * (1.0f - d)), len, ok);
  float w = geom_gf_sqrt_abs(0.5f * (1.0f + d));
  setq(out, c.x * k, c.y * k, c.z * k, w);
}

void geom_gf_q_basis_fwd_up_flat(GeomGfQuat* out, const GeomGfVec4* fwd, const GeomGfVec4* up) {
  int ok = gf_v3_ok(fwd) && gf_v3_ok(up);
  GeomGfMat4 m;
  gf_m_basis_fwd_up_flat_ok(&m, fwd, up, ok);
  gf_q_from_matrix_ok(out, &m, ok);
}

float geom_gf_q_yaw(const GeomGfQuat* q) {
  GeomGfVec4 z;
  geom_gf_q_axis_z(&z, q);
  return geom_gf_tatan2(z.x, z.z);
}

/* q = q_normalize(q_from_matrix(m) * q) */
static void apply_turn(GeomGfQuat* q, const GeomGfMat4* m, int ok) {
  GeomGfQuat r;
  gf_q_from_matrix_ok(&r, m, ok);
  geom_gf_q_mul(q, &r, q);
  geom_gf_q_normalize(q);
}

void geom_gf_q_turn_toward(GeomGfQuat* q, const GeomGfQuat* target, float turn_rate, float tilt_rate, int64_t turn_slow,
                           int64_t tilt_slow, float long_way, float dt) {
  int ok = q_ok(q) && q_ok(target) && !(gf_nan(turn_rate) || gf_nan(tilt_rate) || gf_nan(long_way) || gf_nan(dt));
  GeomGfMat4 m;
  if (0.0f < tilt_rate) {
    GeomGfVec4 y0, y1;
    geom_gf_q_axis_y(&y0, q);
    geom_gf_q_axis_y(&y1, target);
    gf_m_align_smooth_ok(&m, &y0, &y1, tilt_rate, tilt_slow, dt, 0, ok);
    apply_turn(q, &m, ok);
  }
  if (0.0f < turn_rate) {
    GeomGfVec4 up, z0, z1;
    geom_gf_q_axis_y(&up, q);
    geom_gf_q_axis_z(&z0, q);
    geom_gf_q_axis_z(&z1, target);
    geom_gf_v_flatten(&z0, &z0, &up);
    geom_gf_v_flatten(&z1, &z1, &up);
    gf_v_normalize_len_ok(&z0, 1.0f, ok);
    gf_v_normalize_len_ok(&z1, 1.0f, ok);
    int long_side = 0;
    if (long_way != 0.0f) {
      GeomGfVec4 cr;
      geom_gf_v_cross(&cr, &z0, &z1);
      long_side = (geom_gf_v_dot(&up, &cr) * long_way) < 0.0f;
    }
    gf_m_align_smooth_ok(&m, &z0, &z1, turn_rate, turn_slow, dt, long_side, ok);
    apply_turn(q, &m, ok);
  }
}

void geom_gf_v_rotate_by_quat(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfQuat* q) {
  GeomGfVec4 rows[3];
  geom_gf_quat_rows(rows, q);
  float vx = v->x, vy = v->y, vz = v->z, vw = v->w;
  float ax = 0.0f * vw, ay = 0.0f * vw, az = 0.0f * vw, aw = vw;
  ax = ax + (rows[0].x * vx);
  ay = ay + (rows[0].y * vx);
  az = az + (rows[0].z * vx);
  aw = aw + (rows[0].w * vx);
  ax = ax + (rows[1].x * vy);
  ay = ay + (rows[1].y * vy);
  az = az + (rows[1].z * vy);
  aw = aw + (rows[1].w * vy);
  ax = ax + (rows[2].x * vz);
  ay = ay + (rows[2].y * vz);
  az = az + (rows[2].z * vz);
  aw = aw + (rows[2].w * vz);
  out->x = ax;
  out->y = ay;
  out->z = az;
  out->w = aw;
}

float geom_gf_v_angle_between(const GeomGfVec4* a, const GeomGfVec4* b) {
  GeomGfVec4 na, nb;
  geom_gf_v_normalize_copy(&na, a, 1.0f);
  geom_gf_v_normalize_copy(&nb, b, 1.0f);
  float f = geom_gf_v_dot(&na, &nb);
  if (f >= 1.0f) return 0.0f;
  if (-1.0f >= f) return gf_from_bits(0x3c8d5f25u);
  return geom_gf_tacos(f);
}

void geom_gf_v_slerp_dir(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t) {
  if (0.0f >= t) {
    *out = *a;
    return;
  }
  if (t >= 1.0f) {
    *out = *b;
    return;
  }
  int ok = gf_v3_ok(a) && gf_v3_ok(b);
  GeomGfVec4 na, nb;
  GeomGfMat4 m;
  gf_v_normalize_copy_ok(&na, a, 1.0f, ok);
  gf_v_normalize_copy_ok(&nb, b, 1.0f, ok);
  gf_m_align_partial_linear_ok(&m, &na, &nb, t, ok);
  geom_gf_v_transform(out, a, &m);
}
