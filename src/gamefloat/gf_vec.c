/* Vec4 operations (spec A2). Every function computes into locals and stores at the end, so an
 * output may point at an input. */
#include "gf_internal.h"

void geom_gf_v_zero(GeomGfVec4* v) {
  v->x = 0.0f;
  v->y = 0.0f;
  v->z = 0.0f;
  v->w = 0.0f;
}

void geom_gf_v_reset(GeomGfVec4* v) {
  v->x = 0.0f;
  v->y = 0.0f;
  v->z = 0.0f;
  v->w = 1.0f;
}

float geom_gf_v_length(const GeomGfVec4* a) {
  float x2 = a->x * a->x;
  float y2 = a->y * a->y;
  float z2 = a->z * a->z;
  float s = x2 + y2;
  s = s + z2;
  return sqrtf(s);
}

float geom_gf_v_distance(const GeomGfVec4* a, const GeomGfVec4* b) {
  GeomGfVec4 d;
  d.x = b->x - a->x;
  d.y = b->y - a->y;
  d.z = b->z - a->z;
  d.w = 0.0f;
  return geom_gf_v_length(&d);
}

float geom_gf_v_xz_distance(const GeomGfVec4* a, const GeomGfVec4* b) {
  float dx = b->x - a->x;
  float dz = b->z - a->z;
  float s = (dx * dx) + (dz * dz);
  return sqrtf(s);
}

float geom_gf_v_dot(const GeomGfVec4* a, const GeomGfVec4* b) {
  float r = 0.0f + (a->x * b->x);
  r = r + (a->y * b->y);
  r = r + (a->z * b->z);
  return r;
}

static void set4(GeomGfVec4* out, float x, float y, float z, float w) {
  out->x = x;
  out->y = y;
  out->z = z;
  out->w = w;
}

void geom_gf_v_add(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b) {
  set4(out, a->x + b->x, a->y + b->y, a->z + b->z, 1.0f);
}

void geom_gf_v_sub(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b) {
  set4(out, a->x - b->x, a->y - b->y, a->z - b->z, 1.0f);
}

void geom_gf_v_mul(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b) {
  set4(out, a->x * b->x, a->y * b->y, a->z * b->z, 1.0f);
}

void geom_gf_v_scale(GeomGfVec4* out, const GeomGfVec4* a, float s) { set4(out, a->x * s, a->y * s, a->z * s, 1.0f); }

void geom_gf_v_div_scalar(GeomGfVec4* out, const GeomGfVec4* a, float f) {
  float q = 1.0f / f;
  set4(out, a->x * q, a->y * q, a->z * q, 1.0f);
}

void geom_gf_v_add_scaled(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float s) {
  set4(out, (b->x * s) + a->x, (b->y * s) + a->y, (b->z * s) + a->z, 1.0f);
}

void geom_gf_v_integrate(GeomGfVec4* p, const GeomGfVec4* vel, float dt) { geom_gf_v_add_scaled(p, p, vel, dt); }

void geom_gf_v_sub_scaled(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float s) {
  set4(out, a->x - (b->x * s), a->y - (b->y * s), a->z - (b->z * s), 1.0f);
}

void geom_gf_v_negate(GeomGfVec4* out, const GeomGfVec4* a) { set4(out, 0.0f - a->x, 0.0f - a->y, 0.0f - a->z, 1.0f); }

float gf_v_normalize_len_ok(GeomGfVec4* v, float len, int ok) {
  float f = geom_gf_v_length(v);
  float k = gf_cdiv(len, f, ok);
  v->x = v->x * k;
  v->y = v->y * k;
  v->z = v->z * k;
  return f;
}

/* Called directly, v is the caller's input: a NaN length comes from a NaN in v, and every CPU
 * here keeps that NaN's sign through the squares and sums, so nothing needs fixing. */
float geom_gf_v_normalize_len(GeomGfVec4* v, float len) { return gf_v_normalize_len_ok(v, len, 0); }

void geom_gf_v_normalize(GeomGfVec4* v, float len) { (void)gf_v_normalize_len_ok(v, len, 0); }

void gf_v_normalize_copy_ok(GeomGfVec4* dst, const GeomGfVec4* src, float len, int ok) {
  float f = geom_gf_v_length(src);
  if (f == 0.0f) {
    *dst = *src;
    dst->w = 1.0f;
    return;
  }
  float k = gf_cdiv(len, f, ok);
  set4(dst, src->x * k, src->y * k, src->z * k, 1.0f);
}

void geom_gf_v_normalize_copy(GeomGfVec4* dst, const GeomGfVec4* src, float len) { gf_v_normalize_copy_ok(dst, src, len, 0); }

void geom_gf_v_xz_normalize(GeomGfVec4* v, float len) {
  float f = sqrtf((v->x * v->x) + (v->z * v->z));
  if (f != 0.0f) {
    float k = geom_gf_checked_div(len, f);
    v->x = v->x * k;
    v->z = v->z * k;
  }
}

void geom_gf_v_cross3(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float w) {
  float x = (a->y * b->z) - (a->z * b->y);
  float y = (a->z * b->x) - (a->x * b->z);
  float z = (a->x * b->y) - (a->y * b->x);
  set4(out, x, y, z, w);
}

void geom_gf_v_cross(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b) {
  float p = a->x * b->x;
  geom_gf_v_cross3(out, a, b, p - p);
}

void geom_gf_v_flatten(GeomGfVec4* out, const GeomGfVec4* src, const GeomGfVec4* n) {
  GeomGfVec4 t, nn = *n;
  geom_gf_v_cross(&t, src, &nn);
  geom_gf_v_cross(out, &nn, &t);
}

void geom_gf_v_reflect_flat(GeomGfVec4* out, const GeomGfVec4* src, const GeomGfVec4* n) {
  GeomGfVec4 f;
  geom_gf_v_flatten(&f, src, n);
  set4(out, f.x + n->x, f.y + n->y, f.z + n->z, f.w);
}

static float seek_lane(float v, float target, float rate, float lo) {
  float d = target - v;
  d = geom_gf_min2(d, rate);
  d = geom_gf_max2(d, lo);
  return v + d;
}

void geom_gf_v_seek(GeomGfVec4* v, const GeomGfVec4* target, float rate) {
  float lo = 0.0f - rate;
  float x = seek_lane(v->x, target->x, rate, lo);
  float y = seek_lane(v->y, target->y, rate, lo);
  float z = seek_lane(v->z, target->z, rate, lo);
  set4(v, x, y, z, 1.0f);
}

void geom_gf_v_seek_smooth(GeomGfVec4* v, const GeomGfVec4* target, float max_step, float alpha) {
  float dx = target->x - v->x;
  float dy = target->y - v->y;
  float dz = target->z - v->z;
  if (dx == 0.0f && dy == 0.0f && dz == 0.0f) return;
  float sx = dx * alpha;
  float sy = dy * alpha;
  float sz = dz * alpha;
  float len = geom_gf_sqrt_abs(((sx * sx) + (sy * sy)) + (sz * sz));
  if (max_step >= len) {
    v->x = v->x + sx;
    v->y = v->y + sy;
    v->z = v->z + sz;
    return;
  }
  /* a NaN len that the subtraction or the alpha product made reaches checked_div's sign rule */
  len = gf_made_nan(len, gf_v3_ok(v) && gf_v3_ok(target) && !gf_nan(alpha));
  float k = geom_gf_checked_div(max_step, len);
  v->x = v->x + (k * sx);
  v->y = v->y + (k * sy);
  v->z = v->z + (k * sz);
}

void geom_gf_v_lerp(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t) {
  set4(out, a->x + ((b->x - a->x) * t), a->y + ((b->y - a->y) * t), a->z + ((b->z - a->z) * t), 1.0f);
}

void geom_gf_v_lerp_clamp(GeomGfVec4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t) {
  if (0.0f >= t) {
    *out = *a;
    return;
  }
  if (t >= 1.0f) {
    *out = *b;
    return;
  }
  geom_gf_v_lerp(out, a, b, t);
}

void geom_gf_v_rows_combine(GeomGfVec4* out, const GeomGfVec4* v, float w, const GeomGfMat4* m) {
  float vx = v->x, vy = v->y, vz = v->z;
  const GeomGfVec4* r0 = &m->row[0];
  const GeomGfVec4* r1 = &m->row[1];
  const GeomGfVec4* r2 = &m->row[2];
  const GeomGfVec4* r3 = &m->row[3];
  float x = r0->x * vx, y = r0->y * vx, z = r0->z * vx, ww = r0->w * vx;
  x = x + (r1->x * vy);
  y = y + (r1->y * vy);
  z = z + (r1->z * vy);
  ww = ww + (r1->w * vy);
  x = x + (r2->x * vz);
  y = y + (r2->y * vz);
  z = z + (r2->z * vz);
  ww = ww + (r2->w * vz);
  x = x + (r3->x * w);
  y = y + (r3->y * w);
  z = z + (r3->z * w);
  ww = ww + (r3->w * w);
  set4(out, x, y, z, ww);
}

void geom_gf_v_transform(GeomGfVec4* out, const GeomGfVec4* v, const GeomGfMat4* m) { geom_gf_v_rows_combine(out, v, v->w, m); }

float geom_gf_ray_plane(const GeomGfVec4* origin, const GeomGfVec4* dir, const GeomGfVec4* point, const GeomGfVec4* normal) {
  float d = geom_gf_v_dot(normal, dir);
  if (d == 0.0f || gf_nan(d)) return -1.0f;
  float num = geom_gf_v_dot(normal, origin) - geom_gf_v_dot(normal, point);
  return geom_gf_checked_div(num, geom_gf_negate(d));
}
