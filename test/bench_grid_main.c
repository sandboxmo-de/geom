/* bench_grid on the host. See bench_grid.c. */
#define _POSIX_C_SOURCE 199309L
#include "bench_grid.h"

#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
static uint64_t now_ns(void) {
  LARGE_INTEGER t, f;
  QueryPerformanceCounter(&t);
  QueryPerformanceFrequency(&f);
  return (uint64_t)((double)t.QuadPart * 1e9 / (double)f.QuadPart);
}
#else
#include <time.h>
static uint64_t now_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
#endif

int main(int argc, char** argv) {
  uint32_t n = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 200000u;
  return geom_bench_grid(n, 7, now_ns);
}
