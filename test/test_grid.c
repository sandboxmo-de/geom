/* The grid: its build matches world.c's layout, box queries give world.c's answers in world.c's
 * order, and path, ray and sweep queries find what a brute-force pass over every triangle
 * finds. */
#include "check.h"

#include <stdint.h>
#include <stdlib.h>

static uint32_t rng_state = 777u;
static uint32_t rng(void) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rng() >> 8) * (1.0f / 16777216.0f); }

/* A record shaped like the framework's SbxWorldTri: corners, flags, attr. */
typedef struct Rec {
  GeomVec3 v[3];
  uint32_t flags, attr;
} Rec;

#define N_TRIS 3000
static Rec recs[N_TRIS];
static uint32_t cell_start[64 * 64 + 1];
static uint32_t refs[200000];

/* world.c's query, with its stamps: visit the box's cells row by row, report each triangle the
 * first time it's seen. */
static uint32_t stamps[N_TRIS], stamp;
static uint32_t world_box(const GeomGrid* g, GeomVec3 lo, GeomVec3 hi, uint32_t skip, uint32_t* out) {
  stamp++;
  float per_x = g->cells_per_x, per_z = g->cells_per_z;
#define CELL(v, mn, per)                                                                       \
  ((v - mn) * per > 0.0f ? ((v - mn) * per >= (float)g->cells ? g->cells - 1 : (uint32_t)((v - mn) * per)) \
                         : 0u)
  uint32_t x0 = CELL(lo.x, g->min_x, per_x), x1 = CELL(hi.x, g->min_x, per_x);
  uint32_t z0 = CELL(lo.z, g->min_z, per_z), z1 = CELL(hi.z, g->min_z, per_z);
#undef CELL
  uint32_t n = 0;
  for (uint32_t z = z0; z <= z1; z++)
    for (uint32_t x = x0; x <= x1; x++) {
      uint32_t c = z * g->cells + x;
      for (uint32_t i = g->cell_start[c]; i < g->cell_start[c + 1]; i++) {
        uint32_t ti = g->refs[i];
        if (stamps[ti] == stamp) continue;
        stamps[ti] = stamp;
        const Rec* t = &recs[ti];
        if (t->flags & skip) continue;
        GeomAabb b = geom_aabb_from_points(t->v, 3);
        if (!geom_aabb_overlap(b, geom_aabb(lo, hi))) continue;
        out[n++] = ti;
      }
    }
  return n;
}

static int cmp_u32(const void* a, const void* b) {
  uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b;
  return x < y ? -1 : x > y;
}

static void make_level(void) {
  for (int i = 0; i < N_TRIS; i++) {
    GeomVec3 c = geom_v3(frand(-100, 100), frand(-5, 5), frand(-60, 60));
    float s = i % 50 == 0 ? 30.0f : 2.0f; /* a few big ones that span many cells */
    for (int k = 0; k < 3; k++) recs[i].v[k] = geom_v3(c.x + frand(-s, s), c.y + frand(-1, 1), c.z + frand(-s, s));
    recs[i].flags = rng() & 3u;
    recs[i].attr = (uint32_t)i;
  }
}

static void test_build(GeomGrid* g) {
  GeomGridDesc d;
  d.tris = recs;
  d.stride = sizeof(Rec);
  d.count = N_TRIS;
  d.flags_offset = (uint32_t)offsetof(Rec, flags);
  d.cells = 0;
  uint32_t need = geom_grid_refs_needed(&d);
  CHECK(need > N_TRIS && need <= 200000);
  CHECK(geom_grid_cell_start_len(0) == 64 * 64 + 1);
  CHECK(geom_grid_build(&d, cell_start, refs, need - 1, g) == GEOM_GRID_FULL);
  CHECK(g->count == 0 && geom_grid_box(g, geom_v3(-1000, -1000, -1000), geom_v3(1000, 1000, 1000), 0, NULL, 0) == 0);
  CHECK(geom_grid_build(&d, cell_start, refs, need, g) == GEOM_GRID_OK);
  CHECK(g->num_refs == need);
  /* each cell's list is in increasing triangle order */
  for (uint32_t c = 0; c < 64 * 64; c++)
    for (uint32_t i = cell_start[c] + 1; i < cell_start[c + 1]; i++) CHECK(refs[i - 1] < refs[i]);
  d.stride = 8;
  CHECK(geom_grid_build(&d, cell_start, refs, need, g) == GEOM_GRID_INVALID);
  d.stride = sizeof(Rec);
  CHECK(geom_grid_build(&d, cell_start, refs, need, g) == GEOM_GRID_OK);
}

static void test_box(const GeomGrid* g) {
  static uint32_t a[N_TRIS], b[N_TRIS];
  for (int q = 0; q < 2000; q++) {
    GeomVec3 lo = geom_v3(frand(-130, 110), frand(-10, 5), frand(-80, 60));
    GeomVec3 hi = geom_v3(lo.x + frand(0, 40), lo.y + frand(0, 10), lo.z + frand(0, 40));
    uint32_t skip = q % 3 == 0 ? 1u : 0u;
    uint32_t n = geom_grid_box(g, lo, hi, skip, a, N_TRIS);
    uint32_t m = world_box(g, lo, hi, skip, b);
    CHECK(n == m);
    if (n == m && memcmp(a, b, n * sizeof(uint32_t)) != 0) {
      printf("box query %d: order differs from world.c's\n", q);
      check_failures++;
    }
  }
  /* cap: the count goes on past it */
  uint32_t few[3];
  uint32_t n = geom_grid_box(g, geom_v3(-200, -200, -200), geom_v3(200, 200, 200), 0, few, 3);
  CHECK(n == N_TRIS);
}

/* Brute force: every triangle whose box meets the path's box and is listed in a cell the path
 * crosses would do, but the simplest check is that the path query finds everything a full
 * pass over all triangles finds when the sweep or ray actually hits. */
static void test_path_ray_sweep(const GeomGrid* g) {
  static uint32_t a[N_TRIS];
  int ray_hits = 0, sweep_hits = 0;
  for (int q = 0; q < 3000; q++) {
    GeomVec3 from = geom_v3(frand(-120, 120), frand(-8, 8), frand(-70, 70));
    GeomVec3 to = q % 7 == 0 ? from : geom_v3(frand(-120, 120), frand(-8, 8), frand(-70, 70));
    if (q % 5 == 0) to.z = from.z; /* along a row */
    if (q % 11 == 0) to.x = from.x;
    float r = q % 4 == 0 ? 0.0f : frand(0.1f, 3.0f);
    uint32_t skip = q % 2 ? 2u : 0u;

    /* the path query lists each candidate once, and includes every triangle the sweep hits */
    uint32_t n = geom_grid_path(g, from, to, r, skip, a, N_TRIS);
    qsort(a, n, sizeof a[0], cmp_u32);
    for (uint32_t i = 1; i < n; i++) CHECK(a[i - 1] != a[i]);

    GeomGridRayHit gh;
    int got = geom_grid_ray(g, from, to, skip, &gh);
    float best = 2.0f;
    uint32_t best_tri = 0;
    for (uint32_t i = 0; i < N_TRIS; i++) {
      if (recs[i].flags & skip) continue;
      GeomTri t;
      memcpy(t.v, recs[i].v, sizeof t.v);
      float d;
      if (geom_segment_tri(from, to, &t, 0, &d) && d < best) best = d, best_tri = i;
    }
    CHECK(got == (best <= 1.0f));
    if (got && best <= 1.0f) {
      ray_hits++;
      CHECK(gh.t == best);
      CHECK(gh.tri == best_tri || gh.t == best);
      CHECK(finite_v3(gh.normal) && geom_v3_dot(gh.normal, geom_v3_sub(to, from)) <= 0.0f);
    }

    GeomVec3 move = geom_v3_sub(to, from);
    GeomSweepHit sh, bh;
    int sg = geom_grid_sweep_sphere(g, from, r, move, skip, &sh);
    /* brute force over the unskipped triangles */
    static uint32_t list[N_TRIS];
    uint32_t cnt = 0;
    for (uint32_t i = 0; i < N_TRIS; i++)
      if (!(recs[i].flags & skip)) list[cnt++] = i;
    int sb = geom_sweep_sphere_list(from, r, move, recs, sizeof(Rec), list, cnt, &bh);
    CHECK(sg == sb);
    if (sg && sb) {
      sweep_hits++;
      CHECK(sh.t == bh.t);
      int listed = 0;
      for (uint32_t i = 0; i < n; i++) listed |= a[i] == sh.tri;
      CHECK(listed);
    }
  }
  CHECK(ray_hits > 100 && sweep_hits > 300);
  /* NaN paths find nothing */
  CHECK(geom_grid_path(g, geom_v3(NAN, 0, 0), geom_v3(1, 0, 0), 0, 0, a, N_TRIS) == 0);
  GeomSweepHit sh;
  CHECK(!geom_grid_sweep_sphere(g, geom_v3(0, 0, 0), 1, geom_v3(INFINITY, 0, 0), 0, &sh));
}

static void test_flat_and_empty(void) {
  /* a level with no extent in z, one with one triangle, and an empty one */
  GeomTri flat[2] = {{{{0, 0, 0}, {10, 0, 0}, {10, 5, 0}}}, {{{20, 0, 0}, {30, 0, 0}, {30, 5, 0}}}};
  GeomGridDesc d;
  d.tris = flat;
  d.stride = sizeof(GeomTri);
  d.count = 2;
  d.flags_offset = GEOM_GRID_NO_FLAGS;
  d.cells = 8;
  static uint32_t cs[8 * 8 + 1], rf[64];
  GeomGrid g;
  CHECK(geom_grid_build(&d, cs, rf, 64, &g) == GEOM_GRID_OK);
  uint32_t out[4];
  CHECK(geom_grid_box(&g, geom_v3(-1, -1, -1), geom_v3(11, 6, 1), 0xFFFFFFFFu, out, 4) == 1 && out[0] == 0);
  GeomGridRayHit h;
  CHECK(geom_grid_ray(&g, geom_v3(25, 1, -5), geom_v3(25, 1, 5), 0, &h) && h.tri == 1);
  CHECK_NEAR(h.t, 0.5f, 0);
  CHECK_V3(h.normal, 0, 0, -1, 0);
  CHECK(h.back == 1); /* the triangle faces +z, and the segment goes along +z */
  CHECK(geom_grid_ray(&g, geom_v3(25, 1, 5), geom_v3(25, 1, -5), 0, &h) && h.back == 0);
  CHECK_V3(h.normal, 0, 0, 1, 0);
  /* far outside the grid, in the edge cells */
  CHECK(geom_grid_path(&g, geom_v3(-1000, 0, -1000), geom_v3(-900, 0, -900), 1, 0, out, 4) == 0);
  CHECK(geom_grid_path(&g, geom_v3(-1000, 2, 0), geom_v3(1000, 2, 0), 0, 0, out, 4) == 2);
  d.count = 0;
  CHECK(geom_grid_build(&d, cs, rf, 0, &g) == GEOM_GRID_OK);
  CHECK(geom_grid_box(&g, geom_v3(-1, -1, -1), geom_v3(1, 1, 1), 0, out, 4) == 0);
  CHECK(!geom_grid_ray(&g, geom_v3(0, 1, 0), geom_v3(0, -1, 0), 0, &h));
}

int main(void) {
  GeomGrid g;
  make_level();
  test_build(&g);
  test_box(&g);
  test_path_ray_sweep(&g);
  test_flat_and_empty();
  return check_done("test_grid");
}
