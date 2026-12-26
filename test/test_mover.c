/* Objects that move during a step: carrying points and directions, and the sphere sweep, whose
 * answers are checked against the object's real motion sampled in small time steps. */
#include "check.h"

#include <stdint.h>

static uint32_t rng_state = 9001u;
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

#define HALF_PI 1.57079633f

static const GeomTri floor_tri = {{{-10, 0, -10}, {0, 0, 10}, {10, 0, -10}}};

static GeomMat4 pose(GeomVec3 t, GeomVec3 axis, float angle) {
  GeomMat4 m;
  geom_mat4_from_trs(t, geom_quat_from_axis_angle(axis, angle), geom_v3(1, 1, 1), &m);
  return m;
}

static GeomMat4 bad_pose(int which) {
  GeomMat4 m;
  geom_mat4_identity(&m);
  if (which == 0) m.m[0] = m.m[5] = m.m[10] = 0.0f; /* no inverse */
  if (which == 1) m.m[5] = NAN;
  if (which == 2) m.m[13] = INFINITY;
  if (which == 3) m.m[0] = m.m[5] = m.m[10] = 2.0f; /* scaled */
  if (which == 4) m.m[0] = -1.0f;                   /* mirrored */
  if (which == 5) m.m[4] = 0.5f;                    /* sheared */
  return m;
}

static void test_carry(void) {
  GeomVec3 y = geom_v3(0, 1, 0), o = geom_v3_zero();
  /* a quarter turn about y through (10, 0, 0) takes +x to -z */
  GeomMat4 a = pose(geom_v3(10, 0, 0), y, 0), b = pose(geom_v3(10, 0, 0), y, HALF_PI);
  CHECK_V3(geom_mover_carry_point(&a, &b, geom_v3(12, 3, 0)), 10, 3, -2, 1e-6);
  CHECK_V3(geom_mover_displacement(&a, &b, geom_v3(12, 3, 0)), -2, 0, -2, 1e-6);
  CHECK_V3(geom_mover_displacement(&a, &b, geom_v3(10, 7, 0)), 0, 0, 0, 0); /* on the axis */
  CHECK_V3(geom_mover_carry_dir(&a, &b, geom_v3(1, 0, 0)), 0, 0, -1, 1e-6);
  /* turning and rising, from a pose that's already turned */
  GeomMat4 c = pose(geom_v3(10, 1, 0), y, 2 * HALF_PI);
  CHECK_V3(geom_mover_carry_point(&b, &c, geom_v3(12, 3, 0)), 10, 4, -2, 1e-5);
  CHECK_V3(geom_mover_carry_dir(&b, &c, geom_v3(1, 5, 0)), 0, 5, -1, 1e-5);
  /* sliding is exact even at an awkward angle far from the origin, and so is standing still */
  GeomMat4 d = pose(geom_v3(1000, 5, -2000), geom_v3(1, 2, 3), 0.7f), e = d;
  e.m[12] += 0.5f, e.m[13] -= 0.25f;
  CHECK_V3(geom_mover_displacement(&d, &e, geom_v3(1003.3f, 7.1f, -1998.7f)), 0.5f, -0.25f, 0, 0);
  CHECK(geom_v3_equal(geom_mover_carry_point(&d, &d, geom_v3(1003.3f, 7.1f, 1.7f)), geom_v3(1003.3f, 7.1f, 1.7f)));
  CHECK(geom_v3_equal(geom_mover_carry_dir(&d, &e, geom_v3(0.3f, 0.4f, 0.5f)), geom_v3(0.3f, 0.4f, 0.5f)));

  /* against to * inverse(from) * p, and there and back again */
  for (int i = 0; i < 2000; i++) {
    GeomVec3 t0 = vrand(-20, 20), x0 = vrand(-1, 1), t1 = vrand(-20, 20), x1 = vrand(-1, 1);
    GeomMat4 f = pose(t0, x0, frand(-3, 3)), t = pose(t1, x1, frand(-3, 3)), inv, both;
    GeomVec3 p = vrand(-20, 20);
    CHECK(geom_mover_pose_is_rigid(&f) && geom_mat4_affine_inverse(&f, &inv));
    geom_mat4_mul_affine(&t, &inv, &both);
    GeomVec3 want = geom_mat4_transform_point(&both, p), got = geom_mover_carry_point(&f, &t, p);
    CHECK_V3(got, want.x, want.y, want.z, 4e-5);
    CHECK_V3(geom_mover_carry_point(&t, &f, got), p.x, p.y, p.z, 4e-5);
    want = geom_mat4_transform_dir(&both, x0), got = geom_mover_carry_dir(&f, &t, x0);
    CHECK_V3(got, want.x, want.y, want.z, 2e-6);
  }

  /* a scaled `from` still works: growing to twice the size about the origin */
  GeomMat4 one, two = bad_pose(3);
  geom_mat4_identity(&one);
  CHECK_V3(geom_mover_carry_point(&one, &two, geom_v3(1, 2, 3)), 2, 4, 6, 0);
  CHECK_V3(geom_mover_carry_point(&two, &one, geom_v3(2, 4, 6)), 1, 2, 3, 0);

  GeomVec3 p = geom_v3(1, 2, 3);
  for (int i = 0; i < 3; i++) {
    GeomMat4 bad = bad_pose(i);
    CHECK(geom_v3_equal(geom_mover_carry_point(&bad, &one, p), p));
    CHECK(geom_v3_equal(geom_mover_displacement(&bad, &one, p), o));
    if (i < 2) CHECK(geom_v3_equal(geom_mover_carry_dir(&bad, &one, p), p));
    if (i > 0) CHECK(geom_v3_equal(geom_mover_carry_point(&one, &bad, p), p));
    if (i == 1) CHECK(geom_v3_equal(geom_mover_carry_dir(&one, &bad, p), p));
  }
  CHECK(geom_v3_equal(geom_mover_displacement(&a, &b, geom_v3(NAN, 0, 0)), o));
  for (int i = 0; i < 6; i++) {
    GeomMat4 bad = bad_pose(i);
    CHECK(!geom_mover_pose_is_rigid(&bad));
  }
}

static void test_sweep_known(void) {
  GeomSweepHit h, h2;
  GeomVec3 y = geom_v3(0, 1, 0), z = geom_v3(0, 0, 1), o = geom_v3_zero();
  /* a floor that rises from -5 to 5 under a standing sphere of radius 1 reaches it at y = -1 */
  GeomMat4 lo = pose(geom_v3(0, -5, 0), y, 0), hi = pose(geom_v3(0, 5, 0), y, 0);
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-7);
  CHECK_V3(h.point, 0, -1, 0, 1e-6);
  CHECK_V3(h.normal, 0, 1, 0, 0);
  CHECK(h.tri == 0 && h.feature == GEOM_FEATURE_FACE && !h.started_inside);
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, NULL));
  /* it falls away faster than the sphere falls, and one that rises with the sphere never meets it */
  CHECK(!geom_sweep_sphere_mover(geom_v3(0, 7, 0), 1, geom_v3(0, -5, 0), &hi, &lo, &floor_tri, sizeof(GeomTri), NULL,
                                 1, &h));
  CHECK(!geom_sweep_sphere_mover(o, 1, geom_v3(0, 10, 0), &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  /* both moving: the gap of 4 closes at 10 + 6 a step */
  CHECK(geom_sweep_sphere_mover(o, 1, geom_v3(0, -6, 0), &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK_NEAR(h.t, 0.25f, 1e-7);
  CHECK_V3(h.point, 0, -2.5f, 0, 1e-6);

  /* A door in the x = 0 plane, hinged on the y axis and reaching to z = 4, turns by 0.2 radian toward
   * +x. A sphere of radius 0.25 stands at x = 0.5, z = 2. The door's plane at angle a is
   * x cos a - z sin a = 0, so contact is where 0.5 cos a - 2 sin a = 0.25. */
  GeomTri door[2] = {{{{0, -2, 0}, {0, 2, 0}, {0, 2, 4}}}, {{{0, -2, 0}, {0, 2, 4}, {0, -2, 4}}}};
  GeomMat4 shut = pose(o, y, 0), ajar = pose(o, y, 0.2f);
  float at = atan2f(0.5f, 2.0f) - asinf(0.25f / sqrtf(4.25f));
  CHECK(geom_sweep_sphere_mover(geom_v3(0.5f, -1, 2), 0.25f, o, &shut, &ajar, door, sizeof(GeomTri), NULL, 2, &h));
  float bound = 0.2f * 0.2f * sqrtf(4.25f) / 8;
  /* the door's speed at the sphere is about 2 m times the turn, so t is off by the bound over that */
  CHECK_NEAR(h.t, at / 0.2f, bound / 0.4f);
  CHECK_NEAR(h.normal.x, cosf(h.t * 0.2f), 1e-6);
  CHECK_NEAR(h.normal.z, -sinf(h.t * 0.2f), 1e-6);
  CHECK(h.tri == 1);

  /* Contact exactly at the end of the step, where turning is exact: a floor tilted a quarter turn
   * about z becomes the x = 0 plane. */
  GeomMat4 flat = pose(o, z, 0), upright = pose(o, z, HALF_PI);
  CHECK(geom_sweep_sphere_mover(geom_v3(-2, 1, 0), 0.5f, geom_v3(1.501f, 0, 0), &flat, &upright, &floor_tri,
                                sizeof(GeomTri), NULL, 1, &h));
  CHECK(h.t > 0.95f);

  /* starting inside, resting while it moves along, and lifting off */
  CHECK(geom_sweep_sphere_mover(geom_v3(0, -4.5f, 0), 1, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK(h.t == 0 && h.started_inside);
  CHECK_V3(h.point, 0, -5, 0, 1e-6);
  CHECK_V3(h.normal, 0, 1, 0, 0);
  CHECK(!geom_sweep_sphere_mover(geom_v3(0, -4.5f, 0), 1, geom_v3(0, 11, 0), &lo, &hi, &floor_tri, sizeof(GeomTri),
                                 NULL, 1, &h));
  CHECK(geom_sweep_sphere_mover(geom_v3(0, -4.5f, 0), 1, geom_v3(0, 10, 0), &lo, &hi, &floor_tri, sizeof(GeomTri),
                                NULL, 1, &h) && h.t == 0);

  /* records with the caller's fields after the corners, through a list */
  struct { GeomVec3 v[3]; uint32_t surface, object; } recs[3];
  memset(recs, 0, sizeof recs);
  for (int i = 0; i < 3; i++) {
    memcpy(recs[i].v, floor_tri.v, sizeof recs[i].v);
    for (int k = 0; k < 3; k++) recs[i].v[k].y = (float)i;
    recs[i].surface = 100u + (uint32_t)i;
  }
  uint32_t list[2] = {0, 1};
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, recs, sizeof recs[0], list, 2, &h));
  CHECK(h.tri == 1 && recs[h.tri].surface == 101);
  CHECK_NEAR(h.t, 0.3f, 1e-7);
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, recs, sizeof recs[0], NULL, 3, &h) && h.tri == 2);
  CHECK(!geom_sweep_sphere_mover(o, 1, o, &lo, &hi, recs, sizeof recs[0], NULL, 0, &h));

  /* zero radius, and triangles collapsed to a segment and a point */
  CHECK(geom_sweep_sphere_mover(o, 0, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h) && h.t == 0.5f);
  GeomTri seg = {{{0, 0, -5}, {0, 0, 5}, {0, 0, 0}}}, pt = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, &seg, sizeof(GeomTri), NULL, 1, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-6);
  CHECK(geom_sweep_sphere_mover(o, 1, o, &lo, &hi, &pt, sizeof(GeomTri), NULL, 1, &h));
  CHECK_NEAR(h.t, 0.4f, 1e-6);
  CHECK_V3(h.normal, 0, 1, 0, 1e-6);

  /* an object that doesn't move gives the plain sweep's answer, bit for bit at the identity */
  GeomMat4 id;
  geom_mat4_identity(&id);
  CHECK(geom_sweep_sphere_mover(geom_v3(1, 5, 2), 1, geom_v3(2, -10, 1), &id, &id, &floor_tri, sizeof(GeomTri), NULL,
                                1, &h));
  CHECK(geom_sweep_sphere_tri(geom_v3(1, 5, 2), 1, geom_v3(2, -10, 1), &floor_tri, &h2));
  CHECK(h.t == h2.t && geom_v3_equal(h.normal, h2.normal));
  CHECK_V3(h.point, h2.point.x, h2.point.y, h2.point.z, 1e-6);

  /* unusable poses and inputs find nothing and leave out alone */
  memset(&h, 0x55, sizeof h);
  h2 = h;
  for (int i = 0; i < 6; i++) {
    GeomMat4 bad = bad_pose(i);
    CHECK(!geom_sweep_sphere_mover(o, 100, geom_v3(0, -1, 0), &bad, &id, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
    CHECK(!geom_sweep_sphere_mover(o, 100, geom_v3(0, -1, 0), &id, &bad, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  }
  CHECK(!geom_sweep_sphere_mover(geom_v3(0, NAN, 0), 1, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK(!geom_sweep_sphere_mover(o, NAN, o, &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK(!geom_sweep_sphere_mover(o, 10, geom_v3(0, NAN, 0), &lo, &hi, &floor_tri, sizeof(GeomTri), NULL, 1, &h));
  CHECK(memcmp(&h, &h2, sizeof h) == 0);
  GeomTri nan_tri = {{{NAN, 0, 0}, {1, 0, 0}, {0, 0, 1}}};
  CHECK(!geom_sweep_sphere_mover(o, 1, o, &lo, &hi, &nan_tri, sizeof(GeomTri), NULL, 1, &h));
}

/* The distance from an axis through the origin. */
static float off_axis(GeomVec3 v, GeomVec3 axis) {
  return geom_v3_len(geom_v3_sub(v, geom_v3_scale(axis, geom_v3_dot(v, axis))));
}

/* The object's real motion: a constant turn about its origin, which moves in a straight line.
 * Before the hit no sample may be closer than the radius less the documented error, and at the
 * hit the distance has to be the radius to within it. */
static void test_sweep_random(int turning) {
  int hits = 0, standing_hits = 0;
  float worst = 0;                   /* the most of its bound any case used */
  for (int i = 0; i < 6000; i++) {
    GeomTri t;
    for (int k = 0; k < 3; k++) t.v[k] = vrand(-3, 3);
    if (i % 10 == 0) t.v[2] = geom_v3_lerp(t.v[0], t.v[1], 0.3f);
    GeomVec3 t0 = vrand(-5, 5), t1 = geom_v3_add(t0, vrand(-3, 3));
    GeomVec3 axis0 = vrand(-1, 1), axis = geom_v3_normalize_or(vrand(-1, 1), geom_v3(0, 1, 0));
    GeomQuat q0 = geom_quat_from_axis_angle(axis0, frand(-3, 3));
    /* up to 30 degrees in a step, or none at all */
    float angle = turning ? frand(-0.5f, 0.5f) : 0.0f;
    GeomQuat q1 = geom_quat_mul(geom_quat_from_axis_angle(axis, angle), q0);
    if (!turning) q1 = q0;
    GeomVec3 one = geom_v3(1, 1, 1);
    GeomVec3 c = geom_v3_add(t0, vrand(-5, 5));
    /* half of the objects with a standing sphere head for it */
    if (i % 6 == 0) t1 = geom_v3_add_scaled(t0, geom_v3_sub(c, t0), frand(0.7f, 1.5f));
    GeomMat4 from, to;
    geom_mat4_from_trs(t0, q0, one, &from);
    geom_mat4_from_trs(t1, q1, one, &to);
    GeomVec3 m = i % 3 == 0 ? geom_v3_zero() : vrand(-5, 5);
    float r = frand(0.05f, 1);
    if (i % 3 != 0 && i % 2) {
      /* aimed near the middle of the triangle's place at the start, so that plenty of them hit */
      GeomVec3 aim = geom_v3_add(geom_mat4_transform_point(&from, geom_tri_centroid(&t)), vrand(-1, 1));
      m = geom_v3_scale(geom_v3_sub(aim, c), frand(0.7f, 2));
    }

    GeomVec3 r0 = geom_v3_sub(c, t0), rel = geom_v3_sub(m, geom_v3_sub(t1, t0));
    float d0 = off_axis(r0, axis), d1 = off_axis(geom_v3_add(r0, rel), axis), A = fabsf(angle);
    float bound = A * A * (d0 > d1 ? d0 : d1) / 8 + A * off_axis(rel, axis) / 4;
    float eps = bound + 2e-4f;

    GeomSweepHit h;
    int hit = geom_sweep_sphere_mover(c, r, m, &from, &to, &t, sizeof(GeomTri), NULL, 1, &h);
    hits += hit;
    if (hit && i % 3 == 0) standing_hits++;
    GeomVec3 local0 = geom_mat4_transform_point(&from, t.v[0]);
    CHECK_NEAR(geom_v3_dist(local0, t0), geom_v3_len(t.v[0]), 1e-5);
    for (int k = 0; k <= 200; k++) {
      float s = (float)k / 200.0f;
      if (hit && s >= h.t) s = h.t;
      GeomMat4 at;
      geom_mat4_from_trs(geom_v3_lerp(t0, t1, s), geom_quat_mul(geom_quat_from_axis_angle(axis, angle * s), q0), one,
                         &at);
      GeomTri w;
      for (int v = 0; v < 3; v++) w.v[v] = geom_mat4_transform_point(&at, t.v[v]);
      GeomVec3 p = geom_v3_add_scaled(c, m, s);
      float d = geom_v3_dist(geom_closest_point_tri(p, &w), p);
      if (k == 0 && d <= r + 1e-5f) {
        /* starting inside: a hit at 0, unless the sphere moves away */
        CHECK(!hit || h.t < 1e-3f);
        break;
      }
      if (turning && r - d > 2e-4f && (r - d) / bound > worst) worst = (r - d) / bound;
      if (!(d >= r - eps)) {
        printf("case %d: %.6g closer than the radius at %.4g, allowed %.6g (hit %d at %.6g)\n", i, r - d, s, eps, hit,
               hit ? h.t : -1.0f);
        check_failures++;
        break;
      }
      if (hit && s == h.t) {
        CHECK_NEAR(d, r, eps);
        CHECK(finite_v3(h.point) && finite_v3(h.normal));
        CHECK_NEAR(geom_v3_len(h.normal), 1, 1e-6);
        /* the point and the normal belong with the sphere's place at t */
        GeomVec3 b = geom_v3_add_scaled(h.point, h.normal, r);
        CHECK_V3(b, p.x, p.y, p.z, 1e-4);
        /* and the point is on the object turned by t, to within the error */
        GeomVec3 near_p = geom_closest_point_tri(h.point, &w);
        CHECK_NEAR(geom_v3_dist(near_p, h.point), 0, eps);
        break;
      }
    }
  }
  printf("random movers (%s): %d of 6000 hit, %d of them standing; errors reach %.0f%% of the bound\n",
         turning ? "turning" : "sliding", hits, standing_hits, 100.0f * worst);
  CHECK(hits > 500 && standing_hits > 200);
}

int main(void) {
  test_carry();
  test_sweep_known();
  test_sweep_random(0);
  test_sweep_random(1);
  return check_done("test_mover");
}
