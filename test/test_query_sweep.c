/* Shapes, static queries and sphere sweeps, with the edge cases: degenerate triangles, grazing
 * sweeps, starting inside, zero-length moves, and outputs that must never be NaN. */
#include "check.h"

#include <stdint.h>

static uint32_t rng_state = 12345u;
static uint32_t rng(void) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rng() >> 8) * (1.0f / 16777216.0f); }
static GeomVec3 vrand(float lo, float hi) { return geom_v3(frand(lo, hi), frand(lo, hi), frand(lo, hi)); }

static const GeomTri floor_tri = {{{-10, 0, -10}, {0, 0, 10}, {10, 0, -10}}}; /* faces +y */

static void test_shapes(void) {
  GeomTri t = floor_tri;
  CHECK_V3(geom_tri_normal(&t), 0, 1, 0, 0);
  GeomTri line = {{{0, 0, 0}, {1, 1, 1}, {2, 2, 2}}};
  GeomTri point = {{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}};
  GeomTri sliver = {{{0, 0, 0}, {1000, 0, 0}, {500, 1e-6f, 0}}};
  CHECK(geom_tri_is_degenerate(&line) && geom_tri_is_degenerate(&point) && geom_tri_is_degenerate(&sliver));
  CHECK(!geom_tri_is_degenerate(&t));
  CHECK_V3(geom_tri_normal(&line), 0, 0, 0, 0);
  GeomPlane pl;
  CHECK(geom_plane_from_points(t.v[0], t.v[1], t.v[2], &pl));
  CHECK_NEAR(geom_plane_distance(pl, geom_v3(3, 5, 3)), 5, 0);
  CHECK(!geom_plane_from_points(line.v[0], line.v[1], line.v[2], &pl));
  GeomAabb a = geom_aabb(geom_v3(0, 0, 0), geom_v3(1, 1, 1));
  GeomAabb b = geom_aabb(geom_v3(1, 1, 1), geom_v3(2, 2, 2));
  CHECK(geom_aabb_overlap(a, b));
  CHECK(!geom_aabb_overlap(a, geom_aabb(geom_v3(1.01f, 0, 0), geom_v3(2, 1, 1))));
  CHECK(geom_sphere_aabb_overlap(geom_sphere(geom_v3(2, 0.5f, 0.5f), 1), a));
  CHECK(!geom_sphere_aabb_overlap(geom_sphere(geom_v3(2, 2, 2), 1), a));
  GeomAabb e = geom_aabb_add_point(geom_aabb_empty(), geom_v3(1, 2, 3));
  CHECK(geom_v3_equal(e.min, geom_v3(1, 2, 3)) && geom_v3_equal(e.max, geom_v3(1, 2, 3)));
  float st;
  CHECK_V3(geom_segment_closest_point(geom_segment(geom_v3(0, 0, 0), geom_v3(0, 0, 0)), geom_v3(1, 1, 1), &st), 0, 0,
           0, 0);
  CHECK(st == 0);
}

static void test_queries(void) {
  GeomTri t = floor_tri;
  float d;
  /* down through the floor, from either side, and culled from below */
  CHECK(geom_segment_tri(geom_v3(0, 5, 0), geom_v3(0, -5, 0), &t, 0, &d) && d == 0.5f);
  CHECK(geom_segment_tri(geom_v3(0, -5, 0), geom_v3(0, 5, 0), &t, 0, &d));
  CHECK(!geom_segment_tri(geom_v3(0, -5, 0), geom_v3(0, 5, 0), &t, 1, &d));
  CHECK(geom_segment_tri(geom_v3(0, 5, 0), geom_v3(0, -5, 0), &t, 1, &d));
  CHECK(!geom_segment_tri(geom_v3(0, 5, 0), geom_v3(0, 1, 0), &t, 0, &d)); /* stops short */
  CHECK(!geom_segment_tri(geom_v3(-20, 0, 0), geom_v3(20, 0, 0), &t, 0, &d)); /* in the plane */
  GeomRay ray = geom_ray(geom_v3(0, 5, 0), geom_v3(0, -1, 0));
  CHECK(geom_ray_tri(&ray, &t, 0, &d) && d == 5.0f);
  GeomTri line = {{{0, 0, 0}, {1, 0, 0}, {2, 0, 0}}};
  CHECK(!geom_segment_tri(geom_v3(1, 1, 0), geom_v3(1, -1, 0), &line, 0, &d));

  GeomAabb box = geom_aabb(geom_v3(-1, -1, -1), geom_v3(1, 1, 1));
  ray = geom_ray(geom_v3(-5, 0, 0), geom_v3(1, 0, 0));
  CHECK(geom_ray_aabb(&ray, &box, &d) && d == 4.0f);
  ray = geom_ray(geom_v3(-5, 2, 0), geom_v3(1, 0, 0)); /* parallel to the slab and outside it */
  CHECK(!geom_ray_aabb(&ray, &box, &d));
  ray = geom_ray(geom_v3(0, 0, 0), geom_v3(0, 0, 0)); /* inside, zero direction */
  CHECK(geom_ray_aabb(&ray, &box, &d) && d == 0.0f);
  ray = geom_ray(geom_v3(-5, 1, 0), geom_v3(1, 0, 0)); /* along a face */
  CHECK(geom_ray_aabb(&ray, &box, &d) && d == 4.0f);
  CHECK(geom_segment_aabb(geom_v3(-5, 0, 0), geom_v3(5, 0, 0), &box, &d) && d == 0.4f);
  CHECK(!geom_segment_aabb(geom_v3(-5, 0, 0), geom_v3(-2, 0, 0), &box, &d));

  /* the closest point in every Voronoi region */
  GeomTri r = {{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
  CHECK_V3(geom_closest_point_tri(geom_v3(-1, -1, 5), &r), 0, 0, 0, 0);
  CHECK_V3(geom_closest_point_tri(geom_v3(2, -1, 5), &r), 1, 0, 0, 0);
  CHECK_V3(geom_closest_point_tri(geom_v3(-1, 2, 5), &r), 0, 1, 0, 0);
  CHECK_V3(geom_closest_point_tri(geom_v3(0.5f, -1, 5), &r), 0.5f, 0, 0, 0);
  CHECK_V3(geom_closest_point_tri(geom_v3(-1, 0.5f, 5), &r), 0, 0.5f, 0, 0);
  CHECK_V3(geom_closest_point_tri(geom_v3(1, 1, 5), &r), 0.5f, 0.5f, 0, 1e-7);
  CHECK_V3(geom_closest_point_tri(geom_v3(0.25f, 0.25f, 5), &r), 0.25f, 0.25f, 0, 0);
  /* degenerate: a segment and a point */
  CHECK_V3(geom_closest_point_tri(geom_v3(1, 3, 0), &line), 1, 0, 0, 0);
  GeomTri pt = {{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}};
  CHECK_V3(geom_closest_point_tri(geom_v3(5, 5, 5), &pt), 1, 1, 1, 0);

  GeomContact c;
  GeomSphere s = geom_sphere(geom_v3(0, 0.5f, 0), 1);
  CHECK(geom_sphere_tri(&s, &t, &c));
  CHECK_V3(c.normal, 0, 1, 0, 0);
  CHECK_NEAR(c.depth, 0.5f, 0);
  s.center = geom_v3(0, -0.5f, 0);
  CHECK(geom_sphere_tri(&s, &t, &c));
  CHECK_V3(c.normal, 0, -1, 0, 0);
  s.center = geom_v3(0, 0, 0); /* on the triangle */
  CHECK(geom_sphere_tri(&s, &t, &c));
  CHECK_V3(c.normal, 0, 1, 0, 0);
  s.center = geom_v3(0, 1.0f, 0); /* just touching */
  CHECK(geom_sphere_tri(&s, &t, &c) && c.depth == 0);
  s.center = geom_v3(0, 1.001f, 0);
  CHECK(!geom_sphere_tri(&s, &t, &c));
  s.center = geom_v3(1, 1, 1); /* on a point triangle */
  CHECK(geom_sphere_tri(&s, &pt, &c));
  CHECK(finite_v3(c.normal) && geom_v3_len(c.normal) > 0.99f);
}

static void hit_ok(const GeomSweepHit* h) {
  CHECK(h->t >= 0 && h->t <= 1);
  CHECK(finite_v3(h->point) && finite_v3(h->normal));
  CHECK_NEAR(geom_v3_len(h->normal), 1, 1e-6);
}

static void test_sweep_tri(void) {
  GeomTri t = floor_tri;
  GeomSweepHit h;
  /* straight down onto the face */
  CHECK(geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), &t, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-7);
  CHECK_V3(h.point, 0, 0, 0, 1e-6);
  CHECK_V3(h.normal, 0, 1, 0, 0);
  CHECK(h.feature == GEOM_FEATURE_FACE && !h.started_inside);
  hit_ok(&h);
  /* up into it from below: two-sided */
  CHECK(geom_sweep_sphere_tri(geom_v3(0, -5, 0), 1, geom_v3(0, 10, 0), &t, &h));
  CHECK_V3(h.normal, 0, -1, 0, 0);
  /* stopping short, and moving away */
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, -3.9f, 0), &t, &h));
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, 10, 0), &t, &h));
  /* past the edge from v0 (-10,0,-10) to v1 (0,0,10)? come in sideways at an edge */
  GeomTri wall = {{{0, 0, 0}, {0, 0, 4}, {0, 4, 0}}}; /* in the x = 0 plane */
  CHECK(geom_sweep_sphere_tri(geom_v3(-5, -0.5f, 1), 1, geom_v3(10, 0, 0), &wall, &h));
  hit_ok(&h);
  CHECK(h.feature == GEOM_FEATURE_EDGE0); /* the edge along z at y = 0 */
  CHECK_V3(h.point, 0, 0, 1, 1e-6);
  CHECK_NEAR(h.t, (5 - sqrt(0.75)) / 10, 1e-6);
  /* the path passes just over one radius below the edge: a miss */
  CHECK(!geom_sweep_sphere_tri(geom_v3(-5, -1.01f, 1), 1, geom_v3(10, 0, 0), &wall, &h));
  /* a corner */
  CHECK(geom_sweep_sphere_tri(geom_v3(-5, -0.5f, -0.5f), 1, geom_v3(10, 0, 0), &wall, &h));
  CHECK(h.feature == GEOM_FEATURE_VERTEX0);
  CHECK_V3(h.point, 0, 0, 0, 0);
  hit_ok(&h);
  /* grazing: the path passes exactly one radius from an edge */
  CHECK(geom_sweep_sphere_tri(geom_v3(-5, -1, 2), 1, geom_v3(10, 0, 0), &wall, &h));
  CHECK_NEAR(h.t, 0.5f, 1e-6);
  CHECK_V3(h.point, 0, 0, 2, 1e-6);
  hit_ok(&h);
  /* grazing a face: moving parallel to the plane one radius off it */
  CHECK(!geom_sweep_sphere_tri(geom_v3(-20, 1.0001f, 0), 1, geom_v3(40, 0, 0), &t, &h));
  CHECK(geom_sweep_sphere_tri(geom_v3(-20, 1, 0), 1, geom_v3(40, 0, 0), &t, &h));
  hit_ok(&h);

  /* starting inside */
  CHECK(geom_sweep_sphere_tri(geom_v3(0, 0.5f, 0), 1, geom_v3(0, -1, 0), &t, &h));
  CHECK(h.started_inside && h.t == 0);
  CHECK_V3(h.normal, 0, 1, 0, 0);
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 0.5f, 0), 1, geom_v3(0, 1, 0), &t, &h)); /* lifting off */
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 1, 0), 1, geom_v3(1, 0, 0), &t, &h));     /* resting, sliding */
  CHECK(geom_sweep_sphere_tri(geom_v3(0, 0, 0), 1, geom_v3(1, 0, 0), &t, &h));      /* center on it */
  CHECK(h.started_inside);
  hit_ok(&h);
  /* zero-length moves */
  CHECK(geom_sweep_sphere_tri(geom_v3(0, 0.5f, 0), 1, geom_v3(0, 0, 0), &t, &h) && h.started_inside);
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, 0, 0), &t, &h));
  /* zero radius: a ray */
  CHECK(geom_sweep_sphere_tri(geom_v3(1, 5, 1), 0, geom_v3(0, -10, 0), &t, &h));
  CHECK_NEAR(h.t, 0.5f, 0);

  /* degenerate triangles still block, through their edges and corners */
  GeomTri seg = {{{0, 0, -5}, {0, 0, 5}, {0, 0, 0}}};
  CHECK(geom_sweep_sphere_tri(geom_v3(-5, 0, 0), 1, geom_v3(10, 0, 0), &seg, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-6);
  CHECK_V3(h.normal, -1, 0, 0, 1e-6);
  hit_ok(&h);
  GeomTri pt = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};
  CHECK(geom_sweep_sphere_tri(geom_v3(-5, 0, 0), 1, geom_v3(10, 0, 0), &pt, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-6);
  hit_ok(&h);
  CHECK(geom_sweep_sphere_tri(geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &pt, &h) && h.started_inside);
  hit_ok(&h);
  /* NaN in, no NaN out */
  CHECK(!geom_sweep_sphere_tri(geom_v3(NAN, 0, 0), 1, geom_v3(10, 0, 0), &t, &h));
  GeomTri bad = {{{NAN, 0, 0}, {1, 0, 0}, {0, 0, 1}}};
  CHECK(!geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), &bad, &h));
}

/* Checks a sweep's answer by stepping along the path: nothing closer than the radius before t,
 * and about the radius at t. */
static void check_by_sampling(GeomVec3 c, float r, GeomVec3 m, const GeomTri* t, int hit, const GeomSweepHit* h) {
  float end = hit ? h->t : 1.0f;
  if (!hit) {
    /* starting inside and moving away is no hit; check that's what happened */
    GeomVec3 q = geom_closest_point_tri(c, t);
    if (geom_v3_dist(q, c) <= r) {
      CHECK(geom_v3_dot(m, geom_v3_sub(c, q)) >= 0.0f);
      return;
    }
  }
  for (int i = 0; i < 200; i++) {
    float s = end * (float)i / 200.0f;
    GeomVec3 p = geom_v3_add_scaled(c, m, s);
    float d = geom_v3_dist(geom_closest_point_tri(p, t), p);
    if (!(d >= r - 1e-3f * (1 + r))) {
      if (!hit || !h->started_inside) {
        printf("sampled distance %.6g < radius %.6g at s = %.6g (hit %d, t %.6g)\n", d, r, s, hit, hit ? h->t : -1.0);
        check_failures++;
      }
      return;
    }
  }
  if (hit) {
    hit_ok(h);
    GeomVec3 p = geom_v3_add_scaled(c, m, h->t);
    float d = geom_v3_dist(geom_closest_point_tri(p, t), p);
    if (!h->started_inside && !(fabsf(d - r) <= 1e-3f * (1 + r))) {
      printf("distance at the hit %.6g, radius %.6g\n", d, r);
      check_failures++;
    }
    CHECK_NEAR(geom_v3_dist(h->point, p), d, 1e-3 * (1 + r));
  }
}

static void test_sweep_random(void) {
  int hits = 0;
  int features[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  for (int i = 0; i < 20000; i++) {
    GeomTri t;
    for (int k = 0; k < 3; k++) t.v[k] = vrand(-3, 3);
    if (i % 10 == 0) t.v[2] = geom_v3_lerp(t.v[0], t.v[1], 0.3f); /* some degenerate ones */
    GeomVec3 c = vrand(-6, 6);
    float r = frand(0.05f, 2);
    GeomVec3 m = vrand(-10, 10);
    if (i % 2) {
      /* aimed near the triangle, so plenty of them hit, many at edges and corners */
      float k = frand(0.5f, 2.0f);
      GeomVec3 aim = geom_v3_add(t.v[i % 3], vrand(-1, 1));
      m = geom_v3_scale(geom_v3_sub(aim, c), k);
    }
    GeomSweepHit h;
    int hit = geom_sweep_sphere_tri(c, r, m, &t, &h);
    features[hit ? h.feature : 7]++;
    hits += hit;
    check_by_sampling(c, r, m, &t, hit, &h);
  }
  printf("random sweeps: %d of 20000 hit: %d on faces, %d %d %d on edges, %d %d %d on corners\n", hits,
         features[0], features[1], features[2], features[3], features[4], features[5], features[6]);
  CHECK(hits > 6000);
  for (int f = 0; f < 7; f++) CHECK(features[f] > 100);
}

static void test_sweep_many(void) {
  /* a floor made of two triangles and a wall; the earliest wins, and ties go to the first */
  GeomTri tris[4] = {
      {{{-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}}},
      {{{-10, 0, -10}, {10, 0, 10}, {10, 0, -10}}},
      {{{5, -10, -10}, {5, 10, -10}, {5, 0, 10}}},
      {{{-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}}}, /* a copy of the first */
  };
  GeomSweepHit h;
  CHECK(geom_sweep_sphere_tris(geom_v3(0, 3, 0), 1, geom_v3(10, -2, 0), tris, 4, &h));
  CHECK(h.tri == 2);
  CHECK(geom_sweep_sphere_tris(geom_v3(-1, 3, 1), 1, geom_v3(0, -4, 0), tris, 4, &h));
  CHECK(h.tri == 0);
  /* the diagonal shared edge: both report the same t; the first in order wins */
  CHECK(geom_sweep_sphere_tris(geom_v3(0, 3, 0), 1, geom_v3(0, -4, 0), tris, 4, &h));
  CHECK(h.tri == 0);
  CHECK_NEAR(h.t, 0.5f, 1e-6);

  /* the indexed and listed forms agree with the plain one */
  GeomVec3 verts[6] = {{-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}, {10, 0, -10}, {5, -10, -10}, {5, 10, -10}};
  GeomVec3 v6 = {5, 0, 10};
  GeomVec3 all[7];
  memcpy(all, verts, sizeof verts);
  all[6] = v6;
  uint32_t idx[9] = {0, 1, 2, 0, 2, 3, 4, 5, 6};
  GeomSweepHit h2;
  CHECK(geom_sweep_sphere_mesh(geom_v3(0, 3, 0), 1, geom_v3(10, -2, 0), all, idx, 3, &h2));
  CHECK(h2.tri == 2 && h2.t == geom_sweep_sphere_tris(geom_v3(0, 3, 0), 1, geom_v3(10, -2, 0), tris, 3, &h) * h.t);
  uint32_t list[2] = {3, 1};
  CHECK(geom_sweep_sphere_list(geom_v3(-1, 3, 1), 1, geom_v3(0, -4, 0), tris, sizeof(GeomTri), list, 2, &h));
  CHECK(h.tri == 3);
  CHECK(!geom_sweep_sphere_tris(geom_v3(0, 3, 0), 1, geom_v3(0, -4, 0), tris, 0, &h));
}

static void test_sweep_spheres(void) {
  GeomSweepHit h;
  CHECK(geom_sweep_sphere_sphere(geom_v3(-5, 0, 0), 1, geom_v3(10, 0, 0), geom_v3(5, 0, 0), 1, geom_v3(-10, 0, 0),
                                 &h));
  CHECK_NEAR(h.t, 0.4f, 1e-6);
  CHECK_V3(h.normal, -1, 0, 0, 0);
  CHECK_V3(h.point, 0, 0, 0, 1e-6);
  CHECK(h.feature == GEOM_FEATURE_SPHERE);
  /* moving the same way: never meet */
  CHECK(!geom_sweep_sphere_sphere(geom_v3(-5, 0, 0), 1, geom_v3(10, 0, 0), geom_v3(5, 0, 0), 1, geom_v3(10, 0, 0),
                                  &h));
  /* grazing */
  CHECK(geom_sweep_sphere_sphere(geom_v3(-5, 2, 0), 1, geom_v3(10, 0, 0), geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &h));
  CHECK_NEAR(h.t, 0.5f, 1e-6);
  /* overlapping: approaching, separating, still, concentric */
  CHECK(geom_sweep_sphere_sphere(geom_v3(1, 0, 0), 1, geom_v3(-1, 0, 0), geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &h) &&
        h.started_inside);
  CHECK(!geom_sweep_sphere_sphere(geom_v3(1, 0, 0), 1, geom_v3(1, 0, 0), geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &h));
  CHECK(geom_sweep_sphere_sphere(geom_v3(1, 0, 0), 1, geom_v3(0, 0, 0), geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &h));
  CHECK(geom_sweep_sphere_sphere(geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &h));
  CHECK(finite_v3(h.normal) && geom_v3_len(h.normal) > 0.99f);
  CHECK(!geom_sweep_sphere_sphere(geom_v3(-5, 0, 0), 1, geom_v3(0, 0, 0), geom_v3(5, 0, 0), 1, geom_v3(0, 0, 0), &h));
}

int main(void) {
  test_shapes();
  test_queries();
  test_sweep_tri();
  test_sweep_random();
  test_sweep_many();
  test_sweep_spheres();
  return check_done("test_query_sweep");
}
