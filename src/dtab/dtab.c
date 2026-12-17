/* ln, sin and powers of two from tables. See geom/dtab/dtab.h.
 *
 * Each function checks its domain, then either reads the generated table or, built with
 * GEOM_DTAB_LIBM, forms the argument in double and calls the C library. The two paths form
 * the same argument the generator used (scripts/gen_dtab_tables.py, the ARG table). The
 * _or_libm functions read the core table, then the extended one when it's built, and call the
 * C library (exp2 for the powers of two) for the rest of what the player can form. */
#include "geom/dtab/dtab.h"

#include <math.h>
#include <stddef.h>

#include "dtab_tables.h"

#ifndef GEOM_DTAB_LIBM
#define GEOM_DTAB_LIBM 0
#endif
#ifndef GEOM_DTAB_EXTENDED
#define GEOM_DTAB_EXTENDED 0
#endif

#if GEOM_DTAB_EXTENDED
#include "dtab_tables_ext.h"
#endif

/* Clang rewrites pow(2.0, t) as exp2(t), and the C library's two functions can round
 * differently. Calling through a volatile pointer keeps it a call to pow. The libm option
 * calls pow; the _or_libm functions call exp2, as the player's reference build did, through
 * the same kind of pointer so that the call is the one written. */
#if GEOM_DTAB_LIBM
static double dtab_pow2(double t) {
  double (*volatile fn)(double, double) = pow;
  return fn(2.0, t);
}
#endif

static double dtab_exp2(double t) {
  double (*volatile fn)(double) = exp2;
  return fn(t);
}

#if GEOM_DTAB_LIBM
#define DTAB_LN(table, i, arg) log(arg)
#define DTAB_SIN(table, i, arg) sin(arg)
#define DTAB_POW2(table, i, arg) dtab_pow2(arg)
#else
#define DTAB_LN(table, i, arg) (table)[i]
#define DTAB_SIN(table, i, arg) (table)[i]
#define DTAB_POW2(table, i, arg) (table)[i]
#endif

/* The arguments, as the header gives them. The arpeggio's and the resonance's are only needed
 * to call the C library, which happens only with the libm option, since their domains are
 * all core. */
#if GEOM_DTAB_LIBM
static double arg_arp(int k) { return (double)-k / 12.0; }
static double arg_res_c1(int r) { return (double)r * GEOM_DTAB_RES_C1; }
static double arg_res_c(int r) { return (double)-r * GEOM_DTAB_RES_C; }
#endif
static double arg_penv(int pe) { return (double)-(pe - 1024) / 768.0; }
static double arg_cut_c2(int x) { return (double)x * GEOM_DTAB_CUT_C2; }
static double arg_cut_c3(int x) { return (double)x * GEOM_DTAB_CUT_C3; }
static double arg_cut_24(int x) { return (double)-x / 24.0; }
static double arg_cut_120(int x) { return (double)-x / 120.0; }

double geom_dtab_ln(int n) {
  if (n < GEOM_DTAB_LN_FIRST || n > GEOM_DTAB_LN_LAST) return NAN;
  return DTAB_LN(dtab_ln, n - GEOM_DTAB_LN_FIRST, (double)n);
}

double geom_dtab_sin(int i) {
  if (i < 0 || i > GEOM_DTAB_SIN_LAST) return NAN;
  return DTAB_SIN(dtab_sin, i, (double)i * GEOM_DTAB_SIN_K);
}

double geom_dtab_arp(int k) {
  if (k < 0 || k > GEOM_DTAB_ARP_LAST) return NAN;
  return DTAB_POW2(dtab_arp, k, arg_arp(k));
}

double geom_dtab_penv(int pe) {
  if (pe < GEOM_DTAB_PENV_FIRST || pe > GEOM_DTAB_PENV_LAST) return NAN;
  return DTAB_POW2(dtab_penv, pe - GEOM_DTAB_PENV_FIRST, arg_penv(pe));
}

double geom_dtab_res_c1(int r) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return NAN;
  return DTAB_POW2(dtab_res_c1, r, arg_res_c1(r));
}

double geom_dtab_res_c(int r) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return NAN;
  return DTAB_POW2(dtab_res_c, r, arg_res_c(r));
}

double geom_dtab_cut_c2(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_c2, x, arg_cut_c2(x));
}

double geom_dtab_cut_c3(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_c3, x, arg_cut_c3(x));
}

double geom_dtab_cut_24(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_24, x, arg_cut_24(x));
}

double geom_dtab_cut_120(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_120, x, arg_cut_120(x));
}

/* ---- the table-or-libm rule ------------------------------------------------------------- */

static double dtab_give(double v, int source, int* from) {
  if (from) *from = source;
  return v;
}

static double dtab_none(int* from) { return dtab_give(NAN, GEOM_DTAB_FROM_NONE, from); }

/* Without the libm option, the core table's value; with it, the C library's. */
#if GEOM_DTAB_LIBM
#define DTAB_CORE(value, libm_value) dtab_give(libm_value, GEOM_DTAB_FROM_LIBM, from)
#else
#define DTAB_CORE(value, libm_value) dtab_give(value, GEOM_DTAB_FROM_CORE, from)
#endif

double geom_dtab_ln_or_libm(int n, int* from) {
  if (n < GEOM_DTAB_LN_FIRST || n > GEOM_DTAB_LN_LAST) return dtab_none(from);
  return DTAB_CORE(dtab_ln[n - GEOM_DTAB_LN_FIRST], log((double)n));
}

double geom_dtab_sin_or_libm(int i, int* from) {
  if (i < 0 || i > GEOM_DTAB_SIN_LAST) return dtab_none(from);
  return DTAB_CORE(dtab_sin[i], sin((double)i * GEOM_DTAB_SIN_K));
}

double geom_dtab_arp_or_libm(int k, int* from) {
  if (k < 0 || k > GEOM_DTAB_ARP_LAST) return dtab_none(from);
  return DTAB_CORE(dtab_arp[k], dtab_exp2(arg_arp(k)));
}

double geom_dtab_res_c1_or_libm(int r, int* from) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return dtab_none(from);
  return DTAB_CORE(dtab_res_c1[r], dtab_exp2(arg_res_c1(r)));
}

double geom_dtab_res_c_or_libm(int r, int* from) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return dtab_none(from);
  return DTAB_CORE(dtab_res_c[r], dtab_exp2(arg_res_c(r)));
}

double geom_dtab_penv_or_libm(int pe, int* from) {
  if (pe < GEOM_DTAB_PENV_MIN || pe > GEOM_DTAB_PENV_MAX) return dtab_none(from);
#if !GEOM_DTAB_LIBM
  if (pe >= GEOM_DTAB_PENV_FIRST && pe <= GEOM_DTAB_PENV_LAST)
    return dtab_give(dtab_penv[pe - GEOM_DTAB_PENV_FIRST], GEOM_DTAB_FROM_CORE, from);
#if GEOM_DTAB_EXTENDED
  if (pe >= GEOM_DTAB_PENV_LO_FIRST && pe <= GEOM_DTAB_PENV_LO_LAST)
    return dtab_give(dtab_penv_lo[pe - GEOM_DTAB_PENV_LO_FIRST], GEOM_DTAB_FROM_EXTENDED, from);
  if (pe >= GEOM_DTAB_PENV_HI_FIRST && pe <= GEOM_DTAB_PENV_HI_LAST)
    return dtab_give(dtab_penv_hi[pe - GEOM_DTAB_PENV_HI_FIRST], GEOM_DTAB_FROM_EXTENDED, from);
#endif
#endif
  return dtab_give(dtab_exp2(arg_penv(pe)), GEOM_DTAB_FROM_LIBM, from);
}

/* The four cutoff forms share their domains, so one function does them all. ext is NULL when
 * the extended tables aren't built. */
static double dtab_cut(int x, const double* core, const double* ext, double (*arg)(int), int* from) {
  if (x < 0 || x > GEOM_DTAB_CUT_MAX) return dtab_none(from);
#if !GEOM_DTAB_LIBM
  if (x <= GEOM_DTAB_CUT_LAST) return dtab_give(core[x], GEOM_DTAB_FROM_CORE, from);
  if (ext && x >= GEOM_DTAB_CUT_EXT_FIRST && x <= GEOM_DTAB_CUT_EXT_LAST)
    return dtab_give(ext[x - GEOM_DTAB_CUT_EXT_FIRST], GEOM_DTAB_FROM_EXTENDED, from);
#else
  (void)core;
  (void)ext;
#endif
  return dtab_give(dtab_exp2(arg(x)), GEOM_DTAB_FROM_LIBM, from);
}

#if GEOM_DTAB_EXTENDED
#define DTAB_EXT(name) dtab_##name##_ext
#else
#define DTAB_EXT(name) NULL
#endif

double geom_dtab_cut_c2_or_libm(int x, int* from) {
  return dtab_cut(x, dtab_cut_c2, DTAB_EXT(cut_c2), arg_cut_c2, from);
}

double geom_dtab_cut_c3_or_libm(int x, int* from) {
  return dtab_cut(x, dtab_cut_c3, DTAB_EXT(cut_c3), arg_cut_c3, from);
}

double geom_dtab_cut_24_or_libm(int x, int* from) {
  return dtab_cut(x, dtab_cut_24, DTAB_EXT(cut_24), arg_cut_24, from);
}

double geom_dtab_cut_120_or_libm(int x, int* from) {
  return dtab_cut(x, dtab_cut_120, DTAB_EXT(cut_120), arg_cut_120, from);
}

/* ---- the tables ------------------------------------------------------------------------- */

#define DTAB_ENTRY(name, first, id) \
  { #name, first, (int)(sizeof dtab_##name / sizeof dtab_##name[0]), dtab_##name, GEOM_DTAB_SHA256_##id }

static const GeomDtabTable dtab_tables[GEOM_DTAB_TABLE_COUNT] = {
    DTAB_ENTRY(ln, GEOM_DTAB_LN_FIRST, LN),
    DTAB_ENTRY(sin, 0, SIN),
    DTAB_ENTRY(arp, 0, ARP),
    DTAB_ENTRY(penv, GEOM_DTAB_PENV_FIRST, PENV),
    DTAB_ENTRY(res_c1, 0, RES_C1),
    DTAB_ENTRY(res_c, 0, RES_C),
    DTAB_ENTRY(cut_c2, 0, CUT_C2),
    DTAB_ENTRY(cut_c3, 0, CUT_C3),
    DTAB_ENTRY(cut_24, 0, CUT_24),
    DTAB_ENTRY(cut_120, 0, CUT_120),
};

#if GEOM_DTAB_EXTENDED
static const GeomDtabTable dtab_ext_tables[GEOM_DTAB_TABLE_ALL - GEOM_DTAB_TABLE_COUNT] = {
    DTAB_ENTRY(penv_lo, GEOM_DTAB_PENV_LO_FIRST, PENV_LO),
    DTAB_ENTRY(penv_hi, GEOM_DTAB_PENV_HI_FIRST, PENV_HI),
    DTAB_ENTRY(cut_c2_ext, GEOM_DTAB_CUT_EXT_FIRST, CUT_C2_EXT),
    DTAB_ENTRY(cut_c3_ext, GEOM_DTAB_CUT_EXT_FIRST, CUT_C3_EXT),
    DTAB_ENTRY(cut_24_ext, GEOM_DTAB_CUT_EXT_FIRST, CUT_24_EXT),
    DTAB_ENTRY(cut_120_ext, GEOM_DTAB_CUT_EXT_FIRST, CUT_120_EXT),
};
#endif

const GeomDtabTable* geom_dtab_table(int id) {
  if (id >= 0 && id < GEOM_DTAB_TABLE_COUNT) return &dtab_tables[id];
#if GEOM_DTAB_EXTENDED
  if (id >= GEOM_DTAB_TABLE_COUNT && id < GEOM_DTAB_TABLE_ALL) return &dtab_ext_tables[id - GEOM_DTAB_TABLE_COUNT];
#endif
  return NULL;
}

int geom_dtab_libm(void) { return GEOM_DTAB_LIBM; }

int geom_dtab_extended(void) { return GEOM_DTAB_EXTENDED; }
