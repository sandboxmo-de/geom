/* The dtab module: each table's sha256 against its pin, every entry against the generator's
 * bit patterns, the functions against the tables (or, built with GEOM_DTAB_LIBM, against the C
 * library), and NaN outside every domain.
 *
 *   test_dtab [-v]
 *
 * With the libm option it lists where the C library differs from the tables; -v lists every
 * difference rather than the first few of each function. Those differences aren't failures. */
#include <limits.h>
#include <stdint.h>

#include "../check.h"
#include "dtab_expected.h"
#include "geom/dtab/dtab.h"
#include "sha256.h"

static uint64_t bits_of(double d) {
  uint64_t u;
  memcpy(&u, &d, sizeof u);
  return u;
}

typedef double (*DtabFn)(int);

typedef struct Case {
  int id;
  DtabFn fn;
  const uint64_t* expected;
  int count;
} Case;

#define CASE(id, name) \
  { id, geom_dtab_##name, dtab_expected_##name, (int)(sizeof dtab_expected_##name / sizeof dtab_expected_##name[0]) }

static const Case cases[GEOM_DTAB_TABLE_COUNT] = {
    CASE(GEOM_DTAB_TABLE_LN, ln),         CASE(GEOM_DTAB_TABLE_SIN, sin),
    CASE(GEOM_DTAB_TABLE_ARP, arp),       CASE(GEOM_DTAB_TABLE_PENV, penv),
    CASE(GEOM_DTAB_TABLE_RES_C1, res_c1), CASE(GEOM_DTAB_TABLE_RES_C, res_c),
    CASE(GEOM_DTAB_TABLE_CUT_C2, cut_c2), CASE(GEOM_DTAB_TABLE_CUT_C3, cut_c3),
    CASE(GEOM_DTAB_TABLE_CUT_24, cut_24), CASE(GEOM_DTAB_TABLE_CUT_120, cut_120),
};

/* The argument of 2^t for input i of a power-of-two table, formed as the header says. */
static double pow2_arg(int id, int i) {
  switch (id) {
    case GEOM_DTAB_TABLE_ARP: return (double)-i / 12.0;
    case GEOM_DTAB_TABLE_PENV: return (double)-(i - 1024) / 768.0;
    case GEOM_DTAB_TABLE_RES_C1: return (double)i * GEOM_DTAB_RES_C1;
    case GEOM_DTAB_TABLE_RES_C: return (double)-i * GEOM_DTAB_RES_C;
    case GEOM_DTAB_TABLE_CUT_C2: return (double)i * GEOM_DTAB_CUT_C2;
    case GEOM_DTAB_TABLE_CUT_C3: return (double)i * GEOM_DTAB_CUT_C3;
    case GEOM_DTAB_TABLE_CUT_24: return (double)-i / 24.0;
    default: return (double)-i / 120.0;
  }
}

/* What the C library gives for input i of table id. pow goes through a volatile pointer, as in
 * src/dtab/dtab.c, so the compiler can't turn it into exp2. */
static double libm_value(int id, int i) {
  double (*volatile pow_fn)(double, double) = pow;
  if (id == GEOM_DTAB_TABLE_LN) return log((double)i);
  if (id == GEOM_DTAB_TABLE_SIN) return sin((double)i * GEOM_DTAB_SIN_K);
  return pow_fn(2.0, pow2_arg(id, i));
}

static void check_constants(void) {
  CHECK(bits_of(GEOM_DTAB_SIN_K) == DTAB_EXPECTED_SIN_K);
  CHECK(bits_of(GEOM_DTAB_RES_C1) == DTAB_EXPECTED_RES_C1);
  CHECK(bits_of(GEOM_DTAB_RES_C) == DTAB_EXPECTED_RES_C);
  CHECK(bits_of(GEOM_DTAB_CUT_C2) == DTAB_EXPECTED_CUT_C2);
  CHECK(bits_of(GEOM_DTAB_CUT_C3) == DTAB_EXPECTED_CUT_C3);
  /* the float constants are floats */
  CHECK((double)(float)GEOM_DTAB_RES_C1 == GEOM_DTAB_RES_C1);
  CHECK((double)(float)GEOM_DTAB_CUT_C2 == GEOM_DTAB_CUT_C2);
  CHECK((double)(float)GEOM_DTAB_CUT_C3 == GEOM_DTAB_CUT_C3);
}

static void check_sha256_itself(void) {
  Sha256 s;
  char hex[65];
  sha256_init(&s);
  sha256_update(&s, "abc", 3);
  sha256_hex(&s, hex);
  CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
}

static void check_table(const Case* c, int verbose) {
  const GeomDtabTable* t = geom_dtab_table(c->id);
  CHECK(t != NULL);
  if (!t) return;
  CHECK(t->count == c->count);
  int n = t->count < c->count ? t->count : c->count;

  /* the pin, over little-endian doubles */
  Sha256 s;
  char hex[65];
  sha256_init(&s);
  for (int i = 0; i < t->count; i++) {
    uint64_t u = bits_of(t->values[i]);
    unsigned char le[8];
    for (int b = 0; b < 8; b++) le[b] = (unsigned char)(u >> (8 * b));
    sha256_update(&s, le, 8);
  }
  sha256_hex(&s, hex);
  if (strcmp(hex, t->sha256) != 0) {
    printf("%s: sha256 %s, pinned %s\n", t->name, hex, t->sha256);
    check_failures++;
  }

  /* every entry against the generator */
  int wrong = 0;
  for (int i = 0; i < n; i++) wrong += bits_of(t->values[i]) != c->expected[i];
  if (wrong) {
    printf("%s: %d entries differ from the generator's\n", t->name, wrong);
    check_failures++;
  }

  /* the function, in domain */
  int differ = 0;
  for (int i = 0; i < n; i++) {
    int input = t->first + i;
    double got = c->fn(input);
    if (geom_dtab_libm()) {
      double lib = libm_value(c->id, input);
      CHECK(bits_of(got) == bits_of(lib));
      if (bits_of(got) != bits_of(t->values[i])) {
        if (verbose || differ < 4)
          printf("  libm %-7s at %5d: %.17g, table %.17g\n", t->name, input, got, t->values[i]);
        differ++;
      }
    } else if (bits_of(got) != bits_of(t->values[i])) {
      printf("%s(%d) = %.17g, table %.17g\n", t->name, input, got, t->values[i]);
      check_failures++;
    }
  }
  if (geom_dtab_libm()) {
    printf("libm %-7s %4d of %4d differ from the table\n", t->name, differ, n);
    if (c->id != GEOM_DTAB_TABLE_LN && c->id != GEOM_DTAB_TABLE_SIN) {
      /* exp2, which a compiler may call in place of pow(2, t), for comparison */
      double (*volatile exp2_fn)(double) = exp2;
      int e = 0;
      for (int i = 0; i < n; i++) {
        double v = exp2_fn(pow2_arg(c->id, t->first + i));
        if (bits_of(v) != bits_of(t->values[i])) {
          if (verbose || e < 4) printf("  exp2 %-7s at %5d: %.17g, table %.17g\n", t->name, t->first + i, v, t->values[i]);
          e++;
        }
      }
      printf("exp2 %-7s %4d of %4d differ from the table\n", t->name, e, n);
    }
  }

  /* out of domain */
  const int outside[] = {INT_MIN, -1000000, t->first - 1, t->first + t->count, 1000000, INT_MAX};
  for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
    double v = c->fn(outside[i]);
    if (!isnan(v)) {
      printf("%s(%d) = %.17g, expected NaN\n", t->name, outside[i], v);
      check_failures++;
    }
  }
}

int main(int argc, char** argv) {
  int verbose = argc > 1 && strcmp(argv[1], "-v") == 0;
  check_sha256_itself();
  check_constants();
#ifdef GEOM_DTAB_LIBM
  CHECK(geom_dtab_libm() == 1);
#else
  CHECK(geom_dtab_libm() == 0);
#endif
  CHECK(geom_dtab_table(-1) == NULL);
  CHECK(geom_dtab_table(GEOM_DTAB_TABLE_COUNT) == NULL);
  int total = 0;
  for (int id = 0; id < GEOM_DTAB_TABLE_COUNT; id++) {
    check_table(&cases[id], verbose);
    const GeomDtabTable* t = geom_dtab_table(id);
    if (t) total += t->count;
  }
  CHECK(total == 3028);
  /* a few values with a known exact result */
  CHECK(geom_dtab_ln(1) == 0.0);
  CHECK(geom_dtab_sin(0) == 0.0);
  CHECK(geom_dtab_arp(0) == 1.0 && geom_dtab_arp(12) == 0.5);
  CHECK(geom_dtab_penv(1024) == 1.0 && geom_dtab_penv(256) == 2.0 && geom_dtab_penv(1792) == 0.5);
  CHECK(geom_dtab_cut_24(48) == 0.25 && geom_dtab_cut_120(120) == 0.5);
  return check_done("test_dtab");
}
