/* Shared by the f64 module's sources; not installed.
 *
 * Double-double arithmetic: a value is carried as h + l, two doubles, with l below about an ulp
 * of h. The sums are Dekker's and Knuth's (Dekker, "A floating-point technique for extending the
 * available precision", 1971; Knuth, TAOCP volume 2, section 4.2.2) and the product is Dekker's
 * with Veltkamp's splitting. All of them depend on each operation being rounded once, to double,
 * in the order written, which the checks below are about. */
#ifndef GEOM_F64_INTERNAL_H
#define GEOM_F64_INTERNAL_H

#include <float.h>
#include <stdint.h>
#include <string.h>

#include "geom/f64/f64.h"

#if defined(__FAST_MATH__) || defined(_M_FP_FAST) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error "geom's f64 module can't be built with -ffast-math or /fp:fast; drop the flag or set GEOM_F64=OFF"
#endif
#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 2
#error "geom's f64 module needs doubles evaluated as doubles, not on the x87 stack (on 32-bit x86, -msse2 -mfpmath=sse)"
#endif

/* No fused multiply-adds, even in a build that lost geom's flags. GCC only fuses by default in
 * its GNU modes, where __STRICT_ANSI__ isn't defined, and doesn't know the standard pragma. */
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(__GNUC__)
#if !defined(__STRICT_ANSI__)
#pragma GCC optimize("fp-contract=off")
#endif
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#endif

typedef struct F64dd {
  double h, l;
} F64dd;

static inline uint64_t f64_bits(double x) {
  uint64_t u;
  memcpy(&u, &x, sizeof u);
  return u;
}

static inline double f64_from_bits(uint64_t u) {
  double x;
  memcpy(&x, &u, sizeof x);
  return x;
}

static inline double f64_nan(void) { return f64_from_bits(GEOM_F64_NAN_BITS); }

static inline double f64_inf(void) { return f64_from_bits(0x7FF0000000000000ull); }

static inline double f64_abs(double x) { return f64_from_bits(f64_bits(x) & 0x7FFFFFFFFFFFFFFFull); }

static inline int f64_sign(double x) { return (int)(f64_bits(x) >> 63); }

/* a with its sign flipped when neg is 1 */
static inline double f64_neg_if(double a, int neg) { return f64_from_bits(f64_bits(a) ^ ((uint64_t)neg << 63)); }

/* 2^k for -1022 <= k <= 1023 */
static inline double f64_pow2(int k) { return f64_from_bits((uint64_t)(k + 1023) << 52); }

/* The nearest integer, ties to even, for |x| < 2^51. */
static inline double f64_nearest(double x) {
  const double big = 6755399441055744.0; /* 1.5 * 2^52, where a double's ulp is 1 */
  return (x + big) - big;
}

/* a + b as h + l exactly, for |a| >= |b| or a == 0 */
static inline F64dd f64_sum_ordered(double a, double b) {
  F64dd r;
  r.h = a + b;
  r.l = b - (r.h - a);
  return r;
}

/* a + b as h + l exactly, in any order */
static inline F64dd f64_sum(double a, double b) {
  F64dd r;
  r.h = a + b;
  double bb = r.h - a;
  r.l = (a - (r.h - bb)) + (b - bb);
  return r;
}

/* a * b as h + l exactly, for |a|, |b| < 2^996 and a product that's 0 or in [2^-960, 2^1021] */
static inline F64dd f64_mul(double a, double b) {
  const double split = 134217729.0; /* 2^27 + 1 */
  F64dd r;
  double t = split * a, ah = t - (t - a), al = a - ah;
  t = split * b;
  double bh = t - (t - b), bl = b - bh;
  r.h = a * b;
  r.l = al * bl - (((r.h - ah * bh) - al * bh) - ah * bl);
  return r;
}

/* The last step of every function: h + l rounded to a double. scripts/f64_search.c builds the
 * sources with GEOM_F64_PROBE to see the two parts before they're rounded. */
#ifdef GEOM_F64_PROBE
extern F64dd geom_f64_probe;
static inline double f64_round(double h, double l) {
  geom_f64_probe.h = h;
  geom_f64_probe.l = l;
  return h + l;
}
#else
static inline double f64_round(double h, double l) { return h + l; }
#endif

#endif
