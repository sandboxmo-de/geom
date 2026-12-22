/* f64's log, sin and exp2 against every entry of dtab's tables, to the bit. The tables hold
 * correctly rounded values, worked out separately in integer arithmetic. exp2 is correctly rounded
 * for every argument, so it has to match; log and sin aren't, but do on these. The extended tables
 * are included when they're built. */
#include <stdio.h>
#include <string.h>

#include "geom/dtab/dtab.h"
#include "geom/f64/f64.h"

/* the function's value for input i of a table, with the argument geom/dtab/dtab.h gives */
static double f64_value(int id, int i) {
  switch (id) {
    case GEOM_DTAB_TABLE_LN: return geom_f64_log((double)i);
    case GEOM_DTAB_TABLE_SIN: return geom_f64_sin((double)i * GEOM_DTAB_SIN_K);
    case GEOM_DTAB_TABLE_ARP: return geom_f64_exp2((double)-i / 12.0);
    case GEOM_DTAB_TABLE_PENV:
    case GEOM_DTAB_TABLE_PENV_LO:
    case GEOM_DTAB_TABLE_PENV_HI: return geom_f64_exp2((double)-(i - 1024) / 768.0);
    case GEOM_DTAB_TABLE_RES_C1: return geom_f64_exp2((double)i * GEOM_DTAB_RES_C1);
    case GEOM_DTAB_TABLE_RES_C: return geom_f64_exp2((double)-i * GEOM_DTAB_RES_C);
    case GEOM_DTAB_TABLE_CUT_C2:
    case GEOM_DTAB_TABLE_CUT_C2_EXT: return geom_f64_exp2((double)i * GEOM_DTAB_CUT_C2);
    case GEOM_DTAB_TABLE_CUT_C3:
    case GEOM_DTAB_TABLE_CUT_C3_EXT: return geom_f64_exp2((double)i * GEOM_DTAB_CUT_C3);
    case GEOM_DTAB_TABLE_CUT_24:
    case GEOM_DTAB_TABLE_CUT_24_EXT: return geom_f64_exp2((double)-i / 24.0);
    default: return geom_f64_exp2((double)-i / 120.0);
  }
}

int main(void) {
  int entries = 0, bad = 0;
  for (int id = 0; id < GEOM_DTAB_TABLE_ALL; id++) {
    const GeomDtabTable* t = geom_dtab_table(id);
    if (!t) continue;
    int off = 0;
    for (int k = 0; k < t->count; k++) {
      double got = f64_value(id, t->first + k);
      if (memcmp(&got, &t->values[k], sizeof got) != 0 && off++ < 3)
        printf("%s(%d): f64 gives %.17g, the table has %.17g\n", t->name, t->first + k, got, t->values[k]);
    }
    if (off) printf("%s: %d of %d differ\n", t->name, off, t->count);
    entries += t->count;
    bad += off;
  }
  printf("test_f64_dtab: %d entries, %d different\n", entries, bad);
  return bad ? 1 : 0;
}
