/* Runs every gamefloat vector file from a folder (../cleanroom-spec/vectors beside geom by default).
 *
 *   test_gf_vectors VECTORS_DIR [area ...]
 *
 * Prints one line per file and a total per area (a1 to a6), and fails if any record differs
 * or any file is missing. */
#include <stdio.h>
#include <string.h>

#include "crv1.h"
#include "gf_vectors.h"

int main(int argc, char** argv) {
  const char* dir = argc > 1 ? argv[1] : "vectors";
  const char* areas[] = {"a1", "a2", "a3", "a4", "a5", "a6"};
  unsigned long area_pass[6] = {0}, area_total[6] = {0};
  int failed = 0, i, a;
  for (i = 0; i < gf_vec_count; i++) {
    const GfVecEntry* e = &gf_vec_table[i];
    char path[1024];
    Crv1File f;
    uint32_t bad;
    int wanted = argc <= 2;
    for (a = 2; a < argc; a++)
      if (!strncmp(e->name, argv[a], strlen(argv[a]))) wanted = 1;
    if (!wanted) continue;
    snprintf(path, sizeof path, "%s/%s.bin", dir, e->name);
    if (crv1_load(path, &f) != 0) {
      printf("%s: can't read %s\n", e->name, path);
      failed = 1;
      continue;
    }
    bad = gf_vec_check(e->name, e->fn, f.schema, f.iw, f.ow, f.recs, f.n);
    printf("%-28s %6lu / %6lu\n", e->name, (unsigned long)(f.n - bad), (unsigned long)f.n);
    for (a = 0; a < 6; a++)
      if (!strncmp(e->name, areas[a], 2)) {
        area_pass[a] += f.n - bad;
        area_total[a] += f.n;
      }
    if (bad) failed = 1;
    crv1_free(&f);
  }
  for (a = 0; a < 6; a++)
    if (area_total[a]) printf("area %s: %lu of %lu records match\n", areas[a], area_pass[a], area_total[a]);
  printf("test_gf_vectors: %s\n", failed ? "FAILED" : "ok");
  return failed;
}
