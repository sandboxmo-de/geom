/* Helpers shared by the gamefloat sources. Not part of the public interface. */
#ifndef GEOM_GAMEFLOAT_INTERNAL_H
#define GEOM_GAMEFLOAT_INTERNAL_H

#include <math.h>
#include <string.h>

#include "geom/gamefloat/gamefloat.h"

static inline uint32_t gf_bits(float f) {
  uint32_t u;
  memcpy(&u, &f, sizeof u);
  return u;
}

static inline float gf_from_bits(uint32_t u) {
  float f;
  memcpy(&f, &u, sizeof f);
  return f;
}

static inline int gf_nan(float f) { return (gf_bits(f) & 0x7fffffffu) > 0x7f800000u; }

/* The quiet NaN an arm64 CPU makes when an operation on non-NaN operands has no answer
 * (0 * inf, inf - inf, sqrt of a negative). x86 makes 0xffc00000 instead, and the PowerPC and
 * most WebAssembly hosts the same as arm64. */
#define GF_DEFAULT_NAN_BITS 0x7fc00000u

/* r is the result of an operation whose inputs held no NaN (the caller says so with
 * inputs_ok). If r is a NaN anyway, the arithmetic made it, and its sign depends on the CPU;
 * give it the arm64 bits so that a later step reading the sign (checked_div does) answers the
 * same everywhere. With a NaN among the inputs the NaN comes from them, which every CPU here
 * treats alike, so r is left alone. */
static inline float gf_made_nan(float r, int inputs_ok) {
  return (inputs_ok && gf_nan(r)) ? gf_from_bits(GF_DEFAULT_NAN_BITS) : r;
}

static inline int gf_v4_ok(const GeomGfVec4* v) { return !(gf_nan(v->x) || gf_nan(v->y) || gf_nan(v->z) || gf_nan(v->w)); }
static inline int gf_v3_ok(const GeomGfVec4* v) { return !(gf_nan(v->x) || gf_nan(v->y) || gf_nan(v->z)); }

static inline void gf_v4_made_nan(GeomGfVec4* v, int inputs_ok) {
  v->x = gf_made_nan(v->x, inputs_ok);
  v->y = gf_made_nan(v->y, inputs_ok);
  v->z = gf_made_nan(v->z, inputs_ok);
  v->w = gf_made_nan(v->w, inputs_ok);
}

static inline int gf_m3_ok(const GeomGfMat4* m) { return gf_v3_ok(&m->row[0]) && gf_v3_ok(&m->row[1]) && gf_v3_ok(&m->row[2]); }

/* The composite functions below take ok: true when none of the public function's own inputs
 * was a NaN. Then every NaN inside was made by the arithmetic, and on arm64 every such NaN is
 * positive (nothing here flips a NaN's sign: negation is 0 - x). So where a NaN's sign would
 * decide a result, which only happens in checked_div, the operands get the arm64 bits first. */
static inline float gf_cdiv(float a, float b, int ok) {
  return geom_gf_checked_div(gf_made_nan(a, ok), gf_made_nan(b, ok));
}

float gf_v_normalize_len_ok(GeomGfVec4* v, float len, int ok);
void gf_v_normalize_copy_ok(GeomGfVec4* dst, const GeomGfVec4* src, float len, int ok);
void gf_q_from_matrix_ok(GeomGfQuat* out, const GeomGfMat4* m, int ok);
void gf_m_align_smooth_ok(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float rate, int64_t slow, float dt,
                          int long_way, int ok);
void gf_m_align_partial_linear_ok(GeomGfMat4* out, const GeomGfVec4* a, const GeomGfVec4* b, float t, int ok);
void gf_m_basis_fwd_up_flat_ok(GeomGfMat4* out, const GeomGfVec4* fwd, const GeomGfVec4* up, int ok);

#endif
