/* Turn-unit trigonometry and angle wrapping (spec A5). The constants are given as bit patterns
 * so no compiler's decimal conversion is involved. */
#include "gf_internal.h"

#define K(bits) gf_from_bits(bits##u)

#define TURN_TO_RAD K(0x38c90fda)
#define S1 K(0x3f7fffde)
#define S3 K(0xbe2aa8f5)
#define S5 K(0x3c086bf6)
#define S7 K(0xb94d2072)
#define S9 K(0x361aa27f)
#define C2 K(0xbeff0000)
#define C4 K(0x3d2a7a28)
#define C6 K(0xbab2bc31)
#define C8 K(0x37a933eb)
#define QUARTER 16384.0f
#define HALF 32768.0f
#define ASIN_MAX K(0x467ffffc)
#define TINY K(0x2d2febff)

static int16_t low16(int64_t i) {
  uint16_t u = (uint16_t)((uint64_t)i & 0xffffu);
  return (int16_t)(u >= 0x8000u ? (int32_t)u - 0x10000 : (int32_t)u);
}

float geom_gf_ang_wrap(float a) { return geom_gf_to_float(low16(geom_gf_to_int(a))); }

float geom_gf_ang_diff(float a, float b) {
  int64_t d = geom_gf_to_int(b) - geom_gf_to_int(a);
  return geom_gf_to_float(low16(d));
}

float geom_gf_ang_sub(float a, float b) { return geom_gf_ang_diff(b, a); }

float geom_gf_ang_seek(float v, float target, float max_step) {
  int32_t cv = low16(geom_gf_to_int(v));
  int32_t ct = low16(geom_gf_to_int(target));
  int32_t cm = low16(geom_gf_to_int(max_step));
  int32_t d = low16(ct - cv);
  int32_t r;
  if (d == -32768) {
    r = low16(cv + cm);
  } else if (cm >= (d < 0 ? -d : d)) {
    r = ct;
  } else if (d >= 0) {
    r = low16(cv + cm);
  } else {
    r = low16(cv - cm);
  }
  return geom_gf_to_float(r);
}

float geom_gf_tsin(float a) {
  float x = TURN_TO_RAD * geom_gf_ang_wrap(a);
  float p = S1 * x;
  float x2 = x * x;
  float x3 = x * x2;
  p = p + (S3 * x3);
  float x5 = x3 * x2;
  p = p + (S5 * x5);
  float x7 = x5 * x2;
  p = p + (S7 * x7);
  float x9 = x7 * x2;
  return p + (S9 * x9);
}

float geom_gf_tcos(float a) { return geom_gf_tsin(QUARTER + a); }

float geom_gf_ttan(float a) { return geom_gf_checked_div(geom_gf_tsin(a), geom_gf_tcos(a)); }

void geom_gf_tsincos(float a, float* s, float* c) {
  float x = TURN_TO_RAD * geom_gf_ang_wrap(a);
  float x2 = x * x;
  float x3 = x2 * x;
  float x4 = x2 * x2;
  float x5 = x3 * x2;
  float x6 = x3 * x3;
  float x7 = x4 * x3;
  float x8 = x4 * x4;
  float x9 = x5 * x4;
  float sn = ((((x * S1) + (x3 * S3)) + (x5 * S5)) + (x7 * S7)) + (x9 * S9);
  float cs = ((((1.0f) + (x2 * C2)) + (x4 * C4)) + (x6 * C6)) + (x8 * C8);
  *s = sn;
  *c = cs;
}

float geom_gf_sin_poly(float x) {
  float x2 = x * x;
  float x3 = x2 * x;
  float x4 = x2 * x2;
  float x5 = x3 * x2;
  float x7 = x4 * x3;
  float x9 = x5 * x4;
  return ((((x * S1) + (x3 * S3)) + (x5 * S5)) + (x7 * S7)) + (x9 * S9);
}

void geom_gf_v_sin_rad(GeomGfVec4* out, const GeomGfVec4* v) {
  float x = geom_gf_sin_poly(v->x);
  float y = geom_gf_sin_poly(v->y);
  float z = geom_gf_sin_poly(v->z);
  float w = geom_gf_sin_poly(v->w);
  out->x = x;
  out->y = y;
  out->z = z;
  out->w = w;
}

float geom_gf_tatan_oct(float y, float x) {
  int ok = !(gf_nan(x) || gf_nan(y));
  float u = geom_gf_checked_div(gf_made_nan(y - x, ok), gf_made_nan(y + x, ok));
  float u2 = u * u;
  float u3 = u * u2;
  float u4 = u2 * u2;
  float u5 = u3 * u2;
  float u7 = u4 * u3;
  float u9 = u5 * u4;
  float u11 = u7 * u4;
  float u13 = u9 * u4;
  float u15 = u11 * u4;
  float acc = (u * K(0x4622f97c)) + K(0x46000000);
  acc = acc + (u3 * K(0xc55946e1));
  acc = acc + (u5 * K(0x450207fd));
  acc = acc + (u7 * K(0xc4b556ce));
  acc = acc + (u9 * K(0x447b6ca4));
  acc = acc + (u11 * K(0xc411ca52));
  acc = acc + (u13 * K(0x43640558));
  acc = acc + (u15 * K(0xc2292434));
  return acc;
}

float geom_gf_tatan2(float y, float x) {
  if (x == 0.0f && y == 0.0f) return 0.0f;
  if (x < 0.0f && y < 0.0f) return -HALF + geom_gf_tatan_oct(geom_gf_negate(y), geom_gf_negate(x));
  if (y < 0.0f) return geom_gf_negate(geom_gf_tatan_oct(geom_gf_negate(y), x));
  if (x < 0.0f) return HALF - geom_gf_tatan_oct(y, geom_gf_negate(x));
  return geom_gf_tatan_oct(y, x);
}

float geom_gf_tasin(float x) {
  int neg = x < 0.0f;
  if (neg) x = geom_gf_negate(x);
  float r;
  if (1.0f < x) {
    r = ASIN_MAX;
  } else {
    float c = sqrtf(1.0f - (x * x));
    r = geom_gf_tatan_oct(x, c);
  }
  return neg ? geom_gf_negate(r) : r;
}

float geom_gf_tacos(float x) {
  float r = QUARTER - geom_gf_tasin(x);
  if (r == 0.0f) return TINY;
  return r;
}

float geom_gf_atan_rad_series(float x) {
  float x2 = x * x;
  float x3 = x * x2;
  float x4 = x2 * x2;
  float x5 = x3 * x2;
  float x7 = x4 * x3;
  float x9 = x5 * x4;
  float x11 = x7 * x4;
  float x13 = x9 * x4;
  float x15 = x11 * x4;
  float acc = (x * K(0x3f7ffff5)) + K(0x3f490fdb);
  acc = acc + (x3 * K(0xbeaaa61c));
  acc = acc + (x5 * K(0x3e4c40a6));
  acc = acc + (x7 * K(0xbe0e6c63));
  acc = acc + (x9 * K(0x3dc577df));
  acc = acc + (x11 * K(0xbd6501c4));
  acc = acc + (x13 * K(0x3cb31652));
  acc = acc + (x15 * K(0xbb84d7e7));
  return acc;
}

float geom_gf_v_yaw(const GeomGfVec4* v) { return geom_gf_tatan2(v->x, v->z); }

float geom_gf_v_pitch(const GeomGfVec4* v) {
  float h = sqrtf((v->x * v->x) + (v->z * v->z));
  return geom_gf_tatan2(v->y, h);
}

void geom_gf_v_rotate_y(GeomGfVec4* out, const GeomGfVec4* v, float angle) {
  GeomGfVec4 axis = {0.0f, 1.0f, 0.0f, 1.0f};
  GeomGfQuat q;
  GeomGfMat4 m;
  geom_gf_q_from_axis_angle(&q, &axis, angle);
  geom_gf_m_from_quat(&m, &q);
  geom_gf_v_transform(out, v, &m);
}
