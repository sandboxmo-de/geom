/* geom/dtab/dtab.h: double-precision ln, sin and powers of two over fixed integer domains,
 * from generated tables.
 *
 * The module is built only when geom is configured with -DGEOM_DTAB=ON. Linking geom then
 * defines GEOM_DTAB=1 for the code that links it.
 *
 * Each function takes a small integer, forms the double argument from it the way libtabby's
 * player spec (section 10) gives it, and returns the correctly rounded result of ln, sin or 2^t
 * of that double. The values come from tables that scripts/gen_dtab_tables.py works out in
 * integer arithmetic, so every platform returns the same bits, whatever its libm does. The
 * domains and constants are the ones a module player's mixer and filter need:
 *
 *   geom_dtab_ln(n)        ln n                          n  1..67
 *   geom_dtab_sin(i)       sin(i * K)                    i  0..127
 *   geom_dtab_arp(k)       2^(-k / 12)                   k  0..15
 *   geom_dtab_penv(pe)     2^(-(pe - 1024) / 768)        pe 0..2048
 *   geom_dtab_res_c1(r)    2^(r * C1)                    r  0..127
 *   geom_dtab_res_c(r)     2^(-r * C)                    r  0..127
 *   geom_dtab_cut_c2(x)    2^(x * C2)                    x  0..127
 *   geom_dtab_cut_c3(x)    2^(x * C3)                    x  0..127
 *   geom_dtab_cut_24(x)    2^(-x / 24)                   x  0..127
 *   geom_dtab_cut_120(x)   2^(-x / 120)                  x  0..127
 *
 * The argument is formed in double arithmetic exactly as written: the integer converted to
 * double, then one multiply or divide by the constant (for the pitch envelope, the integer
 * -(pe - 1024) first). K, C1, C, C2 and C3 are below; C1, C2 and C3 are floats widened to
 * double.
 *
 * Out of domain: an integer outside its function's domain gives a quiet NaN. That holds with
 * the libm option too.
 *
 * The libm option. With -DGEOM_DTAB_LIBM=ON as well, the ten functions form the same argument
 * and return the C library's log, sin or pow(2, t) of it instead of the table entry. That's for
 * comparing a platform's libm with the tables; its results are only as portable as that libm.
 * The tables themselves, geom_dtab_table() and the pins don't change.
 *
 * The domains here are the core ones, about 24 KB of tables, which cover every input an IT or
 * XM song can reach. A later option, GEOM_DTAB_EXTENDED, is meant to add the wider inputs of the
 * pitch envelope and the cutoff as tables of their own, with their own ids and pins. It would
 * widen what geom_dtab_penv and the four cutoff functions accept without changing any value in
 * the core domains.
 *
 * Nothing allocates and there's no state; the tables are constant data. */
#ifndef GEOM_DTAB_DTAB_H
#define GEOM_DTAB_DTAB_H

#include "geom/dtab/sha256.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The domains, first and last input of each. */
#define GEOM_DTAB_LN_FIRST 1
#define GEOM_DTAB_LN_LAST 67
#define GEOM_DTAB_SIN_LAST 127
#define GEOM_DTAB_ARP_LAST 15
#define GEOM_DTAB_PENV_FIRST 0
#define GEOM_DTAB_PENV_LAST 2048
#define GEOM_DTAB_RES_LAST 127
#define GEOM_DTAB_CUT_LAST 127

/* The constants in the arguments. Each literal converts to exactly the double the tables were
 * generated for; the ones marked float are float values, so (float) of them loses nothing. */
#define GEOM_DTAB_SIN_K 0.024736950028266088
#define GEOM_DTAB_RES_C1 (-0.031143074855208397) /* float */
#define GEOM_DTAB_RES_C 0.031143076087580063
#define GEOM_DTAB_CUT_C2 (-0.0416666679084301)   /* float */
#define GEOM_DTAB_CUT_C3 (-0.05000000074505806)  /* float */

/* ln n, for n in 1..67. ln 1 is exactly 0. */
double geom_dtab_ln(int n);

/* sin(i * GEOM_DTAB_SIN_K), for i in 0..127. sin 0 is exactly 0. */
double geom_dtab_sin(int i);

/* 2^(-k / 12.0), for k in 0..15. k = 0 and 12 give exactly 1 and 0.5. */
double geom_dtab_arp(int k);

/* 2^(-(pe - 1024) / 768.0), for pe in 0..2048. Multiples of 768 away from 1024 are exact. */
double geom_dtab_penv(int pe);

/* 2^(r * GEOM_DTAB_RES_C1), for r in 0..127. */
double geom_dtab_res_c1(int r);

/* 2^(-r * GEOM_DTAB_RES_C), for r in 0..127. */
double geom_dtab_res_c(int r);

/* 2^(x * GEOM_DTAB_CUT_C2), for x in 0..127. */
double geom_dtab_cut_c2(int x);

/* 2^(x * GEOM_DTAB_CUT_C3), for x in 0..127. */
double geom_dtab_cut_c3(int x);

/* 2^(-x / 24.0), for x in 0..127. */
double geom_dtab_cut_24(int x);

/* 2^(-x / 120.0), for x in 0..127. */
double geom_dtab_cut_120(int x);

/* Table ids for geom_dtab_table, in the order the tables are pinned and digested. */
enum {
  GEOM_DTAB_TABLE_LN,
  GEOM_DTAB_TABLE_SIN,
  GEOM_DTAB_TABLE_ARP,
  GEOM_DTAB_TABLE_PENV,
  GEOM_DTAB_TABLE_RES_C1,
  GEOM_DTAB_TABLE_RES_C,
  GEOM_DTAB_TABLE_CUT_C2,
  GEOM_DTAB_TABLE_CUT_C3,
  GEOM_DTAB_TABLE_CUT_24,
  GEOM_DTAB_TABLE_CUT_120,
  GEOM_DTAB_TABLE_COUNT
};

/* One table: entry i is the result for input first + i. sha256 is the table's pin from
 * geom/dtab/sha256.h, over the entries as little-endian doubles. */
typedef struct GeomDtabTable {
  const char* name; /* "ln", "sin", "arp", "penv", "res_c1", ... as in the function names */
  int first;
  int count;
  const double* values;
  const char* sha256;
} GeomDtabTable;

/* The table with the given GEOM_DTAB_TABLE_* id, or NULL for any other id. The same constant
 * data with or without the libm option. */
const GeomDtabTable* geom_dtab_table(int id);

/* 1 when the library was built with GEOM_DTAB_LIBM, so the functions call the C library, and
 * 0 when they read the tables. */
int geom_dtab_libm(void);

#ifdef __cplusplus
}
#endif

#endif
