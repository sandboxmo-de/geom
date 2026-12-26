/* Collide and slide: rooms, corners, ramps and steep walls worked out by hand, then random
 * triangles with every part of each slide's path sampled against every triangle. */
#include "check.h"

#include <stdint.h>

static uint32_t rng_state = 31337u;
static uint32_t rng(void) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rng() >> 8) * (1.0f / 16777216.0f); }
static GeomVec3 vrand(float lo, float hi) {
  float x = frand(lo, hi), y = frand(lo, hi), z = frand(lo, hi);
  return geom_v3(x, y, z);
}

#define SKIN GEOM_SLIDE_DEFAULT_SKIN
#define REST (1.5f * SKIN) /* how far off a surface the sphere stops */

/* Triangles, and a record of where each sweep of the last slide started. */
typedef struct World {
  GeomTri tris[256];
  uint32_t count;
  GeomVec3 starts[64];
  uint32_t calls;
} World;

static int world_sweep(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
  World* w = (World*)user;
  if (w->calls < 64) w->starts[w->calls] = center;
  w->calls++;
  return geom_sweep_sphere_tris(center, radius, move, w->tris, w->count, out);
}

/* A big quad through p, facing n. */
static void add_quad(World* w, GeomVec3 p, GeomVec3 n, float half) {
  GeomVec3 side = fabsf(n.y) > 0.9f ? geom_v3(1, 0, 0) : geom_v3(0, 1, 0);
  GeomVec3 u = geom_v3_normalize(geom_v3_cross(side, n)), v = geom_v3_cross(n, u);
  GeomVec3 a = geom_v3_add_scaled(p, u, half), b = geom_v3_add_scaled(p, u, -half);
  w->tris[w->count++] = geom_tri(geom_v3_add_scaled(b, v, -half), geom_v3_add_scaled(a, v, -half),
                                 geom_v3_add_scaled(a, v, half));
  w->tris[w->count++] = geom_tri(geom_v3_add_scaled(b, v, -half), geom_v3_add_scaled(a, v, half),
                                 geom_v3_add_scaled(b, v, half));
}

static GeomSlideResult slide(World* w, const GeomSlideParams* p, GeomVec3 c, float r, GeomVec3 m) {
  GeomSlideResult res;
  w->calls = 0;
  uint32_t n = geom_slide_sphere(p, c, r, m, world_sweep, w, NULL, 0, &res);
  CHECK(n == res.num_contacts && w->calls == res.sweeps);
  CHECK(finite_v3(res.center) && finite_v3(res.moved) && finite_v3(res.left));
  CHECK(geom_v3_len(res.moved) <= geom_v3_len(m) + 1e-5f);
  CHECK(geom_v3_dot(res.moved, m) >= -1e-5f * geom_v3_len(m));
  return res;
}

static GeomSlideParams params_with(uint32_t flags) {
  GeomSlideParams p;
  memset(&p, 0, sizeof p);
  p.struct_size = (uint32_t)sizeof p;
  p.flags = flags;
  return p;
}

static void test_flat(void) {
  static World w;
  add_quad(&w, geom_v3(0, 0, 0), geom_v3(0, 1, 0), 50);
  add_quad(&w, geom_v3(5, 0, 0), geom_v3(-1, 0, 0), 50);
  add_quad(&w, geom_v3(0, 8, 0), geom_v3(0, -1, 0), 50);

  /* nothing in the way */
  GeomSlideResult r = slide(&w, NULL, geom_v3(0, 4, 0), 1, geom_v3(1, 2, 3));
  CHECK_V3(r.center, 1, 6, 3, 0);
  CHECK(r.touched == 0 && r.sweeps == 1 && r.num_contacts == 0);
  CHECK_V3(r.left, 0, 0, 0, 0);
  CHECK_V3(r.floor.hit.normal, 0, 0, 0, 0);
  /* down onto the floor */
  r = slide(&w, NULL, geom_v3(0, 4, 1), 1, geom_v3(0, -10, 0));
  CHECK_V3(r.center, 0, 1 + REST, 1, 1e-6);
  CHECK_V3(r.left, 0, -7 - REST, 0, 1e-6);
  CHECK(r.touched == GEOM_SLIDE_FLOOR && r.floor.kind == GEOM_SLIDE_FLOOR);
  CHECK_V3(r.floor.hit.normal, 0, 1, 0, 0);
  CHECK_V3(r.floor.hit.point, 0, 0, 1, 1e-6);
  CHECK_V3(r.floor.center, 0, 1 + SKIN, 1, 1e-6);
  /* up into the ceiling at an angle: all of the sideways part is made */
  r = slide(&w, NULL, geom_v3(0, 4, 0), 1, geom_v3(2, 10, -3));
  CHECK_V3(r.center, 2, 7 - REST, -3, 1e-5);
  CHECK(r.touched == GEOM_SLIDE_CEILING);
  /* along the floor into the wall at an angle, falling: three surfaces' worth of contacts */
  r = slide(&w, NULL, geom_v3(0, 1.5f, 0), 1, geom_v3(8, -4, 6));
  CHECK_V3(r.center, 4 - REST, 1 + REST, 6, 1e-5);
  CHECK(r.touched == (GEOM_SLIDE_FLOOR | GEOM_SLIDE_WALL));
  /* the contacts in order, with and without room for them */
  GeomSlideContact con[4];
  memset(con, 0xEE, sizeof con);
  CHECK(geom_slide_sphere(NULL, geom_v3(0, 1.5f, 0), 1, geom_v3(8, -4, 6), world_sweep, &w, con, 4, NULL) == 2);
  CHECK(con[0].kind == GEOM_SLIDE_FLOOR && con[1].kind == GEOM_SLIDE_WALL && con[2].kind == 0xEEEEEEEEu);
  CHECK_V3(con[1].hit.normal, -1, 0, 0, 0);
  CHECK(con[1].hit.tri == 2 || con[1].hit.tri == 3);
  memset(con, 0xEE, sizeof con);
  CHECK(geom_slide_sphere(NULL, geom_v3(0, 1.5f, 0), 1, geom_v3(8, -4, 6), world_sweep, &w, con, 1, NULL) == 2);
  CHECK(con[0].kind == GEOM_SLIDE_FLOOR && con[1].kind == 0xEEEEEEEEu);
  /* the sweep limit: one sweep stops at the floor */
  GeomSlideParams p = params_with(0);
  p.max_sweeps = 1;
  r = slide(&w, &p, geom_v3(0, 1.5f, 0), 1, geom_v3(8, -4, 6));
  CHECK(r.sweeps == 1 && r.touched == GEOM_SLIDE_FLOOR);
  CHECK_NEAR(r.center.y, 1 + REST, 1e-6);
  CHECK(r.center.x < 1.1f);
  /* a thicker skin, and up along x, where the wall is a ceiling and the floor a wall */
  p = params_with(0);
  p.skin = 0.1f;
  p.up = geom_v3(20, 0, 0);
  r = slide(&w, &p, geom_v3(0, 2, 0), 1, geom_v3(8, -4, 0));
  CHECK(r.touched == (GEOM_SLIDE_WALL | GEOM_SLIDE_CEILING));
  CHECK_V3(r.center, 4 - 0.15f, 1 + 0.15f, 0, 1e-5);
  /* struct_size 0 reads every field, and a size that stops before skin leaves its default */
  p.struct_size = 0;
  r = slide(&w, &p, geom_v3(0, 2, 0), 1, geom_v3(0, -4, 0));
  CHECK_NEAR(r.center.y, 1.15f, 1e-5);
  p.struct_size = (uint32_t)offsetof(GeomSlideParams, skin);
  r = slide(&w, &p, geom_v3(0, 2, 0), 1, geom_v3(0, -4, 0));
  CHECK_NEAR(r.center.y, 1 + REST, 1e-5);
  /* bad parameters mean the defaults */
  p = params_with(0);
  p.up = geom_v3(NAN, 0, 0), p.floor_cos = NAN, p.ceiling_cos = INFINITY, p.skin = -1;
  r = slide(&w, &p, geom_v3(0, 2, 0), 1, geom_v3(0, -4, 0));
  CHECK_NEAR(r.center.y, 1 + REST, 1e-5);
  CHECK(r.touched == GEOM_SLIDE_FLOOR);
}

static void test_touching(void) {
  static World w;
  add_quad(&w, geom_v3(0, 0, 0), geom_v3(0, 1, 0), 50);
  /* exactly touching, a little inside, and a third of the way in: it slides the whole way,
   * getting no deeper */
  float start[3] = {1.0f, 0.99f, 0.66f};
  for (int i = 0; i < 3; i++) {
    GeomVec3 c = geom_v3(0, start[i], 0);
    for (int k = 0; k < 100; k++) {
      GeomSlideResult r = slide(&w, NULL, c, 1, geom_v3(0.1f, -0.05f, 0));
      CHECK(r.center.y >= c.y - 1e-6f);
      CHECK(r.touched == GEOM_SLIDE_FLOOR);
      c = r.center;
    }
    CHECK_NEAR(c.x, 10, 0.02);
    CHECK(c.y <= 1 + REST + 1e-5f);
    if (i < 2) CHECK_NEAR(c.y, 1 + REST, 1e-4);
    /* it can always lift off */
    CHECK_V3(slide(&w, NULL, geom_v3(0, start[i], 0), 1, geom_v3(0, 1, 0)).center, 0, start[i] + 1, 0, 1e-6);
    /* and pushing straight in does nothing at all */
    GeomSlideResult r = slide(&w, NULL, geom_v3(0, start[i], 0), 1, geom_v3(0, -1, 0));
    CHECK(geom_v3_equal(r.center, geom_v3(0, start[i], 0)));
  }

  /* a zero move reports the floor from the usual resting distance and moves nothing */
  GeomSlideResult r = slide(&w, NULL, geom_v3(3, 1 + REST, 0), 1, geom_v3_zero());
  CHECK(geom_v3_equal(r.center, geom_v3(3, 1 + REST, 0)) && geom_v3_equal(r.moved, geom_v3_zero()));
  CHECK(r.touched == GEOM_SLIDE_FLOOR && r.sweeps == 1 && r.num_contacts == 1);
  r = slide(&w, NULL, geom_v3(3, 1.01f, 0), 1, geom_v3_zero());
  CHECK(r.touched == 0 && r.num_contacts == 0);

  /* a zero radius is a point that stays the skin away */
  r = slide(&w, NULL, geom_v3(0, 1, 0), 0, geom_v3(1, -5, 0));
  CHECK_V3(r.center, 1, REST, 0, 1e-6);

  /* inputs that can't be used sweep nothing */
  GeomVec3 bad[4] = {{NAN, 0, 0}, {0, INFINITY, 0}, {0, 0, 3e30f}, {0, NAN, 0}};
  for (int i = 0; i < 4; i++) {
    r = slide(&w, NULL, geom_v3(1, 2, 3), 1, geom_v3_zero());
    w.calls = 0;
    CHECK(geom_slide_sphere(NULL, geom_v3(1, 2, 3), 1, bad[i], world_sweep, &w, NULL, 0, &r) == 0);
    CHECK(w.calls == 0 && geom_v3_equal(r.center, geom_v3(1, 2, 3)) && geom_v3_equal(r.moved, geom_v3_zero()) &&
          geom_v3_equal(r.left, geom_v3_zero()) && r.touched == 0);
  }
  CHECK(geom_slide_sphere(NULL, bad[0], 1, geom_v3(0, -5, 0), world_sweep, &w, NULL, 0, NULL) == 0);
  CHECK(geom_slide_sphere(NULL, geom_v3(0, 2, 0), NAN, geom_v3(0, -5, 0), world_sweep, &w, NULL, 0, NULL) == 0);
  CHECK(geom_slide_sphere(NULL, geom_v3(0, 2, 0), -1, geom_v3(0, -5, 0), world_sweep, &w, NULL, 0, NULL) == 0);
  CHECK(w.calls == 0);
}

static int broken_sweep(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
  (void)center, (void)radius, (void)move;
  out->t = 0.5f;
  out->normal = *(const GeomVec3*)user;
  return 1;
}

static void test_bad_normal(void) {
  GeomVec3 n[2] = {{0, 0, 0}, {0, NAN, 0}};
  for (int i = 0; i < 2; i++) {
    GeomSlideResult r;
    CHECK(geom_slide_sphere(NULL, geom_v3(1, 2, 3), 1, geom_v3(1, 0, 0), broken_sweep, &n[i], NULL, 0, &r) == 0);
    CHECK(geom_v3_equal(r.center, geom_v3(1, 2, 3)) && r.sweeps == 1);
  }
  /* a surface that never lets go: the slide gives up at the limit */
  GeomVec3 side = {-0.6f, 0.8f, 0};
  GeomSlideParams p = params_with(0);
  p.max_sweeps = 5;
  GeomSlideResult r;
  CHECK(geom_slide_sphere(&p, geom_v3(0, 0, 0), 1, geom_v3(1, 0, 0), broken_sweep, &side, NULL, 0, &r) == 5);
  CHECK(r.sweeps == 5 && geom_v3_len(r.moved) <= 1.0f);
}

/* Pushes into the corner until the sphere stops, and checks that it then stays put exactly. */
static void push_until_still(World* w, const GeomSlideParams* p, GeomVec3 c, float r, GeomVec3 m, const char* what) {
  int still = 0, moved_after = 0;
  for (int i = 0; i < 400; i++) {
    GeomSlideResult s = slide(w, p, c, r, m);
    if (geom_v3_equal(s.center, c)) still = 1;
    else if (still) moved_after = 1;
    c = s.center;
  }
  if (!still || moved_after) {
    printf("%s: %s\n", what, still ? "moved again after stopping" : "never stopped");
    check_failures++;
  }
}

static void test_corners(void) {
  /* two walls meeting at angles from 20 to 160 degrees around the y axis, the corner at the
   * origin and opening toward -x, with a floor */
  for (int deg = 20; deg <= 160; deg += 10) {
    float half = (float)deg * 0.5f * 0.0174532925f;
    World w;
    memset(&w, 0, sizeof w);
    GeomVec3 n0 = geom_v3(-sinf(half), 0, cosf(half)), n1 = geom_v3(-sinf(half), 0, -cosf(half));
    add_quad(&w, geom_v3(0, 0, 0), n0, 50);
    add_quad(&w, geom_v3(0, 0, 0), n1, 50);
    add_quad(&w, geom_v3(0, -2, 0), geom_v3(0, 1, 0), 50);
    /* the resting place: the walls' distance from the center is the radius and the rest */
    float x = -(0.5f + REST) / sinf(half);
    GeomVec3 c = geom_v3(-6, 0, 0);
    for (int i = 0; i < 100; i++) c = slide(&w, NULL, c, 0.5f, geom_v3(0.15f, 0, 0)).center;
    CHECK_V3(c, x, 0, 0, SKIN / sinf(half));
    push_until_still(&w, NULL, geom_v3(-6, 0, 0), 0.5f, geom_v3(0.15f, 0, 0), "corner, head on");
    push_until_still(&w, NULL, geom_v3(-6, -1, 0), 0.5f, geom_v3(0.15f, -0.1f, 0.01f), "corner with a floor");
    GeomSlideParams p = params_with(GEOM_SLIDE_VERTICAL_WALLS);
    push_until_still(&w, &p, geom_v3(-6, -1, 0), 0.5f, geom_v3(0.12f, -0.1f, -0.01f), "corner, vertical walls");
    /* pushed up as well as in, it follows the crease straight up */
    c = geom_v3(x, 0, 0);
    for (int i = 0; i < 50; i++) {
      GeomVec3 was = c;
      c = slide(&w, NULL, c, 0.5f, geom_v3(0.1f, 0.05f, 0)).center;
      CHECK_NEAR(c.y - was.y, 0.05f, 2e-4);
      CHECK_NEAR(c.x, was.x, 1e-3);
      CHECK_NEAR(c.z, was.z, 1e-3);
    }
    CHECK_NEAR(c.x, x, SKIN / sinf(half));
  }

  /* along the crease between a floor and a wall: full speed every step, and no wobble */
  World w;
  memset(&w, 0, sizeof w);
  add_quad(&w, geom_v3(0, 0, 0), geom_v3(0, 1, 0), 50);
  add_quad(&w, geom_v3(5, 0, 0), geom_v3(-1, 0, 0), 50);
  GeomVec3 c = geom_v3(4 - REST, 1 + REST, -20);
  for (int i = 0; i < 300; i++) {
    GeomSlideResult r = slide(&w, NULL, c, 1, geom_v3(0.1f, -0.1f, 0.1f));
    CHECK_NEAR(r.moved.z, 0.1f, 1e-5);
    CHECK_NEAR(r.center.x, 4 - REST, 2e-5);
    CHECK_NEAR(r.center.y, 1 + REST, 2e-5);
    CHECK(r.touched == (GEOM_SLIDE_FLOOR | GEOM_SLIDE_WALL));
    c = r.center;
  }
}

static void test_mesh_floor(void) {
  /* a floor of many triangles: the edges inside it don't catch the sphere */
  static World w, far;
  for (int x = 0; x < 10; x++)
    for (int z = 0; z < 10; z++) {
      GeomVec3 a = geom_v3((float)x, 0, (float)z), b = geom_v3((float)x + 1, 0, (float)z);
      GeomVec3 c = geom_v3((float)x + 1, 0, (float)z + 1), d = geom_v3((float)x, 0, (float)z + 1);
      w.tris[w.count++] = geom_tri(a, c, b);
      w.tris[w.count++] = geom_tri(a, d, c);
    }
  /* the same floor a kilometer up and away, where floats are 0.00006 apart */
  GeomVec3 away = geom_v3(1000, 1000, -1000);
  far = w;
  for (uint32_t i = 0; i < far.count; i++)
    for (int k = 0; k < 3; k++) far.tris[i].v[k] = geom_v3_add(far.tris[i].v[k], away);
  float start[3] = {0.3f + REST, 0.3f, 0.3f + REST}; /* at rest, exactly touching, and far away */
  for (int k = 0; k < 3; k++) {
    GeomVec3 c = geom_v3_add(geom_v3(1, start[k], 1.3f), k == 2 ? away : geom_v3_zero());
    for (int i = 0; i < 100; i++) {
      GeomSlideResult r = slide(k == 2 ? &far : &w, NULL, c, 0.3f, geom_v3(0.07f, -0.02f, 0.05f));
      CHECK(r.touched == GEOM_SLIDE_FLOOR);
      CHECK_NEAR(r.moved.x, 0.07f, 1e-3);
      CHECK_NEAR(r.moved.z, 0.05f, 1e-3);
      c = r.center;
    }
    CHECK_NEAR(c.y - (k == 2 ? away.y : 0), 0.3f + REST, k == 2 ? SKIN / 4 : 1e-4);
  }
}

static void test_steep_wall(void) {
  /* a wall 70 degrees steep that leans away, so its normal points a little up */
  float a = 70 * 0.0174532925f;
  GeomVec3 n = geom_v3(-sinf(a), cosf(a), 0);
  static World lean, over;
  add_quad(&lean, geom_v3(0, 0, 0), n, 50);
  add_quad(&over, geom_v3(0, 0, 0), geom_v3(n.x, -n.y, 0), 50); /* and one that leans over */
  /* 3 along it, away from the edge between the quad's triangles, where a sweep's normal is less exact */
  GeomVec3 at = geom_v3_add_scaled(geom_v3(0, 0, 3), n, 1 + REST);
  GeomVec3 under = geom_v3(at.x, -at.y, 3);
  GeomSlideParams level = params_with(GEOM_SLIDE_VERTICAL_WALLS);

  /* running along it at an angle: free to climb it without the flag, level with it */
  GeomVec3 m = geom_v3(0.1f, 0, 0.1f);
  GeomSlideResult r = slide(&lean, NULL, at, 1, m);
  CHECK(r.touched == GEOM_SLIDE_WALL);
  CHECK_V3(r.moved, 0.1f * n.y * n.y, 0.1f * sinf(a) * cosf(a), 0.1f, 1e-5);
  GeomVec3 c = at, d = under;
  for (int i = 0; i < 100; i++) {
    r = slide(&lean, &level, c, 1, m);
    CHECK(r.touched == GEOM_SLIDE_WALL);
    CHECK_NEAR(r.moved.y, 0, 1e-7);
    CHECK_NEAR(r.moved.z, 0.1f, 1e-5);
    c = r.center;
    r = slide(&over, &level, d, 1, m);
    CHECK_NEAR(r.moved.y, 0, 1e-7);
    CHECK_NEAR(r.moved.z, 0.1f, 1e-5);
    d = r.center;
  }
  CHECK_NEAR(c.x, at.x, 1e-3);
  CHECK_NEAR(d.x, under.x, 1e-3);

  /* falling straight onto it slides down it, with the flag or without */
  for (int i = 0; i < 2; i++) {
    r = slide(&lean, i ? &level : NULL, at, 1, geom_v3(0, -1, 0));
    CHECK_V3(r.moved, -sinf(a) * cosf(a), -sinf(a) * sinf(a), 0, 1e-4);
  }
  /* rising while running into it is as high as asked where it leans away */
  r = slide(&lean, &level, at, 1, geom_v3(0.1f, 0.1f, 0.1f));
  CHECK_NEAR(r.moved.y, 0.1f, 1e-6);
  /* in general the height change is between nothing and what the move asks for */
  for (int i = 0; i < 4000; i++) {
    World* w = i & 1 ? &lean : &over;
    m = vrand(-1, 1);
    GeomVec3 s = geom_v3_add_scaled(i & 1 ? at : under, i & 1 ? n : geom_v3(n.x, -n.y, 0), frand(0, 0.5f));
    r = slide(w, &level, s, 1, m);
    float lo = m.y < 0 ? m.y : 0, hi = m.y > 0 ? m.y : 0;
    CHECK(r.moved.y >= lo - 1e-3f * geom_v3_len(m) && r.moved.y <= hi + 1e-3f * geom_v3_len(m));
  }

  /* a 30 degree ramp is a floor, and is climbed with the flag as well */
  static World ramp;
  GeomVec3 rn = geom_v3(-0.5f, 0.866025404f, 0);
  add_quad(&ramp, geom_v3(0, 0, 0), rn, 50);
  r = slide(&ramp, &level, geom_v3_scale(rn, 1 + REST), 1, geom_v3(1, 0, 0));
  CHECK_V3(r.moved, 0.75f, 0.433012702f, 0, 1e-4);
  CHECK(r.touched == GEOM_SLIDE_FLOOR);
  /* the best floor is the one nearest level, whichever comes first */
  add_quad(&ramp, geom_v3(0, -3, 0), geom_v3(0, 1, 0), 50);
  r = slide(&ramp, NULL, geom_v3(-4, 1, 0), 1, geom_v3(0, -6, 0));
  CHECK(r.num_contacts >= 2 && r.touched == GEOM_SLIDE_FLOOR);
  CHECK_V3(r.floor.hit.normal, 0, 1, 0, 1e-6);
}

/* Samples the slide's whole path. No triangle may come closer to the center than the radius and
 * the skin, or than it was at the start if that was closer. */
static int check_path(const World* w, const GeomSlideResult* r, float radius, const float* start_dist) {
  for (uint32_t i = 0; i < r->sweeps; i++) {
    GeomVec3 a = w->starts[i], b = i + 1 < r->sweeps ? w->starts[i + 1] : r->center;
    for (int k = 0; k <= 8; k++) {
      GeomVec3 p = geom_v3_lerp(a, b, (float)k / 8.0f);
      for (uint32_t t = 0; t < w->count; t++) {
        float d = geom_v3_dist(geom_closest_point_tri(p, &w->tris[t]), p);
        float least = start_dist[t] < radius + SKIN ? start_dist[t] : radius + SKIN;
        if (!(d >= least - 2e-5f)) {
          printf("%.6g from triangle %u, expected %.6g (sweep %u)\n", d, t, least, i);
          return 0;
        }
      }
    }
    for (uint32_t t = 0; t < w->count; t++) {
      /* a center on the triangle at the start isn't a crossing */
      float at;
      if (start_dist[t] > 1e-4f && geom_segment_tri(a, b, &w->tris[t], 0, &at)) return 0;
    }
  }
  return 1;
}

static void test_random(void) {
  static World w;
  float start_dist[256];
  unsigned touched = 0, overlapping = 0, out_of_sweeps = 0, stopped = 0;
  for (int round = 0; round < 150; round++) {
    w.count = 0;
    for (int i = 0; i < 60; i++) {
      GeomTri t;
      for (int k = 0; k < 3; k++) t.v[k] = vrand(-4, 4);
      if (i % 11 == 0) t.v[2] = geom_v3_lerp(t.v[0], t.v[1], 0.4f);
      if (i % 13 == 0) t.v[1] = t.v[2] = t.v[0];
      w.tris[w.count++] = t;
    }
    GeomSlideParams p = params_with(round & 1 ? GEOM_SLIDE_VERTICAL_WALLS : 0);
    for (int walk = 0; walk < 5; walk++) {
      GeomVec3 c = vrand(-3, 3), m = vrand(-1.5f, 1.5f);
      float radius = walk == 4 ? 0.0f : frand(0.02f, 0.5f);
      for (int step = 0; step < 12; step++) {
        if (step % 4 == 3) m = vrand(-1.5f, 1.5f);
        int over = 0;
        for (uint32_t t = 0; t < w.count; t++) {
          start_dist[t] = geom_v3_dist(geom_closest_point_tri(c, &w.tris[t]), c);
          over |= start_dist[t] < radius;
        }
        GeomSlideResult r = slide(&w, &p, c, radius, m);
        overlapping += (unsigned)over;
        touched += r.touched != 0;
        out_of_sweeps += r.sweeps == GEOM_SLIDE_DEFAULT_SWEEPS;
        stopped += geom_v3_equal(r.center, c);
        if (!check_path(&w, &r, radius, start_dist)) {
          printf("round %d, walk %d, step %d\n", round, walk, step);
          check_failures++;
          return;
        }
        c = r.center;
      }
    }
  }
  printf("random slides: 9000, %u touched something, %u started overlapping, %u used every sweep, %u didn't move\n",
         touched, overlapping, out_of_sweeps, stopped);
  CHECK(touched > 4000 && overlapping > 1000);
}

/* Random rooms of leaning walls: many calls in a row never get out, and a steady push either comes to
 * rest for good or keeps getting somewhere instead of shaking to and fro. */
static void test_rooms(void) {
  int at_rest = 0;
  for (int round = 0; round < 150; round++) {
    World w;
    memset(&w, 0, sizeof w);
    int walls = 6 + round % 5;
    GeomVec3 n[12];
    for (int i = 0; i < walls; i++) {
      n[i] = geom_v3_normalize_or(vrand(-1, 1), geom_v3(0, 1, 0));
      if (i >= 3 && i < 6) n[i] = geom_v3_neg(n[i - 3]);
      add_quad(&w, geom_v3_scale(n[i], -2), n[i], 60);
    }
    GeomSlideParams p = params_with(round & 1 ? GEOM_SLIDE_VERTICAL_WALLS : 0);
    GeomVec3 c = vrand(-0.5f, 0.5f), m = geom_v3_zero();
    for (int step = 0; step < 300; step++) {
      if (step % 20 == 0) m = vrand(-0.5f, 0.5f);
      c = slide(&w, &p, c, 0.5f, m).center;
      for (int i = 0; i < walls; i++) CHECK(geom_v3_dot(c, n[i]) + 2 >= 0.5f + SKIN - 1e-5f);
    }
    m = vrand(-0.3f, 0.3f);
    for (int step = 0; step < 300; step++) c = slide(&w, &p, c, 0.5f, m).center;
    GeomVec3 from = c;
    float path = 0;
    int still = 0;
    for (int step = 0; step < 100; step++) {
      GeomVec3 was = c;
      c = slide(&w, &p, c, 0.5f, m).center;
      path += geom_v3_dist(c, was);
      if (geom_v3_equal(c, was)) still = 1;
      else CHECK(!still);
    }
    at_rest += still;
    CHECK(path <= 1.3f * geom_v3_dist(c, from) + 1e-5f);
  }
  printf("random rooms: 150, at rest in %d of them\n", at_rest);
  CHECK(at_rest > 75);
}

/* A lift, as slide.h describes: carry the character by the ground's displacement, then slide with
 * the lift where it ends up. */
typedef struct LiftWorld {
  World* level;
  GeomMat4 lift;
} LiftWorld;

static const GeomTri lift_tri = {{{-3, 0, -3}, {0, 0, 6}, {3, 0, -3}}};

static int lift_sweep(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
  LiftWorld* w = (LiftWorld*)user;
  GeomSweepHit h;
  int hit = world_sweep(w->level, center, radius, move, out);
  if (geom_sweep_sphere_mover(center, radius, move, &w->lift, &w->lift, &lift_tri, sizeof(GeomTri), NULL, 1, &h) &&
      (!hit || h.t < out->t)) {
    *out = h;
    out->tri = 1000;
    hit = 1;
  }
  return hit;
}

static void test_lift(void) {
  static World level;
  add_quad(&level, geom_v3(2, 0, 0), geom_v3(-1, 0, 0), 50);
  LiftWorld w;
  w.level = &level;
  geom_mat4_identity(&w.lift);
  GeomVec3 c = geom_v3(0.3f, 0.5f + REST, 0.2f);
  for (int i = 0; i < 200; i++) {
    GeomMat4 next;
    geom_mat4_from_trs(geom_v3(0, 0.02f * (float)(i + 1), 0),
                       geom_quat_from_axis_angle(geom_v3(0, 1, 0), 0.01f * (float)(i + 1)), geom_v3(1, 1, 1), &next);
    c = geom_v3_add(c, geom_mover_displacement(&w.lift, &next, c));
    w.lift = next;
    GeomSlideResult r;
    geom_slide_sphere(NULL, c, 0.5f, geom_v3(0, -0.05f, 0), lift_sweep, &w, NULL, 0, &r);
    CHECK((r.touched & GEOM_SLIDE_FLOOR) && r.floor.hit.tri == 1000);
    c = r.center;
    CHECK_NEAR(c.y, 0.02f * (float)(i + 1) + 0.5f + REST, SKIN);
  }
  /* it has turned by 2 radians with the lift, at the same distance from the middle */
  CHECK_NEAR(c.x, 0.3f * cosf(2) + 0.2f * sinf(2), 1e-3);
  CHECK_NEAR(c.z, -0.3f * sinf(2) + 0.2f * cosf(2), 1e-3);
}

int main(void) {
  test_flat();
  test_touching();
  test_bad_normal();
  test_corners();
  test_mesh_floor();
  test_steep_wall();
  test_random();
  test_rooms();
  test_lift();
  return check_done("test_slide");
}
