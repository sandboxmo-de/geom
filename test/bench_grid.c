/* Times geom_grid_box against a copy of the stamp-based box query in the Sandbox framework's world.c (the
 * same copy test_grid.c checks the order against), on a level-sized mesh with player-sized
 * boxes. It isn't a test and ctest doesn't run it.
 *
 *   bench_grid [queries]
 *
 * The mesh is about 40,000 triangles over 640 m by 640 m: a terrain of 6.4 m quads, small props
 * (0.2 to 2 m) bunched around a few hundred spots, mid-sized pieces (3 to 12 m) and a few large
 * walls and floors (20 to 60 m). Boxes are 1 to 4 m on a side, centered on the terrain or near a
 * prop cluster, so they land where a player would be. Both queries run over the same boxes,
 * the results are compared entry by entry, and each is timed as the best of several passes.
 *
 * The timing and the main program are separate (bench_grid_main.c on the host, wii/bench_main.c
 * on the Wii) so the same mesh and boxes run everywhere. */
#include "bench_grid.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "geom/geom.h"

typedef struct Rec {
  GeomVec3 v[3];
  uint32_t flags, attr;
} Rec;

#define MAX_TRIS 48000
#define CELLS 64
#define MAX_REFS 400000
#define MAX_QUERIES 200000
#define OUT_CAP 4096

static Rec recs[MAX_TRIS];
static uint32_t num_tris;
static uint32_t cell_start[CELLS * CELLS + 1];
static uint32_t refs[MAX_REFS];
static GeomVec3 box_lo[MAX_QUERIES], box_hi[MAX_QUERIES];
static uint32_t out_a[OUT_CAP], out_b[OUT_CAP];

static uint32_t rng_state = 12345u;
static uint32_t rng(void) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)(rng() >> 8) * (1.0f / 16777216.0f); }

#define LEVEL 640.0f
#define QUADS 100 /* terrain quads per side: 6.4 m each */

static float terrain_y(float x, float z) {
  /* a gentle rise and fall, a few meters over the level */
  float u = x * (1.0f / LEVEL), w = z * (1.0f / LEVEL);
  return 12.0f * u * (1.0f - u) * 4.0f + 6.0f * w * w - 3.0f * u * w;
}

static void add_tri(GeomVec3 a, GeomVec3 b, GeomVec3 c) {
  if (num_tris >= MAX_TRIS) return;
  Rec* r = &recs[num_tris];
  r->v[0] = a, r->v[1] = b, r->v[2] = c;
  r->flags = rng() & 3u;
  r->attr = num_tris;
  num_tris++;
}

static void add_piece(GeomVec3 c, float size) {
  GeomVec3 p[3];
  for (int k = 0; k < 3; k++) {
    float dx = frand(-size, size), dy = frand(-size, size), dz = frand(-size, size);
    p[k] = geom_v3(c.x + dx, c.y + dy, c.z + dz);
  }
  add_tri(p[0], p[1], p[2]);
}

#define CLUSTERS 300
static GeomVec3 clusters[CLUSTERS];

static void make_mesh(void) {
  const float q = LEVEL / QUADS;
  for (int j = 0; j < QUADS; j++) {
    for (int i = 0; i < QUADS; i++) {
      float x0 = (float)i * q, x1 = x0 + q, z0 = (float)j * q, z1 = z0 + q;
      GeomVec3 a = geom_v3(x0, terrain_y(x0, z0), z0), b = geom_v3(x1, terrain_y(x1, z0), z0);
      GeomVec3 c = geom_v3(x1, terrain_y(x1, z1), z1), d = geom_v3(x0, terrain_y(x0, z1), z1);
      add_tri(a, c, b);
      add_tri(a, d, c);
    }
  }
  for (int k = 0; k < CLUSTERS; k++) {
    float x = frand(20, LEVEL - 20), z = frand(20, LEVEL - 20);
    clusters[k] = geom_v3(x, terrain_y(x, z), z);
  }
  /* 18,000 small props, 60 per cluster, within 8 m of its center */
  for (int k = 0; k < 18000; k++) {
    GeomVec3 c = clusters[k % CLUSTERS];
    float ox = frand(-8, 8), oy = frand(0, 4), oz = frand(-8, 8);
    float size = frand(0.1f, 1.0f);
    add_piece(geom_v3(c.x + ox, c.y + oy, c.z + oz), size);
  }
  /* 2,000 mid-sized pieces anywhere */
  for (int k = 0; k < 2000; k++) {
    float x = frand(0, LEVEL), z = frand(0, LEVEL);
    float size = frand(1.5f, 6.0f);
    add_piece(geom_v3(x, terrain_y(x, z) + frand(0, 6), z), size);
  }
  /* 200 large walls and floors */
  for (int k = 0; k < 200; k++) {
    float x = frand(0, LEVEL), z = frand(0, LEVEL);
    float size = frand(10, 30);
    add_piece(geom_v3(x, terrain_y(x, z) + frand(0, 10), z), size);
  }
}

static void make_boxes(uint32_t n) {
  for (uint32_t i = 0; i < n; i++) {
    float x, z, y;
    if (i % 2 == 0) {
      GeomVec3 c = clusters[rng() % CLUSTERS];
      float ox = frand(-12, 12), oz = frand(-12, 12);
      x = c.x + ox, z = c.z + oz;
    } else {
      x = frand(0, LEVEL), z = frand(0, LEVEL);
    }
    y = terrain_y(x, z) + frand(-0.5f, 3.0f);
    float sx = frand(1, 4), sy = frand(1, 4), sz = frand(1, 4);
    box_lo[i] = geom_v3(x - 0.5f * sx, y - 0.5f * sy, z - 0.5f * sz);
    box_hi[i] = geom_v3(x + 0.5f * sx, y + 0.5f * sy, z + 0.5f * sz);
  }
}

/* world.c's query with its stamps, as copied into test_grid.c: visit the box's cells row by
 * row and report each triangle the first time it's seen. */
static uint32_t stamps[MAX_TRIS], stamp;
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
        if (n < OUT_CAP) out[n] = ti;
        n++;
      }
    }
  return n;
}

/* The same loop with the bounding-box test written out in place, so no call leaves this file;
 * world.c itself may well compile to this. */
static uint32_t world_box_inline(const GeomGrid* g, GeomVec3 lo, GeomVec3 hi, uint32_t skip, uint32_t* out) {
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
        const GeomVec3* v = t->v;
        float mnx = v[0].x, mxx = v[0].x, mny = v[0].y, mxy = v[0].y, mnz = v[0].z, mxz = v[0].z;
        for (int k = 1; k < 3; k++) {
          if (v[k].x < mnx) mnx = v[k].x;
          if (v[k].x > mxx) mxx = v[k].x;
          if (v[k].y < mny) mny = v[k].y;
          if (v[k].y > mxy) mxy = v[k].y;
          if (v[k].z < mnz) mnz = v[k].z;
          if (v[k].z > mxz) mxz = v[k].z;
        }
        if (mxx < lo.x || mnx > hi.x || mxy < lo.y || mny > hi.y || mxz < lo.z || mnz > hi.z) continue;
        if (n < OUT_CAP) out[n] = ti;
        n++;
      }
    }
  return n;
}

static GeomGrid grid;
static volatile uint32_t sink;

static void run_geom(uint32_t n) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < n; i++) total += geom_grid_box(&grid, box_lo[i], box_hi[i], 0, out_a, OUT_CAP);
  sink = total;
}

static void run_world(uint32_t n) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < n; i++) total += world_box(&grid, box_lo[i], box_hi[i], 0, out_b);
  sink = total;
}

static void run_world_inline(uint32_t n) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < n; i++) total += world_box_inline(&grid, box_lo[i], box_hi[i], 0, out_b);
  sink = total;
}

static void (*output_fn)(const char* line);

void geom_bench_set_output(void (*fn)(const char* line)) { output_fn = fn; }

/* One line of output, formatted here so a caller's hook gets it whole. */
static void say(const char* fmt, ...) {
  char line[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  if (output_fn) output_fn(line);
  else fputs(line, stdout);
}

int geom_bench_grid(uint32_t queries, int passes, BenchClock clock_ns) {
  if (queries > MAX_QUERIES) queries = MAX_QUERIES;
  make_mesh();
  make_boxes(queries);
  GeomGridDesc d;
  d.tris = recs;
  d.stride = sizeof(Rec);
  d.count = num_tris;
  d.flags_offset = (uint32_t)offsetof(Rec, flags);
  d.cells = CELLS;
  uint32_t need = geom_grid_refs_needed(&d);
  if (need > MAX_REFS || geom_grid_build(&d, cell_start, refs, MAX_REFS, &grid) != GEOM_GRID_OK) {
    say("bench_grid: the grid needs %lu entries, more than %d\n", (unsigned long)need, MAX_REFS);
    return 1;
  }

  /* same answers, same order */
  uint64_t found = 0, visited = 0, distinct = 0, cells = 0;
  for (uint32_t i = 0; i < queries; i++) {
    uint32_t a = geom_grid_box(&grid, box_lo[i], box_hi[i], 0, out_a, OUT_CAP);
    uint32_t b = world_box(&grid, box_lo[i], box_hi[i], 0, out_b);
    int same = a == b && memcmp(out_a, out_b, (a < OUT_CAP ? a : OUT_CAP) * sizeof(uint32_t)) == 0;
    b = world_box_inline(&grid, box_lo[i], box_hi[i], 0, out_b);
    same = same && a == b && memcmp(out_a, out_b, (a < OUT_CAP ? a : OUT_CAP) * sizeof(uint32_t)) == 0;
    if (!same) {
      say("bench_grid: query %lu differs\n", (unsigned long)i);
      return 1;
    }
    found += a;
    float px = grid.cells_per_x, pz = grid.cells_per_z;
    uint32_t x0 = (uint32_t)((box_lo[i].x - grid.min_x) * px), x1 = (uint32_t)((box_hi[i].x - grid.min_x) * px);
    uint32_t z0 = (uint32_t)((box_lo[i].z - grid.min_z) * pz), z1 = (uint32_t)((box_hi[i].z - grid.min_z) * pz);
    stamp++;
    if (x1 >= CELLS) x1 = CELLS - 1;
    if (z1 >= CELLS) z1 = CELLS - 1;
    for (uint32_t z = z0; z <= z1; z++)
      for (uint32_t x = x0; x <= x1; x++) {
        uint32_t c = z * CELLS + x;
        visited += grid.cell_start[c + 1] - grid.cell_start[c];
        for (uint32_t k = grid.cell_start[c]; k < grid.cell_start[c + 1]; k++) {
          if (stamps[grid.refs[k]] != stamp) distinct++;
          stamps[grid.refs[k]] = stamp;
        }
        cells++;
      }
  }
  say("bench_grid: %lu triangles, %lu list entries in %dx%d cells of %.1f m, %lu boxes\n",
         (unsigned long)num_tris, (unsigned long)grid.num_refs, CELLS, CELLS, (double)(1.0f / grid.cells_per_x),
         (unsigned long)queries);
  say("bench_grid: per box, %.2f cells, %.1f list entries visited, %.1f distinct triangles in them, %.2f found\n",
         (double)cells / queries, (double)visited / queries, (double)distinct / queries, (double)found / queries);

  uint64_t best_geom = ~0ull, best_world = ~0ull, best_inline = ~0ull;
  for (int p = 0; p < passes; p++) {
    uint64_t t0 = clock_ns();
    run_geom(queries);
    uint64_t t1 = clock_ns();
    run_world(queries);
    uint64_t t2 = clock_ns();
    run_world_inline(queries);
    uint64_t t3 = clock_ns();
    if (t1 - t0 < best_geom) best_geom = t1 - t0;
    if (t2 - t1 < best_world) best_world = t2 - t1;
    if (t3 - t2 < best_inline) best_inline = t3 - t2;
  }
  say("bench_grid: ns per box, best of %d passes\n", passes);
  say("bench_grid:   geom_grid_box                  %8.1f\n", (double)best_geom / queries);
  say("bench_grid:   stamp loop, as in test_grid.c  %8.1f\n", (double)best_world / queries);
  say("bench_grid:   stamp loop, box test inline    %8.1f\n", (double)best_inline / queries);
  return 0;
}
