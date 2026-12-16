/* gamefloat checks that the vector files don't cover: type layout and alignment, the integer
 * conversion's rounding, and the rule that gives NaNs made by the arithmetic the arm64 bits
 * wherever a NaN's sign would decide a result. */
#include <float.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "geom/gamefloat/gamefloat.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                      \
    }                                                                  \
  } while (0)

struct AlignVec4 { char c; GeomGfVec4 t; };
struct AlignQuat { char c; GeomGfQuat t; };
struct AlignMat4 { char c; GeomGfMat4 t; };
struct AlignTq { char c; GeomGfTransformQ t; };

static uint32_t bits(float f) { return geom_gf_float_bits(f); }
static float fb(uint32_t u) { return geom_gf_bits_to_float(u); }

/* The arithmetic is done in volatiles so no compiler folds it with its own NaN. */
static float made_nan(void) {
  volatile float inf = fb(0x7f800000u);
  volatile float r = inf - inf;
  return r;
}

static void layout(void) {
  CHECK(offsetof(struct AlignVec4, t) == 16);
  CHECK(offsetof(struct AlignQuat, t) == 16);
  CHECK(offsetof(struct AlignMat4, t) == 16);
  CHECK(offsetof(struct AlignTq, t) == 16);
  CHECK(sizeof(GeomGfOsc) == 32);
  /* a GeomGfMat4 and a GeomMat4 for the same transform hold the same floats */
  {
    GeomGfMat4 m;
    GeomMat4 g;
    geom_gf_m_identity(&m);
    m.row[3].x = 5.0f;
    m.row[3].y = 6.0f;
    m.row[3].z = 7.0f;
    memcpy(&g, &m, sizeof g);
    CHECK(g.m[12] == 5.0f && g.m[13] == 6.0f && g.m[14] == 7.0f && g.m[15] == 1.0f);
  }
}

static void to_float(void) {
  CHECK(bits(geom_gf_to_float(0)) == 0u);
  CHECK(geom_gf_to_float(-1) == -1.0f);
  CHECK(geom_gf_to_float(16777217) == 16777216.0f);  /* tie, to even */
  CHECK(geom_gf_to_float(16777219) == 16777220.0f);  /* tie, to even (up) */
  CHECK(geom_gf_to_float(-16777219) == -16777220.0f);
  CHECK(geom_gf_to_float(INT64_MAX) == 9223372036854775808.0f);
  CHECK(geom_gf_to_float(INT64_MIN) == -9223372036854775808.0f);
  CHECK(geom_gf_to_float((int64_t)1 << 40) == 1099511627776.0f);
  CHECK(bits(geom_gf_to_float(((int64_t)1 << 40) + ((int64_t)1 << 16))) == 0x53800000u); /* just under half an ulp */
  CHECK(bits(geom_gf_to_float(((int64_t)1 << 40) + ((int64_t)1 << 16) + 1)) == 0x53800001u);
}

static void nan_rule(void) {
  float nan = made_nan();
  CHECK(geom_gf_isnan(nan));

  /* A NaN passed in keeps its sign: it's the caller's value, not one the arithmetic made. */
  CHECK(bits(geom_gf_checked_div(1.0f, fb(0xffc00000u))) == 0xff7fffffu);
  CHECK(bits(geom_gf_checked_div(1.0f, fb(0x7fc00000u))) == 0x7f7fffffu);

  /* lerp_scale(0, 1, 1, inf, inf): d = inf - inf is made by the arithmetic. With the arm64
   * NaN, q = checked_div(-inf, +NaN) is -max and the result is out0. An x86 CPU's own NaN
   * would make it +max and give out1. */
  {
    float inf = fb(0x7f800000u);
    CHECK(geom_gf_lerp_scale(0.0f, 1.0f, 1.0f, inf, inf) == 0.0f);
  }

  /* v_seek_smooth: dx = inf - inf. The step's length is that NaN, so k = checked_div(1, NaN)
   * is +max on arm64, which moves y up by max. */
  {
    GeomGfVec4 v = {fb(0x7f800000u), 0.0f, 0.0f, 1.0f};
    GeomGfVec4 t = {fb(0x7f800000u), 1.0f, 0.0f, 1.0f};
    geom_gf_v_seek_smooth(&v, &t, 1.0f, 1.0f);
    CHECK(bits(v.y) == 0x7f7fffffu);
  }
}

int main(void) {
  layout();
  to_float();
  nan_rule();
  if (failures) {
    printf("test_gamefloat: %d failed\n", failures);
    return 1;
  }
  printf("test_gamefloat: ok\n");
  return 0;
}
