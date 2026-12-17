/* geom/dtab/dtab.h: double-precision ln, sin and powers of two over fixed integer domains,
 * from generated tables.
 *
 * The module is built only when geom is configured with -DGEOM_DTAB=ON. Linking geom then
 * defines GEOM_DTAB=1 for the code that links it, and GEOM_DTAB_LIBM=1 and GEOM_DTAB_EXTENDED=1
 * when those options are on.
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
 * the libm option and with the extended tables too: these ten functions read only the core
 * tables.
 *
 * The libm option. With -DGEOM_DTAB_LIBM=ON as well, the ten functions form the same argument
 * and return the C library's log, sin or pow(2, t) of it instead of the table entry. That's for
 * comparing a platform's libm with the tables; its results are only as portable as that libm.
 * The tables themselves, geom_dtab_table() and the pins don't change.
 *
 * The core tables, about 24 KB, cover every input an IT or XM song can reach. MO3's raw
 * envelope nodes reach further: any 16-bit pe, and x up to 2047. With -DGEOM_DTAB_EXTENDED=ON
 * as well, six more tables (about 416 KB) cover the part of that the player needs: x
 * 128..2047 in all four cutoff forms, and pe -22783..-1 and 2049..24832, where the player's
 * truncated product with some 32-bit period depends on the value. Below pe -22783, 2^t is at
 * least 2^31, so every nonzero period saturates the product; above pe 24832, 2^t is below
 * 2^-31, so every period gives 0.
 *
 * Where a value came from. The _or_libm functions further down apply the player's rule: use a
 * table where one is built, otherwise the C library. Each takes any input the player can form
 * (n 1..67, i 0..127, k 0..15, pe -32768..32767, r 0..127, x 0..2047) and returns
 *   - the core table's entry, when the input is in a core domain;
 *   - otherwise the extended table's entry, when the input is in an extended table and geom
 *     was built with GEOM_DTAB_EXTENDED;
 *   - otherwise the C library's log, sin or exp2 of the same argument;
 * and a quiet NaN for an input the player can't form. They call exp2 for the powers of two,
 * because that's what the player's reference build called, while the ten functions above call
 * pow with the libm option. With GEOM_DTAB_LIBM every value comes from the C library. The
 * out-parameter says which of these happened, as a GEOM_DTAB_FROM_* value; it may be NULL.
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

/* The extended tables' domains (GEOM_DTAB_EXTENDED). */
#define GEOM_DTAB_PENV_LO_FIRST (-22783)
#define GEOM_DTAB_PENV_LO_LAST (-1)
#define GEOM_DTAB_PENV_HI_FIRST 2049
#define GEOM_DTAB_PENV_HI_LAST 24832
#define GEOM_DTAB_CUT_EXT_FIRST 128
#define GEOM_DTAB_CUT_EXT_LAST 2047

/* The inputs the player can form, for the _or_libm functions. The others' are their core
 * domains. */
#define GEOM_DTAB_PENV_MIN (-32768)
#define GEOM_DTAB_PENV_MAX 32767
#define GEOM_DTAB_CUT_MAX 2047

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

/* The same functions under the table-or-libm rule above. *from gets a GEOM_DTAB_FROM_* value
 * when from isn't NULL. */
double geom_dtab_ln_or_libm(int n, int* from);
double geom_dtab_sin_or_libm(int i, int* from);
double geom_dtab_arp_or_libm(int k, int* from);
double geom_dtab_penv_or_libm(int pe, int* from);
double geom_dtab_res_c1_or_libm(int r, int* from);
double geom_dtab_res_c_or_libm(int r, int* from);
double geom_dtab_cut_c2_or_libm(int x, int* from);
double geom_dtab_cut_c3_or_libm(int x, int* from);
double geom_dtab_cut_24_or_libm(int x, int* from);
double geom_dtab_cut_120_or_libm(int x, int* from);

/* Where an _or_libm function's value came from. */
enum {
  GEOM_DTAB_FROM_NONE,     /* the player can't form the input; the value is NaN */
  GEOM_DTAB_FROM_CORE,     /* a core table */
  GEOM_DTAB_FROM_EXTENDED, /* an extended table */
  GEOM_DTAB_FROM_LIBM      /* the C library */
};

/* Table ids for geom_dtab_table, in the order the tables are pinned and digested. The core
 * tables are 0 to GEOM_DTAB_TABLE_COUNT - 1; the extended ones follow, up to
 * GEOM_DTAB_TABLE_ALL - 1. */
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
  GEOM_DTAB_TABLE_COUNT,
  GEOM_DTAB_TABLE_PENV_LO = GEOM_DTAB_TABLE_COUNT,
  GEOM_DTAB_TABLE_PENV_HI,
  GEOM_DTAB_TABLE_CUT_C2_EXT,
  GEOM_DTAB_TABLE_CUT_C3_EXT,
  GEOM_DTAB_TABLE_CUT_24_EXT,
  GEOM_DTAB_TABLE_CUT_120_EXT,
  GEOM_DTAB_TABLE_ALL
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

/* The table with the given GEOM_DTAB_TABLE_* id, or NULL for any other id and for an extended
 * id when geom wasn't built with GEOM_DTAB_EXTENDED. The same constant data with or without
 * the libm option. */
const GeomDtabTable* geom_dtab_table(int id);

/* 1 when the library was built with GEOM_DTAB_LIBM, so the functions call the C library, and
 * 0 when they read the tables. */
int geom_dtab_libm(void);

/* 1 when the library was built with GEOM_DTAB_EXTENDED, and 0 when it wasn't. */
int geom_dtab_extended(void);

#ifdef __cplusplus
}
#endif

#endif
