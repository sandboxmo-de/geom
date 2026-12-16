/* bench_grid on the Wii. See bench_grid.c. Like wii_main.c, it writes to OSREPORT, clears
 * FPSCR[NI] first and ends with exit(0) so a headless Dolphin stops by itself.
 *
 * Under Dolphin the time base advances with Dolphin's count of emulated cycles, which doesn't
 * model Broadway's caches or its pipeline, so these figures say little about a real Wii. */
#include <gccore.h>
#include <ogc/lwp_watchdog.h>

#include <stdio.h>
#include <stdlib.h>

#include "../bench_grid.h"

static uint64_t now_ns(void) { return (uint64_t)ticks_to_nanosecs(gettime()); }

int main(void) {
  SYS_STDIO_Report(true);
  setvbuf(stdout, NULL, _IOLBF, 0);
  __asm__ volatile("mtfsb0 29");
  int rc = geom_bench_grid(20000u, 5, now_ns);
  printf("bench_grid wii: finished with %d\n", rc);
  fflush(stdout);
  exit(0);
}
