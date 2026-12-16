#ifndef GEOM_TEST_BENCH_GRID_H
#define GEOM_TEST_BENCH_GRID_H

#include <stdint.h>

/* A monotonic clock in nanoseconds. */
typedef uint64_t (*BenchClock)(void);

/* Sends each line of output (newline included) to fn instead of stdout. NULL goes back to stdout. */
void geom_bench_set_output(void (*fn)(const char* line));

/* Builds the mesh and the boxes, checks that both box queries agree, and prints ns per box for
 * each as the best of `passes` runs over `queries` boxes. Returns 0 when it ran. */
int geom_bench_grid(uint32_t queries, int passes, BenchClock clock_ns);

#endif
