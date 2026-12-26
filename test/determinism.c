/* The determinism digest: runs every geom function over a large fixed set of inputs and hashes
 * the bit patterns of what comes out. Every platform has to print the same digests, and they
 * have to equal the ones checked in (revisions.h).
 *
 * Inputs come from integer arithmetic only (an xorshift generator, and integers scaled by
 * powers of two), so they're the same everywhere before geom touches them. NaN results are
 * hashed as one pattern, since IEEE 754 leaves a NaN's sign and payload to the hardware. */
#include "determinism.h"

#include <stdio.h>
#include <string.h>

#include "geom/geom.h"
#include "revisions.h"

typedef struct Hash {
  uint64_t h;
  uint32_t rng;
} Hash;

static void hash_u32(Hash* s, uint32_t u) {
  /* FNV-1a over the four bytes, low byte first */
  for (int i = 0; i < 4; i++) {
    s->h ^= (u >> (8 * i)) & 0xFFu;
    s->h *= 0x100000001B3ull;
  }
}

static void hash_f(Hash* s, float f) {
  uint32_t u;
  memcpy(&u, &f, sizeof u);
  if ((u & 0x7FFFFFFFu) > 0x7F800000u) u = 0x7FC00000u;
  hash_u32(s, u);
}

static void hash_v3(Hash* s, GeomVec3 v) {
  hash_f(s, v.x);
  hash_f(s, v.y);
  hash_f(s, v.z);
}

static void hash_q(Hash* s, GeomQuat q) {
  hash_f(s, q.x);
  hash_f(s, q.y);
  hash_f(s, q.z);
  hash_f(s, q.w);
}

static void hash_m(Hash* s, const GeomMat4* m) {
  for (int i = 0; i < 16; i++) hash_f(s, m->m[i]);
}

static void hash_hit(Hash* s, int hit, const GeomSweepHit* h) {
  hash_u32(s, (uint32_t)hit);
  if (!hit) return;
  hash_f(s, h->t);
  hash_v3(s, h->point);
  hash_v3(s, h->normal);
  hash_u32(s, h->tri);
  hash_u32(s, (uint32_t)h->feature | ((uint32_t)h->started_inside << 8));
}

static uint32_t next(Hash* s) {
  uint32_t x = s->rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  s->rng = x;
  return x;
}

/* A float in [lo, hi): 24 random bits scaled by 2^-24, then one multiply and one add. */
static float frand(Hash* s, float lo, float hi) {
  float u = (float)(next(s) >> 8) * (1.0f / 16777216.0f);
  return lo + (hi - lo) * u;
}

static GeomVec3 vrand(Hash* s, float lo, float hi) {
  float x = frand(s, lo, hi), y = frand(s, lo, hi), z = frand(s, lo, hi);
  return geom_v3(x, y, z);
}

static void section_vmq(Hash* s) {
  for (int i = 0; i < 20000; i++) {
    GeomVec3 a = vrand(s, -100, 100), b = vrand(s, -100, 100);
    hash_v3(s, geom_v3_cross(a, b));
    hash_f(s, geom_v3_dot(a, b));
    hash_f(s, geom_v3_len(a));
    hash_v3(s, geom_v3_normalize(a));
    hash_v3(s, geom_v3_lerp(a, b, frand(s, 0, 1)));

    /* one draw per statement: the order a call's arguments are evaluated in isn't fixed */
    GeomVec3 axis_q = vrand(s, -1, 1);
    float angle_q = frand(s, -10, 10);
    GeomVec3 axis_r = vrand(s, -1, 1);
    float angle_r = frand(s, -10, 10);
    GeomQuat q = geom_quat_from_axis_angle(axis_q, angle_q);
    GeomQuat r = geom_quat_from_axis_angle(axis_r, angle_r);
    float t = frand(s, 0, 1);
    hash_q(s, q);
    hash_q(s, geom_quat_mul(q, r));
    hash_q(s, geom_quat_slerp(q, r, t));
    hash_q(s, geom_quat_nlerp(q, r, t));
    hash_q(s, geom_quat_inverse(q));
    hash_v3(s, geom_quat_rotate(q, a));

    GeomMat4 m, n, p, inv;
    geom_mat4_from_trs(a, q, vrand(s, 0.1f, 3), &m);
    geom_quat_to_mat4(r, &n);
    hash_q(s, geom_quat_from_mat4(&n));
    geom_mat4_mul(&m, &n, &p);
    hash_m(s, &p);
    geom_mat4_mul_affine(&m, &n, &p);
    hash_m(s, &p);
    hash_u32(s, (uint32_t)geom_mat4_inverse(&p, &inv));
    hash_m(s, &inv);
    hash_u32(s, (uint32_t)geom_mat4_affine_inverse(&p, &inv));
    hash_m(s, &inv);
    hash_f(s, geom_mat4_determinant(&p));
    geom_mat4_transpose(&p, &inv);
    hash_m(s, &inv);
    hash_v3(s, geom_mat4_transform_point(&p, b));
    hash_v3(s, geom_mat4_transform_dir(&p, b));
    geom_mat4_look_at(a, b, vrand(s, -1, 1), &m);
    hash_m(s, &m);
    float fov = frand(s, 0.2f, 2.5f);
    float aspect = frand(s, 0.5f, 2.5f);
    float near_plane = frand(s, 0.01f, 1);
    float far_plane = frand(s, 10, 1000);
    geom_mat4_perspective(fov, aspect, near_plane, far_plane, (GeomClipDepth)(i & 1), &n);
    hash_m(s, &n);
    geom_mat4_mul(&n, &m, &p);
    GeomVec3 c;
    hash_u32(s, (uint32_t)geom_mat4_project_point(&p, b, &c));
    hash_v3(s, c);
    geom_mat4_rotation_x(t * 7, &m);
    hash_m(s, &m);
    geom_mat4_rotation_y(t * 7, &m);
    hash_m(s, &m);
    geom_mat4_rotation_z(t * 7, &m);
    hash_m(s, &m);
  }
}

static GeomTri tri_rand(Hash* s, float lo, float hi) {
  GeomTri t;
  t.v[0] = vrand(s, lo, hi);
  t.v[1] = vrand(s, lo, hi);
  t.v[2] = vrand(s, lo, hi);
  return t;
}

static void section_query(Hash* s) {
  for (int i = 0; i < 20000; i++) {
    GeomTri t = tri_rand(s, -5, 5);
    GeomVec3 p = vrand(s, -8, 8), q = vrand(s, -8, 8);
    float d = -1.0f;
    hash_u32(s, (uint32_t)geom_tri_is_degenerate(&t));
    hash_v3(s, geom_tri_normal(&t));
    hash_v3(s, geom_closest_point_tri(p, &t));
    hash_u32(s, (uint32_t)geom_segment_tri(p, q, &t, i & 1, &d));
    hash_f(s, d);
    GeomRay ray = geom_ray(p, geom_v3_sub(q, p));
    hash_u32(s, (uint32_t)geom_ray_tri(&ray, &t, 0, &d));
    hash_f(s, d);
    GeomAabb box = geom_aabb_from_tri(&t);
    d = -1.0f;
    hash_u32(s, (uint32_t)geom_ray_aabb(&ray, &box, &d));
    hash_f(s, d);
    hash_u32(s, (uint32_t)geom_segment_aabb(p, q, &box, &d));
    hash_f(s, d);
    GeomSphere sp = geom_sphere(p, frand(s, 0, 6));
    GeomContact c;
    memset(&c, 0, sizeof c);
    hash_u32(s, (uint32_t)geom_sphere_tri(&sp, &t, &c));
    hash_v3(s, c.point);
    hash_v3(s, c.normal);
    hash_f(s, c.depth);
    GeomPlane pl;
    hash_u32(s, (uint32_t)geom_plane_from_points(t.v[0], t.v[1], t.v[2], &pl));
    hash_f(s, geom_plane_distance(pl, p));
    float st;
    hash_v3(s, geom_segment_closest_point(geom_segment(p, q), t.v[0], &st));
    hash_f(s, st);
  }
}

static void section_sweep(Hash* s) {
  static GeomTri tris[64];
  for (int round = 0; round < 400; round++) {
    for (int k = 0; k < 64; k++) {
      tris[k] = tri_rand(s, -10, 10);
      if (k % 9 == 0) tris[k].v[2] = tris[k].v[1]; /* degenerate */
    }
    for (int j = 0; j < 50; j++) {
      GeomVec3 c = vrand(s, -12, 12), m = vrand(s, -15, 15);
      float r = frand(s, 0, 2);
      if (j % 10 == 0) m = geom_v3_zero();
      GeomSweepHit h;
      memset(&h, 0, sizeof h);
      int hit = geom_sweep_sphere_tris(c, r, m, tris, 64, &h);
      hash_hit(s, hit, &h);
      hit = geom_sweep_sphere_tri(c, r, m, &tris[j], &h);
      hash_hit(s, hit, &h);
      GeomVec3 c2 = vrand(s, -10, 10);
      float r2 = frand(s, 0, 3);
      GeomVec3 m2 = vrand(s, -5, 5);
      hit = geom_sweep_sphere_sphere(c, r, m, c2, r2, m2, &h);
      hash_hit(s, hit, &h);
    }
  }
}

#define GRID_TRIS 4000
static GeomTri grid_tris[GRID_TRIS];
static uint32_t grid_cells[32 * 32 + 1];
static uint32_t grid_refs[60000];
static uint32_t grid_out[GRID_TRIS];

static void section_grid(Hash* s) {
  for (int i = 0; i < GRID_TRIS; i++) {
    GeomVec3 c = vrand(s, -200, 200);
    c.y *= 0.05f;
    for (int k = 0; k < 3; k++) grid_tris[i].v[k] = geom_v3_add(c, vrand(s, -4, 4));
  }
  GeomGridDesc d;
  d.tris = grid_tris;
  d.stride = sizeof(GeomTri);
  d.count = GRID_TRIS;
  d.flags_offset = GEOM_GRID_NO_FLAGS;
  d.cells = 32;
  GeomGrid g;
  uint32_t need = geom_grid_refs_needed(&d);
  hash_u32(s, need);
  hash_u32(s, (uint32_t)geom_grid_build(&d, grid_cells, grid_refs, 60000, &g));
  for (uint32_t i = 0; i < 32 * 32 + 1; i++) hash_u32(s, grid_cells[i]);
  for (uint32_t i = 0; i < need && i < 60000; i++) hash_u32(s, grid_refs[i]);
  for (int q = 0; q < 2000; q++) {
    GeomVec3 a = vrand(s, -220, 220), b = vrand(s, -220, 220);
    a.y *= 0.05f, b.y *= 0.05f;
    GeomVec3 lo = geom_v3_min(a, b), hi = geom_v3_add(lo, vrand(s, 0, 30));
    uint32_t n = geom_grid_box(&g, lo, hi, 0, grid_out, GRID_TRIS);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) hash_u32(s, grid_out[i]);
    float r = frand(s, 0, 3);
    n = geom_grid_path(&g, a, b, r, 0, grid_out, GRID_TRIS);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) hash_u32(s, grid_out[i]);
    GeomGridRayHit rh;
    memset(&rh, 0, sizeof rh);
    int hit = geom_grid_ray(&g, a, b, 0, &rh);
    hash_u32(s, (uint32_t)hit);
    hash_f(s, rh.t);
    hash_v3(s, rh.point);
    hash_v3(s, rh.normal);
    hash_u32(s, rh.tri | ((uint32_t)rh.back << 31));
    GeomSweepHit h;
    memset(&h, 0, sizeof h);
    hit = geom_grid_sweep_sphere(&g, a, r, geom_v3_sub(b, a), 0, &h);
    hash_hit(s, hit, &h);
  }
}

static void pose_rand(Hash* s, GeomMat4* out) {
  GeomVec3 axis = vrand(s, -1, 1);
  float angle = frand(s, -4, 4);
  GeomVec3 t = vrand(s, -6, 6);
  geom_mat4_from_trs(t, geom_quat_from_axis_angle(axis, angle), geom_v3(1, 1, 1), out);
}

static void section_mover(Hash* s) {
  static GeomTri tris[32];
  for (int round = 0; round < 1500; round++) {
    for (int k = 0; k < 32; k++) {
      tris[k] = tri_rand(s, -6, 6);
      if (k % 9 == 0) tris[k].v[2] = tris[k].v[1]; /* degenerate */
    }
    GeomMat4 from, to, turn;
    pose_rand(s, &from);
    if (round % 3 == 0) {
      /* sliding only */
      to = from;
      to.m[12] += frand(s, -4, 4);
      to.m[13] += frand(s, -4, 4);
    } else if (round % 3 == 1) {
      /* a small turn */
      geom_mat4_rotation_y(frand(s, -0.2f, 0.2f), &turn);
      geom_mat4_mul_affine(&turn, &from, &to);
    } else {
      pose_rand(s, &to);
    }
    if (round % 50 == 49) to.m[0] *= 1.5f; /* not rigid */
    hash_u32(s, (uint32_t)geom_mover_pose_is_rigid(&to));
    for (int j = 0; j < 20; j++) {
      GeomVec3 c = vrand(s, -10, 10), m = vrand(s, -8, 8);
      float r = frand(s, 0, 1);
      if (j % 5 == 0) m = geom_v3_zero();
      hash_v3(s, geom_mover_displacement(&from, &to, c));
      hash_v3(s, geom_mover_carry_point(&from, &to, c));
      hash_v3(s, geom_mover_carry_dir(&from, &to, m));
      GeomSweepHit h;
      memset(&h, 0, sizeof h);
      int hit = geom_sweep_sphere_mover(c, r, m, &from, &to, tris, sizeof(GeomTri), NULL, 32, &h);
      hash_hit(s, hit, &h);
    }
  }
}

typedef struct SlideWorld {
  GeomTri tris[48];
} SlideWorld;

static int slide_sweep(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
  return geom_sweep_sphere_tris(center, radius, move, ((const SlideWorld*)user)->tris, 48, out);
}

static void section_slide(Hash* s) {
  static SlideWorld w;
  for (int round = 0; round < 400; round++) {
    for (int k = 0; k < 48; k++) w.tris[k] = tri_rand(s, -6, 6);
    /* a floor under everything */
    w.tris[0] = geom_tri(geom_v3(-40, -3, -40), geom_v3(0, -3, 60), geom_v3(40, -3, -40));
    GeomSlideParams p;
    memset(&p, 0, sizeof p);
    p.struct_size = (uint32_t)sizeof p;
    if (round & 1) p.flags = GEOM_SLIDE_VERTICAL_WALLS;
    if (round & 2) {
      p.up = vrand(s, -1, 1);
      p.floor_cos = 0.5f;
      p.ceiling_cos = -0.25f;
      p.skin = 0.01f;
      p.max_sweeps = 5;
    }
    for (int j = 0; j < 10; j++) {
      GeomVec3 c = vrand(s, -5, 5), m = vrand(s, -2, 2);
      float r = frand(s, 0, 0.6f);
      if (j == 9) m = geom_v3_zero();
      for (int step = 0; step < 6; step++) {
        GeomSlideResult res;
        GeomSlideContact con[8];
        uint32_t n = geom_slide_sphere(&p, c, r, m, slide_sweep, &w, con, 8, &res);
        hash_u32(s, n);
        for (uint32_t i = 0; i < n && i < 8; i++) {
          hash_hit(s, 1, &con[i].hit);
          hash_v3(s, con[i].center);
          hash_u32(s, con[i].kind);
        }
        hash_v3(s, res.center);
        hash_v3(s, res.moved);
        hash_v3(s, res.left);
        hash_u32(s, res.touched | (res.sweeps << 8));
        hash_v3(s, res.floor.hit.normal);
        c = res.center;
      }
    }
  }
}

static void section_kinds(Hash* s) {
  static GeomKindSphere recs[100];
  static GeomKindPair pairs[4950];
  uint32_t found[100];
  for (int round = 0; round < 200; round++) {
    for (int k = 0; k < 100; k++) {
      recs[k].sphere.center = vrand(s, -10, 10);
      recs[k].sphere.radius = frand(s, 0, 3);
      recs[k].kinds = next(s) >> 29;
      recs[k].wants = next(s) >> 29;
    }
    uint32_t n = geom_kinds_pairs(recs, sizeof recs[0], 100, pairs, 4950);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) {
      hash_u32(s, pairs[i].a);
      hash_u32(s, pairs[i].b);
      hash_u32(s, pairs[i].found);
    }
    GeomSphere sp;
    sp.center = vrand(s, -10, 10);
    sp.radius = frand(s, 0, 6);
    n = geom_kinds_touching(sp, 5u, recs, sizeof recs[0], 100, found, 100);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) hash_u32(s, found[i]);
  }
}

/* The digest listed for a section's current revision, or 0 when its list doesn't end with that
 * revision or isn't numbered 1, 2, 3 and so on. */
static uint64_t expected_f32(int section) {
  for (int i = 0; i < F32_REVISION_COUNT; i++)
    if (f32_revisions[i].revision != i + 1) return 0;
  return F32_REVISION_COUNT == GEOM_F32_REVISION ? f32_revisions[F32_REVISION_COUNT - 1].digest[section] : 0;
}

typedef struct Section {
  const char* name;
  void (*run)(Hash* s);
  uint32_t seed; /* where its random generator starts; the digest depends on it */
} Section;

/* in the order of F32Revision's digests */
static const Section sections[] = {
    {"vec, mat4 and quat", section_vmq, 0x9E3779BAu},
    {"shapes and queries", section_query, 0x9E3779BBu},
    {"sweeps", section_sweep, 0x9E3779BCu},
    {"grid", section_grid, 0x9E3779BDu},
    {"moving objects", section_mover, 0x9E3779BEu},
    {"slides", section_slide, 0x9E3779BFu},
    {"spheres by kind", section_kinds, 0x9E3779C0u},
};

int geom_determinism_run(int print_all) {
  int bad = 0;
  for (size_t i = 0; i < sizeof sections / sizeof sections[0]; i++) {
    Hash s;
    s.h = 0xCBF29CE484222325ull;
    s.rng = sections[i].seed;
    sections[i].run(&s);
    int ok = s.h == expected_f32((int)i);
    if (!ok) bad++;
    if (print_all || !ok) {
      printf("geom digest %-20s %08lx%08lx %s\n", sections[i].name, (unsigned long)(s.h >> 32),
             (unsigned long)(s.h & 0xFFFFFFFFu), ok ? "ok" : "MISMATCH");
    }
    if (!ok)
      printf("  This isn't the digest test/revisions.h has for GEOM_F32_REVISION %d. If the results are\n"
             "  meant to change, raise GEOM_F32_REVISION and add the new digest there.\n",
             GEOM_F32_REVISION);
  }
  printf("geom determinism: %s\n", bad ? "FAILED" : "all digests match");
  return bad ? 1 : 0;
}
