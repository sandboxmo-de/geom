/* Spheres that look for each other by kind, against answers worked out by hand and against a
 * plain double loop over geom_sphere_overlap. */
#include "check.h"

#include <stdint.h>

static uint32_t rng_state = 4242u;
static uint32_t rng(void) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rng() >> 8) * (1.0f / 16777216.0f); }

/* A record with fields of the caller's after the ones geom reads. */
typedef struct Rec {
  GeomKindSphere s;
  uint32_t id[3];
} Rec;

enum { PLAYER = 1, ENEMY = 2, ATTACK = 4 };

static Rec rec(float x, float r, uint32_t kinds, uint32_t wants) {
  Rec k;
  memset(&k, 0, sizeof k);
  k.s.sphere = geom_sphere(geom_v3(x, 0, 0), r);
  k.s.kinds = kinds, k.s.wants = wants;
  return k;
}

static void test_known(void) {
  Rec r[6];
  r[0] = rec(0, 1, PLAYER, ENEMY);
  r[1] = rec(2, 1, ENEMY, PLAYER);          /* just touches 0; each wants the other */
  r[2] = rec(1, 0.5f, ATTACK, ENEMY);       /* over both; wants 1 only */
  r[3] = rec(1, 1, ENEMY, ATTACK | PLAYER); /* wanted by 0 and 2, wants both */
  r[4] = rec(1, 5, 0, 0);                   /* turned off */
  r[5] = rec(4.01f, 1, ENEMY, PLAYER);      /* 0.01 short of 1 */
  GeomKindPair p[8];
  memset(p, 0xEE, sizeof p);
  CHECK(geom_kinds_pairs(r, sizeof(Rec), 6, p, 8) == 4);
  CHECK(p[0].a == 0 && p[0].b == 1 && p[0].found == (GEOM_KINDS_A_FINDS_B | GEOM_KINDS_B_FINDS_A));
  CHECK(p[1].a == 0 && p[1].b == 3 && p[1].found == (GEOM_KINDS_A_FINDS_B | GEOM_KINDS_B_FINDS_A));
  CHECK(p[2].a == 1 && p[2].b == 2 && p[2].found == GEOM_KINDS_B_FINDS_A);
  CHECK(p[3].a == 2 && p[3].b == 3 && p[3].found == (GEOM_KINDS_A_FINDS_B | GEOM_KINDS_B_FINDS_A));
  CHECK(p[4].a == 0xEEEEEEEEu);
  /* the count is right when they don't fit, and nothing past cap is written */
  memset(p, 0xEE, sizeof p);
  CHECK(geom_kinds_pairs(r, sizeof(Rec), 6, p, 2) == 4 && p[1].b == 3 && p[2].a == 0xEEEEEEEEu);
  CHECK(geom_kinds_pairs(r, sizeof(Rec), 6, NULL, 0) == 4);
  CHECK(geom_kinds_pairs(r, sizeof(Rec), 1, p, 8) == 0 && geom_kinds_pairs(NULL, sizeof(Rec), 0, NULL, 0) == 0);

  uint32_t out[8];
  memset(out, 0xEE, sizeof out);
  GeomSphere s = geom_sphere(geom_v3(-1, 0, 0), 2); /* reaches x = 1 */
  CHECK(geom_kinds_touching(s, 0xFFFFFFFFu, r, sizeof(Rec), 6, out, 8) == 4);
  CHECK(out[0] == 0 && out[1] == 1 && out[2] == 2 && out[3] == 3 && out[4] == 0xEEEEEEEEu);
  CHECK(geom_kinds_touching(s, ENEMY, r, sizeof(Rec), 6, out, 8) == 2 && out[0] == 1 && out[1] == 3);
  CHECK(geom_kinds_touching(s, 0, r, sizeof(Rec), 6, out, 8) == 0);
  memset(out, 0xEE, sizeof out);
  CHECK(geom_kinds_touching(s, 0xFFFFFFFFu, r, sizeof(Rec), 6, out, 1) == 4 && out[0] == 0 && out[1] == 0xEEEEEEEEu);
  CHECK(geom_kinds_touching(s, 0xFFFFFFFFu, r, sizeof(Rec), 6, NULL, 0) == 4);

  /* a zero radius is a point; NaN touches nothing */
  Rec q[2];
  q[0] = rec(1, 0, PLAYER, PLAYER), q[1] = rec(1, 0, PLAYER, PLAYER);
  CHECK(geom_kinds_pairs(q, sizeof(Rec), 2, NULL, 0) == 1);
  q[1].s.sphere.center.z = NAN;
  CHECK(geom_kinds_pairs(q, sizeof(Rec), 2, NULL, 0) == 0);
  q[1] = rec(1, NAN, PLAYER, PLAYER);
  CHECK(geom_kinds_pairs(q, sizeof(Rec), 2, NULL, 0) == 0);
  CHECK(geom_kinds_touching(geom_sphere(geom_v3(NAN, 0, 0), 1), 1, q, sizeof(Rec), 1, NULL, 0) == 0);
}

static void test_random(void) {
  static Rec r[120];
  static GeomKindPair p[120 * 119 / 2];
  uint32_t out[120];
  unsigned total = 0;
  for (int round = 0; round < 200; round++) {
    for (int i = 0; i < 120; i++) {
      float x = frand(-10, 10), y = frand(-10, 10), z = frand(-10, 10);
      r[i].s.sphere = geom_sphere(geom_v3(x, y, z), frand(0, 3));
      r[i].s.kinds = rng() >> 28;
      r[i].s.wants = rng() >> 28;
      if (i % 7 == 0) {
        /* whole numbers, so that some spheres touch exactly */
        r[i].s.sphere = geom_sphere(geom_v3((float)(int)x, (float)(int)y, 0), (float)(rng() % 4));
      }
    }
    uint32_t n = geom_kinds_pairs(r, sizeof(Rec), 120, p, 120 * 119 / 2), k = 0;
    int same = 1;
    for (uint32_t i = 0; i < 120; i++) {
      for (uint32_t j = i + 1; j < 120; j++) {
        uint32_t found = ((r[i].s.wants & r[j].s.kinds) ? 1u : 0u) | ((r[j].s.wants & r[i].s.kinds) ? 2u : 0u);
        if (!found || !geom_sphere_overlap(r[i].s.sphere, r[j].s.sphere)) continue;
        if (k >= n || p[k].a != i || p[k].b != j || p[k].found != found) same = 0;
        k++;
      }
    }
    CHECK(same && k == n);
    total += n;
    n = geom_kinds_touching(r[5].s.sphere, 6u, r, sizeof(Rec), 120, out, 120), k = 0;
    for (uint32_t i = 0; i < 120; i++) {
      if (!(r[i].s.kinds & 6u) || !geom_sphere_overlap(r[5].s.sphere, r[i].s.sphere)) continue;
      if (k >= n || out[k] != i) same = 0;
      k++;
    }
    CHECK(same && k == n);
  }
  printf("random kinds: %u pairs in 200 rounds\n", total);
  CHECK(total > 10000);
}

int main(void) {
  test_known();
  test_random();
  return check_done("test_kinds");
}
