/* The gamefloat vectors on the Wii. The vector files are read from the SD card, from
 * sd:/gfvec/a1 to a6 (scripts/run_wii.sh copies them there), all of them, not a subset.
 * stdout goes to OSREPORT, which Dolphin logs, and the program ends with exit(0) so a headless
 * Dolphin stops by itself.
 *
 * FPSCR[NI] is cleared first, as in test/wii/wii_main.c: with it set, denormal results flush
 * to zero and the vectors that cover subnormals stop matching. */
#include <fat.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crv1.h"
#include "gf_vectors.h"

int main(void) {
  const char* areas[] = {"a1", "a2", "a3", "a4", "a5", "a6"};
  unsigned long area_pass[6] = {0}, area_total[6] = {0};
  int failed = 0, i, a;
  SYS_STDIO_Report(true);
  setvbuf(stdout, NULL, _IOLBF, 0);
  __asm__ volatile("mtfsb0 29"); /* NI, non-IEEE mode */
  if (!fatInitDefault()) {
    printf("geom gamefloat wii: no SD card\n");
    exit(0);
  }
  u64 start = gettime();
  for (i = 0; i < gf_vec_count; i++) {
    const GfVecEntry* e = &gf_vec_table[i];
    char path[256];
    Crv1File f;
    uint32_t bad;
    snprintf(path, sizeof path, "sd:/gfvec/%s.bin", e->name);
    if (crv1_load(path, &f) != 0) {
      printf("geom gamefloat wii: can't read %s\n", path);
      failed = 1;
      continue;
    }
    bad = gf_vec_check(e->name, e->fn, f.schema, f.iw, f.ow, f.recs, f.n);
    if (bad) printf("geom gamefloat wii: %s %lu of %lu differ\n", e->name, (unsigned long)bad, (unsigned long)f.n);
    for (a = 0; a < 6; a++)
      if (!strncmp(e->name, areas[a], 2)) {
        area_pass[a] += f.n - bad;
        area_total[a] += f.n;
      }
    if (bad) failed = 1;
    crv1_free(&f);
  }
  for (a = 0; a < 6; a++)
    printf("geom gamefloat wii: area %s: %lu of %lu records match\n", areas[a], area_pass[a], area_total[a]);
  printf("geom gamefloat wii: %s after %lu ms\n", failed ? "FAILED" : "ok", (unsigned long)ticks_to_millisecs(gettime() - start));
  fflush(stdout);
  exit(0);
}
