/* The float rules (spec A1). */
#include "gf_internal.h"

int geom_gf_isnan(float f) { return gf_nan(f); }

float geom_gf_bits_to_float(uint32_t u) { return gf_from_bits(u); }

uint32_t geom_gf_float_bits(float f) { return gf_bits(f); }

float geom_gf_checked_div(float a, float b) {
  if (b == 0.0f || gf_nan(b)) {
    uint32_t sign = (gf_bits(a) ^ gf_bits(b)) & 0x80000000u;
    return gf_from_bits(sign | GEOM_GF_FLOAT_MAX_BITS);
  }
  return a / b;
}

int64_t geom_gf_to_int(float f) {
  if (f > -2147483648.0f && f < 2147483648.0f) return (int64_t)(int32_t)f;
  return (int64_t)INT32_MIN;
}

float geom_gf_to_float(int64_t i) {
  uint32_t sign = 0;
  uint64_t m;
  if (i < 0) {
    sign = 0x80000000u;
    m = 0u - (uint64_t)i;
  } else {
    m = (uint64_t)i;
  }
  if (m < (1u << 24)) {
    /* exact */
    float f = (float)(int32_t)m;
    return sign ? 0.0f - f : f;
  }
  int top = 63;
  while (!(m >> top)) top--;
  int shift = top - 23;
  uint64_t mant = m >> shift;
  uint64_t rem = m & ((((uint64_t)1) << shift) - 1u);
  uint64_t half = ((uint64_t)1) << (shift - 1);
  if (rem > half || (rem == half && (mant & 1u))) mant++;
  if (mant == (((uint64_t)1) << 24)) {
    mant >>= 1;
    top++;
  }
  uint32_t bits = sign | ((uint32_t)(top + 127) << 23) | ((uint32_t)mant & 0x007fffffu);
  return gf_from_bits(bits);
}

float geom_gf_negate(float x) { return 0.0f - x; }

float geom_gf_nan_x86(float f) { return gf_nan(f) ? gf_from_bits(0xffc00000u) : f; }

float geom_gf_max2(float a, float b) { return a > b ? a : b; }

float geom_gf_min2(float a, float b) { return a < b ? a : b; }

float geom_gf_abs_cmp(float x) { return x < 0.0f ? 0.0f - x : x; }

float geom_gf_sqrt_abs(float x) { return sqrtf(geom_gf_abs_cmp(x)); }

float geom_gf_seek(float x, float target, float rate) {
  float d = target - x;
  if (rate >= geom_gf_abs_cmp(d)) return target;
  if (d >= 0.0f) return x + rate;
  return x - rate;
}

float geom_gf_lerp(float a, float b, float t) {
  float d = b - a;
  float p = t * d;
  return a + p;
}

float geom_gf_lerp_clamp(float a, float b, float t) {
  if (0.0f >= t) return a;
  if (t >= 1.0f) return b;
  float u = 1.0f - t;
  float p = u * a;
  float q = t * b;
  return p + q;
}

float geom_gf_lerp_scale(float out0, float out1, float x, float in0, float in1) {
  int ok = !(gf_nan(x) || gf_nan(in0) || gf_nan(in1));
  float n = gf_made_nan(x - in0, ok);
  float d = gf_made_nan(in1 - in0, ok);
  float q = geom_gf_checked_div(n, d);
  float c = geom_gf_min2(geom_gf_max2(q, 0.0f), 1.0f);
  float u = 1.0f - c;
  return (u * out0) + (c * out1);
}

float geom_gf_itof_nonzero(int64_t i) {
  if (i == 0) return gf_from_bits(0x2d2febffu);
  return geom_gf_to_float(i);
}

float geom_gf_rsqrt_plain(float x) {
  float s = sqrtf(x);
  return 1.0f / s;
}

float geom_gf_rsqrt_or_zero(float x) {
  float s = sqrtf(gf_from_bits(gf_bits(x) & 0x7fffffffu));
  if (s == 0.0f) return 0.0f;
  return 1.0f / s;
}
