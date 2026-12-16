/* A few macros for geom's tests. Each test program counts its failures and returns nonzero if
 * there were any. */
#ifndef GEOM_TEST_CHECK_H
#define GEOM_TEST_CHECK_H

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "geom/geom.h"

static int check_failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      check_failures++;                                                \
    }                                                                  \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                                                       \
  do {                                                                                              \
    double check_a_ = (double)(a), check_b_ = (double)(b);                                          \
    if (!(fabs(check_a_ - check_b_) <= (double)(eps))) {                                           \
      printf("%s:%d: %s = %.9g, expected %s = %.9g (within %g)\n", __FILE__, __LINE__, #a, check_a_, \
             #b, check_b_, (double)(eps));                                                          \
      check_failures++;                                                                             \
    }                                                                                               \
  } while (0)

#define CHECK_V3(v, ex, ey, ez, eps) \
  do {                               \
    GeomVec3 check_v_ = (v);         \
    CHECK_NEAR(check_v_.x, ex, eps); \
    CHECK_NEAR(check_v_.y, ey, eps); \
    CHECK_NEAR(check_v_.z, ez, eps); \
  } while (0)

static int finite_v3(GeomVec3 v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

static int check_done(const char* name) {
  if (check_failures) {
    printf("%s: %d failed\n", name, check_failures);
    return 1;
  }
  printf("%s: ok\n", name);
  return 0;
}

#endif
