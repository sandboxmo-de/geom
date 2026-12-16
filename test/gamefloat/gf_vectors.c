/* One adapter per vector file: unpack the input words, call the gamefloat function, pack the
 * output words. Field order follows each file's schema (spec/vectors.md). */
#include "gf_vectors.h"

#include <stdio.h>
#include <string.h>

#include "crv1.h"
#include "geom/gamefloat/gamefloat.h"

static float F(const uint32_t* p) { return geom_gf_bits_to_float(*p); }
static int64_t I64(const uint32_t* p) { return (int64_t)((uint64_t)p[0] | ((uint64_t)p[1] << 32)); }
static void ldv(GeomGfVec4* v, const uint32_t* p) {
  v->x = F(p);
  v->y = F(p + 1);
  v->z = F(p + 2);
  v->w = F(p + 3);
}
static void ldq(GeomGfQuat* q, const uint32_t* p) {
  q->x = F(p);
  q->y = F(p + 1);
  q->z = F(p + 2);
  q->w = F(p + 3);
}
static void ldm(GeomGfMat4* m, const uint32_t* p) {
  int i;
  for (i = 0; i < 4; i++) ldv(&m->row[i], p + 4 * i);
}
static void stf(uint32_t* o, float f) { *o = geom_gf_float_bits(f); }
static void sti64(uint32_t* o, int64_t v) {
  o[0] = (uint32_t)((uint64_t)v & 0xffffffffu);
  o[1] = (uint32_t)((uint64_t)v >> 32);
}
static void stv(uint32_t* o, const GeomGfVec4* v) {
  stf(o, v->x);
  stf(o + 1, v->y);
  stf(o + 2, v->z);
  stf(o + 3, v->w);
}
static void stq(uint32_t* o, const GeomGfQuat* q) {
  stf(o, q->x);
  stf(o + 1, q->y);
  stf(o + 2, q->z);
  stf(o + 3, q->w);
}
static void stm(uint32_t* o, const GeomGfMat4* m) {
  int i;
  for (i = 0; i < 4; i++) stv(o + 4 * i, &m->row[i]);
}

/* a1 */
static void a1_fdiv(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_checked_div(F(in), F(in + 1))); }
static void a1_ftoi(const uint32_t* in, uint32_t* out) { sti64(out, geom_gf_to_int(F(in))); }
static void a1_itof(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_to_float(I64(in))); }
static void a1_itof_nonzero(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_itof_nonzero(I64(in))); }
static void a1_fneg(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_negate(F(in))); }
static void a1_nan_x86(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_nan_x86(F(in))); }
static void a1_fmax2(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_max2(F(in), F(in + 1))); }
static void a1_fmin2(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_min2(F(in), F(in + 1))); }
static void a1_fabs_cmp(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_abs_cmp(F(in))); }
static void a1_sqrt_abs(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_sqrt_abs(F(in))); }
static void a1_seek(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_seek(F(in), F(in + 1), F(in + 2))); }
static void a1_lerp(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_lerp(F(in), F(in + 1), F(in + 2))); }
static void a1_lerp_clamp(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_lerp_clamp(F(in), F(in + 1), F(in + 2))); }
static void a1_lerp_scale(const uint32_t* in, uint32_t* out) {
  stf(out, geom_gf_lerp_scale(F(in), F(in + 1), F(in + 2), F(in + 3), F(in + 4)));
}

/* a2 */
#define V2(name, call)                                         \
  static void a2_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfVec4 a, b, r;                                        \
    ldv(&a, in);                                               \
    ldv(&b, in + 4);                                           \
    call;                                                      \
    stv(out, &r);                                              \
  }
V2(v_add, geom_gf_v_add(&r, &a, &b))
V2(v_sub, geom_gf_v_sub(&r, &a, &b))
V2(v_mul, geom_gf_v_mul(&r, &a, &b))
V2(v_cross, geom_gf_v_cross(&r, &a, &b))
V2(v_flatten, geom_gf_v_flatten(&r, &a, &b))
V2(v_reflect_flat, geom_gf_v_reflect_flat(&r, &a, &b))
V2(v_cross3, geom_gf_v_cross3(&r, &a, &b, F(in + 8)))
V2(v_add_scaled, geom_gf_v_add_scaled(&r, &a, &b, F(in + 8)))
V2(v_sub_scaled, geom_gf_v_sub_scaled(&r, &a, &b, F(in + 8)))
V2(v_lerp, geom_gf_v_lerp(&r, &a, &b, F(in + 8)))
V2(v_lerp_clamp, geom_gf_v_lerp_clamp(&r, &a, &b, F(in + 8)))
V2(v_seek, (r = a, geom_gf_v_seek(&r, &b, F(in + 8))))
V2(v_seek_smooth, (r = a, geom_gf_v_seek_smooth(&r, &b, F(in + 8), F(in + 9))))
#undef V2

#define S1(name, call)                                         \
  static void a2_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfVec4 a, r;                                           \
    ldv(&a, in);                                               \
    call;                                                      \
    stv(out, &r);                                              \
  }
S1(v_scale, geom_gf_v_scale(&r, &a, F(in + 4)))
S1(v_div_scalar, geom_gf_v_div_scalar(&r, &a, F(in + 4)))
S1(v_negate, geom_gf_v_negate(&r, &a))
S1(v_normalize, (r = a, geom_gf_v_normalize(&r, F(in + 4))))
S1(v_xz_normalize, (r = a, geom_gf_v_xz_normalize(&r, F(in + 4))))
S1(v_normalize_copy, (ldv(&r, in + 5), geom_gf_v_normalize_copy(&r, &a, F(in + 4))))
#undef S1

static void a2_v_normalize_len(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  ldv(&a, in);
  float f = geom_gf_v_normalize_len(&a, F(in + 4));
  stv(out, &a);
  stf(out + 4, f);
}
static void a2_v_length(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  ldv(&a, in);
  stf(out, geom_gf_v_length(&a));
}
#define F2(name)                                                \
  static void a2_##name(const uint32_t* in, uint32_t* out) {  \
    GeomGfVec4 a, b;                                            \
    ldv(&a, in);                                                \
    ldv(&b, in + 4);                                            \
    stf(out, geom_gf_##name(&a, &b));                           \
  }
F2(v_distance)
F2(v_xz_distance)
F2(v_dot)
#undef F2
static void a2_v_rows_combine(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, r;
  GeomGfMat4 m;
  ldv(&a, in);
  ldm(&m, in + 5);
  geom_gf_v_rows_combine(&r, &a, F(in + 4), &m);
  stv(out, &r);
}
static void a2_v_transform(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, r;
  GeomGfMat4 m;
  ldv(&a, in);
  ldm(&m, in + 4);
  geom_gf_v_transform(&r, &a, &m);
  stv(out, &r);
}
static void a2_ray_plane(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 o, d, p, n;
  ldv(&o, in);
  ldv(&d, in + 4);
  ldv(&p, in + 8);
  ldv(&n, in + 12);
  stf(out, geom_gf_ray_plane(&o, &d, &p, &n));
}

/* a3 */
static void a3_m_transpose(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  ldm(&m, in);
  geom_gf_m_transpose(&m, &m);
  stm(out, &m);
}
static void a3_m_mul(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 a, b, r;
  ldm(&a, in);
  ldm(&b, in + 16);
  geom_gf_m_mul(&r, &a, &b);
  stm(out, &r);
}
static void a3_quat_rows(const uint32_t* in, uint32_t* out) {
  GeomGfQuat q;
  GeomGfVec4 rows[3];
  ldq(&q, in);
  geom_gf_quat_rows(rows, &q);
  stv(out, &rows[0]);
  stv(out + 4, &rows[1]);
  stv(out + 8, &rows[2]);
}
static void a3_m_from_quat(const uint32_t* in, uint32_t* out) {
  GeomGfQuat q;
  GeomGfMat4 m;
  ldq(&q, in);
  geom_gf_m_from_quat(&m, &q);
  stm(out, &m);
}
static void a3_m_from_tq(const uint32_t* in, uint32_t* out) {
  GeomGfTransformQ tq;
  GeomGfMat4 m;
  ldv(&tq.trans, in);
  ldq(&tq.rot, in + 4);
  ldv(&tq.scale, in + 8);
  geom_gf_m_from_tq(&m, &tq);
  stm(out, &m);
}
#define QAX(name)                                              \
  static void a3_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfQuat q;                                              \
    GeomGfVec4 r;                                              \
    ldq(&q, in);                                               \
    geom_gf_##name(&r, &q);                                    \
    stv(out, &r);                                              \
  }
QAX(q_axis_x)
QAX(q_axis_y)
QAX(q_axis_z)
#undef QAX
static void a3_m_axis_sin_cos(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  GeomGfMat4 m;
  ldv(&a, in);
  geom_gf_m_axis_sin_cos(&m, &a, F(in + 4), F(in + 5));
  stm(out, &m);
}
static void a3_m_axis_angle(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  GeomGfMat4 m;
  ldv(&a, in);
  geom_gf_m_axis_angle(&m, &a, F(in + 4));
  stm(out, &m);
}
static void a3_m_rotate_x(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  geom_gf_m_rotate_x(&m, F(in));
  stm(out, &m);
}
#define AL(name, call)                                         \
  static void a3_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfVec4 a, b;                                           \
    GeomGfMat4 m;                                              \
    ldv(&a, in);                                               \
    ldv(&b, in + 4);                                           \
    call;                                                      \
    stm(out, &m);                                              \
  }
AL(m_align, geom_gf_m_align(&m, &a, &b))
AL(m_align_max, geom_gf_m_align_max(&m, &a, &b, F(in + 8)))
AL(m_align_max_partial, geom_gf_m_align_max_partial(&m, &a, &b, F(in + 8), F(in + 9)))
AL(m_align_partial_linear, geom_gf_m_align_partial_linear(&m, &a, &b, F(in + 8)))
AL(m_align_smooth, geom_gf_m_align_smooth(&m, &a, &b, F(in + 8), I64(in + 9), F(in + 11), in[12] != 0))
AL(m_basis_fwd_down, geom_gf_m_basis_fwd_down(&m, &a, &b))
AL(m_basis_fwd_down_flat, geom_gf_m_basis_fwd_down_flat(&m, &a, &b))
AL(m_basis_fwd_up_flat, geom_gf_m_basis_fwd_up_flat(&m, &a, &b))
#undef AL
#define MV(name)                                               \
  static void a3_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfMat4 m;                                              \
    GeomGfVec4 r;                                              \
    ldm(&m, in);                                               \
    geom_gf_##name(&r, &m);                                    \
    stv(out, &r);                                              \
  }
MV(m_get_trans)
MV(m_get_scale)
#undef MV
static void a3_m_get_quat(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  GeomGfQuat q;
  ldm(&m, in);
  geom_gf_m_get_quat(&q, &m);
  stq(out, &q);
}
static void a3_m_set_scale(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  GeomGfVec4 s;
  ldm(&m, in);
  ldv(&s, in + 16);
  geom_gf_m_set_scale(&m, &s);
  stm(out, &m);
}
static void a3_m_set_quat(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  GeomGfQuat q;
  ldm(&m, in);
  ldq(&q, in + 16);
  geom_gf_m_set_quat(&m, &q);
  stm(out, &m);
}
static void a3_v_warp_to_surface(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 v, n, r;
  GeomGfMat4 m;
  ldv(&v, in);
  ldv(&n, in + 4);
  ldm(&m, in + 8);
  geom_gf_v_warp_to_surface(&r, &v, &n, &m);
  stv(out, &r);
}

/* a4 */
#define Q1(name, call)                                         \
  static void a4_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfQuat q, r;                                           \
    ldq(&q, in);                                               \
    call;                                                      \
    stq(out, &r);                                              \
  }
Q1(q_negate, geom_gf_q_negate(&r, &q))
Q1(q_conjugate, geom_gf_q_conjugate(&r, &q))
Q1(q_scale, geom_gf_q_scale(&r, &q, F(in + 4)))
Q1(q_normalize, (r = q, geom_gf_q_normalize(&r)))
Q1(q_rotate_local_y, geom_gf_q_rotate_local_y(&r, &q, F(in + 4)))
Q1(q_rotate_y, geom_gf_q_rotate_y(&r, &q, F(in + 4)))
Q1(q_rotate_x, geom_gf_q_rotate_x(&r, &q, F(in + 4)))
Q1(q_rotate_about_row, geom_gf_q_rotate_about_row(&r, &q, F(in + 4), (int)in[5]))
#undef Q1
#define Q2(name, call)                                         \
  static void a4_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfQuat a, b, r;                                        \
    ldq(&a, in);                                               \
    ldq(&b, in + 4);                                           \
    call;                                                      \
    stq(out, &r);                                              \
  }
Q2(q_mul, geom_gf_q_mul(&r, &a, &b))
Q2(q_slerp, geom_gf_q_slerp(&r, &a, &b, F(in + 8)))
Q2(q_nlerp, geom_gf_q_nlerp(&r, &a, &b, F(in + 8)))
Q2(q_turn_toward,
   (r = a, geom_gf_q_turn_toward(&r, &b, F(in + 8), F(in + 9), I64(in + 10), I64(in + 12), F(in + 14), F(in + 15))))
#undef Q2
static void a4_q_dot(const uint32_t* in, uint32_t* out) {
  GeomGfQuat a, b;
  ldq(&a, in);
  ldq(&b, in + 4);
  stf(out, geom_gf_q_dot(&a, &b));
}
static void a4_q_from_matrix(const uint32_t* in, uint32_t* out) {
  GeomGfMat4 m;
  GeomGfQuat q;
  ldm(&m, in);
  geom_gf_q_from_matrix(&q, &m);
  stq(out, &q);
}
static void a4_q_from_axis_angle(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  GeomGfQuat q;
  ldv(&a, in);
  geom_gf_q_from_axis_angle(&q, &a, F(in + 4));
  stq(out, &q);
}
#define VQ(name)                                               \
  static void a4_##name(const uint32_t* in, uint32_t* out) { \
    GeomGfVec4 a, b;                                           \
    GeomGfQuat q;                                              \
    ldv(&a, in);                                               \
    ldv(&b, in + 4);                                           \
    geom_gf_##name(&q, &a, &b);                                \
    stq(out, &q);                                              \
  }
VQ(q_from_two_vectors)
VQ(q_basis_fwd_up_flat)
#undef VQ
static void a4_q_yaw(const uint32_t* in, uint32_t* out) {
  GeomGfQuat q;
  ldq(&q, in);
  stf(out, geom_gf_q_yaw(&q));
}
static void a4_v_rotate_by_quat(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 v, r;
  GeomGfQuat q;
  ldv(&v, in);
  ldq(&q, in + 4);
  geom_gf_v_rotate_by_quat(&r, &v, &q);
  stv(out, &r);
}
static void a4_v_angle_between(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, b;
  ldv(&a, in);
  ldv(&b, in + 4);
  stf(out, geom_gf_v_angle_between(&a, &b));
}
static void a4_v_slerp_dir(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, b, r;
  ldv(&a, in);
  ldv(&b, in + 4);
  geom_gf_v_slerp_dir(&r, &a, &b, F(in + 8));
  stv(out, &r);
}

/* a5 */
#define T1(name)                                               \
  static void a5_##name(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_##name(F(in))); }
T1(ang_wrap)
T1(tsin)
T1(tcos)
T1(ttan)
T1(tasin)
T1(tacos)
T1(atan_rad_series)
#undef T1
#define T2(name)                                               \
  static void a5_##name(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_##name(F(in), F(in + 1))); }
T2(ang_diff)
T2(ang_sub)
T2(tatan_oct)
T2(tatan2)
#undef T2
static void a5_ang_seek(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_ang_seek(F(in), F(in + 1), F(in + 2))); }
static void a5_tsincos(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 r;
  ldv(&r, in + 1);
  geom_gf_tsincos(F(in), &r.x, &r.y);
  stv(out, &r);
}
static void a5_v_sin_rad(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, r;
  ldv(&a, in);
  geom_gf_v_sin_rad(&r, &a);
  stv(out, &r);
}
static void a5_v_yaw(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  ldv(&a, in);
  stf(out, geom_gf_v_yaw(&a));
}
static void a5_v_pitch(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a;
  ldv(&a, in);
  stf(out, geom_gf_v_pitch(&a));
}
static void a5_v_rotate_y(const uint32_t* in, uint32_t* out) {
  GeomGfVec4 a, r;
  ldv(&a, in);
  geom_gf_v_rotate_y(&r, &a, F(in + 4));
  stv(out, &r);
}

/* a6 */
static void a6_meters(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_meters(F(in))); }
static void a6_to_meters(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_to_meters(F(in))); }
static void a6_rad_to_turn(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_rad_to_turn(F(in))); }
static void a6_turn_to_rad(const uint32_t* in, uint32_t* out) { stf(out, geom_gf_turn_to_rad(F(in))); }

typedef struct HostFeed {
  const uint32_t* values;
  int step;
} HostFeed;
static uint32_t host_feed(void* ctx) {
  HostFeed* h = (HostFeed*)ctx;
  return h->values[h->step++];
}
static void a6_rng_sequence(const uint32_t* in, uint32_t* out) {
  GeomGfRng g;
  HostFeed h;
  int i;
  memset(&g, 0, sizeof g);
  h.values = in + 2;
  h.step = 0;
  if (in[1]) {
    g.host = host_feed;
    g.host_ctx = &h;
  }
  geom_gf_rng_seed(&g, F(in));
  out[0] = g.r;
  for (i = 0; i < 32; i++) {
    stf(out + 1 + i, geom_gf_rng_next(&g));
    out[33 + i] = g.r;
  }
}
static void a6_rng_range(const uint32_t* in, uint32_t* out) {
  GeomGfRng g;
  memset(&g, 0, sizeof g);
  g.r = in[0];
  stf(out, geom_gf_rng_range(&g, F(in + 1), F(in + 2)));
  out[1] = g.r;
}
static void a6_osc(const uint32_t* in, uint32_t* out) {
  GeomGfOsc s;
  float r = 0.0f;
  s.start = I64(in + 1);
  s.period = F(in + 3);
  s.duration = F(in + 4);
  s.amp = F(in + 5);
  s.damp_amp = F(in + 6);
  s.damp_period = F(in + 7);
  s.last = F(in + 8);
  int64_t now = I64(in + 9);
  switch (in[0]) {
    case 0: r = geom_gf_osc_update(&s, now); break;
    case 1: r = geom_gf_osc_sample(&s, now); break;
    case 2:
      geom_gf_osc_start(&s, F(in + 11), (int32_t)in[12], (int32_t)in[13], F(in + 14), F(in + 15), now, I64(in + 16));
      break;
    case 3: geom_gf_osc_stop_soon(&s); break;
    case 4: geom_gf_osc_clear(&s); break;
  }
  stf(out, r);
  sti64(out + 1, s.start);
  stf(out + 3, s.period);
  stf(out + 4, s.duration);
  stf(out + 5, s.amp);
  stf(out + 6, s.damp_amp);
  stf(out + 7, s.damp_period);
  stf(out + 8, s.last);
}

#define E(area, name) {#area "/" #name, area##_##name}
const GfVecEntry gf_vec_table[] = {
    E(a1, fdiv), E(a1, ftoi), E(a1, itof), E(a1, itof_nonzero), E(a1, fneg), E(a1, nan_x86), E(a1, fmax2), E(a1, fmin2),
    E(a1, fabs_cmp), E(a1, sqrt_abs), E(a1, seek), E(a1, lerp), E(a1, lerp_clamp), E(a1, lerp_scale),

    E(a2, v_length), E(a2, v_distance), E(a2, v_xz_distance), E(a2, v_dot), E(a2, v_add), E(a2, v_sub), E(a2, v_mul),
    E(a2, v_cross), E(a2, v_flatten), E(a2, v_reflect_flat), E(a2, v_cross3), E(a2, v_scale), E(a2, v_div_scalar),
    E(a2, v_add_scaled), E(a2, v_sub_scaled), E(a2, v_lerp), E(a2, v_lerp_clamp), E(a2, v_negate), E(a2, v_normalize),
    E(a2, v_normalize_len), E(a2, v_normalize_copy), E(a2, v_xz_normalize), E(a2, v_seek), E(a2, v_seek_smooth),
    E(a2, v_rows_combine), E(a2, v_transform), E(a2, ray_plane),

    E(a3, m_transpose), E(a3, m_mul), E(a3, quat_rows), E(a3, m_from_quat), E(a3, m_from_tq), E(a3, q_axis_x),
    E(a3, q_axis_y), E(a3, q_axis_z), E(a3, m_axis_sin_cos), E(a3, m_axis_angle), E(a3, m_rotate_x), E(a3, m_align),
    E(a3, m_align_max), E(a3, m_align_max_partial), E(a3, m_align_partial_linear), E(a3, m_align_smooth),
    E(a3, m_basis_fwd_down), E(a3, m_basis_fwd_down_flat), E(a3, m_basis_fwd_up_flat), E(a3, m_get_trans),
    E(a3, m_get_scale), E(a3, m_set_scale), E(a3, m_get_quat), E(a3, m_set_quat), E(a3, v_warp_to_surface),

    E(a4, q_negate), E(a4, q_conjugate), E(a4, q_scale), E(a4, q_dot), E(a4, q_mul), {"a4/q_mul_wide", a4_q_mul},
    E(a4, q_normalize), E(a4, q_from_matrix), E(a4, q_slerp), E(a4, q_nlerp), E(a4, q_from_axis_angle),
    E(a4, q_rotate_local_y), E(a4, q_rotate_y), E(a4, q_rotate_x), E(a4, q_rotate_about_row), E(a4, q_from_two_vectors),
    E(a4, q_basis_fwd_up_flat), E(a4, q_yaw), E(a4, q_turn_toward), E(a4, v_rotate_by_quat), E(a4, v_angle_between),
    E(a4, v_slerp_dir),

    E(a5, ang_wrap), E(a5, tsin), E(a5, tcos), E(a5, ttan), E(a5, tasin), E(a5, tacos), E(a5, atan_rad_series),
    E(a5, ang_diff), E(a5, ang_sub), E(a5, tatan_oct), E(a5, tatan2), E(a5, ang_seek), E(a5, tsincos), E(a5, v_sin_rad),
    E(a5, v_yaw), E(a5, v_pitch), E(a5, v_rotate_y),

    E(a6, meters), E(a6, to_meters), E(a6, rad_to_turn), E(a6, turn_to_rad), E(a6, rng_sequence), E(a6, rng_range),
    E(a6, osc),
};
#undef E
const int gf_vec_count = (int)(sizeof gf_vec_table / sizeof gf_vec_table[0]);

uint32_t gf_vec_check(const char* name, GfVecFn fn, const char* schema, uint32_t iw, uint32_t ow, const uint32_t* recs,
                      uint32_t n) {
  unsigned char mask[CRV1_MAX_WORDS];
  uint32_t got[CRV1_MAX_WORDS];
  uint32_t k, bad = 0;
  if (crv1_out_mask(schema, mask) != (int)ow) {
    printf("%s: can't read the schema \"%s\"\n", name, schema);
    return n ? n : 1;
  }
  for (k = 0; k < n; k++) {
    const uint32_t* rec = recs + (size_t)k * (iw + ow);
    int j;
    memset(got, 0, sizeof(uint32_t) * ow);
    fn(rec, got);
    j = crv1_same(rec + iw, got, (int)ow, mask);
    if (j >= 0) {
      if (bad < 5)
        printf("%s record %lu word %d: expected 0x%08lx, got 0x%08lx\n", name, (unsigned long)k, j,
               (unsigned long)rec[iw + (uint32_t)j], (unsigned long)got[j]);
      bad++;
    }
  }
  return bad;
}
