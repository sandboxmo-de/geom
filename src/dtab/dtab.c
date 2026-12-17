/* ln, sin and powers of two from tables. See geom/dtab/dtab.h.
 *
 * Each function checks its domain, then either reads the generated table or, built with
 * GEOM_DTAB_LIBM, forms the argument in double and calls the C library. The two paths form
 * the same argument the generator used (scripts/gen_dtab_tables.py, the ARG table). */
#include "geom/dtab/dtab.h"

#include <math.h>
#include <stddef.h>

#include "dtab_tables.h"

#ifndef GEOM_DTAB_LIBM
#define GEOM_DTAB_LIBM 0
#endif

#if GEOM_DTAB_LIBM
/* Clang rewrites pow(2.0, t) as exp2(t), and the C library's two functions can round
 * differently. Calling through a volatile pointer keeps it a call to pow. */
static double dtab_pow2(double t) {
  double (*volatile fn)(double, double) = pow;
  return fn(2.0, t);
}
#define DTAB_LN(table, i, arg) log(arg)
#define DTAB_SIN(table, i, arg) sin(arg)
#define DTAB_POW2(table, i, arg) dtab_pow2(arg)
#else
#define DTAB_LN(table, i, arg) (table)[i]
#define DTAB_SIN(table, i, arg) (table)[i]
#define DTAB_POW2(table, i, arg) (table)[i]
#endif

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
  return DTAB_POW2(dtab_arp, k, (double)-k / 12.0);
}

double geom_dtab_penv(int pe) {
  if (pe < GEOM_DTAB_PENV_FIRST || pe > GEOM_DTAB_PENV_LAST) return NAN;
  return DTAB_POW2(dtab_penv, pe - GEOM_DTAB_PENV_FIRST, (double)-(pe - 1024) / 768.0);
}

double geom_dtab_res_c1(int r) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return NAN;
  return DTAB_POW2(dtab_res_c1, r, (double)r * GEOM_DTAB_RES_C1);
}

double geom_dtab_res_c(int r) {
  if (r < 0 || r > GEOM_DTAB_RES_LAST) return NAN;
  return DTAB_POW2(dtab_res_c, r, (double)-r * GEOM_DTAB_RES_C);
}

double geom_dtab_cut_c2(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_c2, x, (double)x * GEOM_DTAB_CUT_C2);
}

double geom_dtab_cut_c3(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_c3, x, (double)x * GEOM_DTAB_CUT_C3);
}

double geom_dtab_cut_24(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_24, x, (double)-x / 24.0);
}

double geom_dtab_cut_120(int x) {
  if (x < 0 || x > GEOM_DTAB_CUT_LAST) return NAN;
  return DTAB_POW2(dtab_cut_120, x, (double)-x / 120.0);
}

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

const GeomDtabTable* geom_dtab_table(int id) {
  if (id < 0 || id >= GEOM_DTAB_TABLE_COUNT) return NULL;
  return &dtab_tables[id];
}

int geom_dtab_libm(void) { return GEOM_DTAB_LIBM; }
