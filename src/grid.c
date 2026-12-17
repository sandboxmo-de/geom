/* The uniform grid. See geom/grid.h.
 *
 * Layout and build follow the Sandbox framework's world.c (MIT, offered by its owner for this):
 * cell_start has one more entry than there are cells, and cell c's triangles are
 * refs[cell_start[c]] up to refs[cell_start[c + 1]], in increasing index order. The build counts
 * each cell's triangles into the entry after it, turns the counts into ends with a running
 * sum, and fills each cell backward so its entry ends up as the start.
 *
 * world.c keeps a stamp per triangle so a query reports each one once. This grid needs no
 * per-query state: a triangle is reported only from the first cell, in visiting order, that
 * both lists it and is in the query's area. Its cells are a rectangle worked out from its
 * corners, the same way the build did, so that first cell can be found without a record of
 * what was already seen. For a box query this gives exactly world.c's order. */
#include "geom/grid.h"

#include "internal.h"

#include "geom/query.h"
#include "geom/vec.h"

#include <math.h>
#include <string.h>

/* Running min and max: on arm64 these come out as a short chain of selects, which the grid
 * queries' box test runs about 10% faster with than the nested form. */
static float min3(float a, float b, float c) {
  float m = b < a ? b : a;
  return c < m ? c : m;
}
static float max3(float a, float b, float c) {
  float m = b > a ? b : a;
  return c > m ? c : m;
}

static uint32_t cell_of(float v, float min, float per, uint32_t cells) {
  float c = (v - min) * per;
  if (!(c > 0.0f)) return 0;
  if (c >= (float)cells) return cells - 1;
  return (uint32_t)c;
}

typedef struct Rect {
  uint32_t x0, x1, z0, z1; /* inclusive */
} Rect;

static Rect cells_over(const GeomGrid* g, float min_x, float max_x, float min_z, float max_z) {
  Rect r;
  r.x0 = cell_of(min_x, g->min_x, g->cells_per_x, g->cells);
  r.x1 = cell_of(max_x, g->min_x, g->cells_per_x, g->cells);
  r.z0 = cell_of(min_z, g->min_z, g->cells_per_z, g->cells);
  r.z1 = cell_of(max_z, g->min_z, g->cells_per_z, g->cells);
  return r;
}

static Rect tri_rect(const GeomGrid* g, const GeomVec3* v) {
  return cells_over(g, min3(v[0].x, v[1].x, v[2].x), max3(v[0].x, v[1].x, v[2].x), min3(v[0].z, v[1].z, v[2].z),
                    max3(v[0].z, v[1].z, v[2].z));
}

static uint32_t cells_or_default(uint32_t cells) { return cells ? cells : GEOM_GRID_DEFAULT_CELLS; }

uint32_t geom_grid_cell_start_len(uint32_t cells) {
  cells = cells_or_default(cells);
  return cells * cells + 1u;
}

/* The grid's extent and cell sizes, as world.c works them out. */
static void set_bounds(GeomGrid* g, const GeomGridDesc* d) {
  float lo_x = 0.0f, hi_x = 0.0f, lo_z = 0.0f, hi_z = 0.0f;
  for (uint32_t i = 0; i < d->count; i++) {
    const GeomVec3* v = geom__tri_at(d->tris, d->stride, i);
    for (int k = 0; k < 3; k++) {
      GeomVec3 p = v[k];
      if ((i | (uint32_t)k) == 0) lo_x = hi_x = p.x, lo_z = hi_z = p.z;
      if (p.x < lo_x) lo_x = p.x;
      if (p.x > hi_x) hi_x = p.x;
      if (p.z < lo_z) lo_z = p.z;
      if (p.z > hi_z) hi_z = p.z;
    }
  }
  /* a level that's flat along one axis still gets cells of some width */
  float span_x = hi_x - lo_x > 0.001f ? hi_x - lo_x : 0.001f;
  float span_z = hi_z - lo_z > 0.001f ? hi_z - lo_z : 0.001f;
  g->min_x = lo_x;
  g->min_z = lo_z;
  g->cells_per_x = (float)g->cells / span_x;
  g->cells_per_z = (float)g->cells / span_z;
}

static int desc_ok(const GeomGridDesc* d) {
  if (!d || (d->count && !d->tris) || d->stride < sizeof(GeomTri) || d->cells > 65535u) return 0;
  if (d->flags_offset != GEOM_GRID_NO_FLAGS && (size_t)d->flags_offset + sizeof(uint32_t) > d->stride) return 0;
  return 1;
}

static void setup(GeomGrid* g, const GeomGridDesc* d) {
  memset(g, 0, sizeof *g);
  g->tris = d->tris;
  g->stride = d->stride;
  g->count = d->count;
  g->flags_offset = d->flags_offset;
  g->cells = cells_or_default(d->cells);
  set_bounds(g, d);
}

uint32_t geom_grid_refs_needed(const GeomGridDesc* d) {
  if (!desc_ok(d)) return 0;
  GeomGrid g;
  setup(&g, d);
  uint64_t total = 0;
  for (uint32_t i = 0; i < d->count; i++) {
    Rect r = tri_rect(&g, geom__tri_at(d->tris, d->stride, i));
    total += (uint64_t)(r.x1 - r.x0 + 1) * (r.z1 - r.z0 + 1);
  }
  return total > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)total;
}

GeomGridResult geom_grid_build(const GeomGridDesc* d, uint32_t* cell_start, uint32_t* refs, uint32_t max_refs,
                               GeomGrid* out) {
  if (!out) return GEOM_GRID_INVALID;
  memset(out, 0, sizeof *out);
  if (!desc_ok(d) || !cell_start || (max_refs && !refs)) return GEOM_GRID_INVALID;
  setup(out, d);
  uint32_t cells = out->cells;
  uint32_t num_cells = cells * cells;
  memset(cell_start, 0, ((size_t)num_cells + 1) * sizeof(uint32_t));
  out->cell_start = cell_start;
  out->refs = refs;

  /* count each cell's triangles into the entry after it, and stop if they won't fit */
  uint32_t total = 0;
  for (uint32_t i = 0; i < d->count; i++) {
    Rect r = tri_rect(out, geom__tri_at(d->tris, d->stride, i));
    uint64_t n = (uint64_t)(r.x1 - r.x0 + 1) * (r.z1 - r.z0 + 1);
    if (n > (uint64_t)(max_refs - total)) {
      memset(cell_start, 0, ((size_t)num_cells + 1) * sizeof(uint32_t));
      out->count = 0;
      return GEOM_GRID_FULL;
    }
    total += (uint32_t)n;
    for (uint32_t z = r.z0; z <= r.z1; z++)
      for (uint32_t x = r.x0; x <= r.x1; x++) cell_start[z * cells + x + 1]++;
  }
  /* make each entry the end of its cell, then fill backward so it ends as the start */
  for (uint32_t c = 1; c <= num_cells; c++) cell_start[c] += cell_start[c - 1];
  for (uint32_t c = 0; c < num_cells; c++) cell_start[c] = cell_start[c + 1];
  for (uint32_t i = d->count; i-- > 0;) {
    Rect r = tri_rect(out, geom__tri_at(d->tris, d->stride, i));
    for (uint32_t z = r.z0; z <= r.z1; z++)
      for (uint32_t x = r.x0; x <= r.x1; x++) refs[--cell_start[z * cells + x]] = i;
  }
  out->num_refs = total;
  return GEOM_GRID_OK;
}

static int skipped(const GeomGrid* g, uint32_t ti, uint32_t skip_flags) {
  if (g->flags_offset == GEOM_GRID_NO_FLAGS || !skip_flags) return 0;
  uint32_t flags;
  memcpy(&flags, (const unsigned char*)g->tris + (size_t)ti * g->stride + g->flags_offset, sizeof flags);
  return (flags & skip_flags) != 0;
}

static int tri_meets_box(const GeomVec3* v, GeomVec3 lo, GeomVec3 hi) {
  return !(max3(v[0].x, v[1].x, v[2].x) < lo.x || min3(v[0].x, v[1].x, v[2].x) > hi.x ||
           max3(v[0].y, v[1].y, v[2].y) < lo.y || min3(v[0].y, v[1].y, v[2].y) > hi.y ||
           max3(v[0].z, v[1].z, v[2].z) < lo.z || min3(v[0].z, v[1].z, v[2].z) > hi.z);
}

static uint32_t umax(uint32_t a, uint32_t b) { return a > b ? a : b; }

uint32_t geom_grid_box(const GeomGrid* g, GeomVec3 lo, GeomVec3 hi, uint32_t skip_flags, uint32_t* out,
                       uint32_t cap) {
  if (!g || !g->count) return 0;
  Rect q = cells_over(g, lo.x, hi.x, lo.z, hi.z);
  uint32_t found = 0;
  for (uint32_t z = q.z0; z <= q.z1; z++) {
    for (uint32_t x = q.x0; x <= q.x1; x++) {
      uint32_t c = z * g->cells + x;
      for (uint32_t i = g->cell_start[c]; i < g->cell_start[c + 1]; i++) {
        uint32_t ti = g->refs[i];
        const GeomVec3* v = geom__tri_at(g->tris, g->stride, ti);
        /* Most entries miss the box, so that test comes first. The six compares are joined
         * with | rather than || so they make one branch that's nearly always taken; as six
         * branches they mispredict often. */
        float min_x = min3(v[0].x, v[1].x, v[2].x), min_z = min3(v[0].z, v[1].z, v[2].z);
        int miss = (int)(max3(v[0].x, v[1].x, v[2].x) < lo.x) | (int)(min_x > hi.x) |
                   (int)(max3(v[0].y, v[1].y, v[2].y) < lo.y) | (int)(min3(v[0].y, v[1].y, v[2].y) > hi.y) |
                   (int)(max3(v[0].z, v[1].z, v[2].z) < lo.z) | (int)(min_z > hi.z);
        if (miss) continue;
        /* The triangle's first cell in the box is (max(its x0, q.x0), max(its z0, q.z0)), and it
         * is listed here, so its x0 <= x and z0 <= z. In the box's first row that max is z
         * whatever its z0, and likewise in the first column, so only a later row or column
         * needs its first cell worked out. */
        if (z != q.z0 && cell_of(min_z, g->min_z, g->cells_per_z, g->cells) != z) continue;
        if (x != q.x0 && cell_of(min_x, g->min_x, g->cells_per_x, g->cells) != x) continue;
        if (skipped(g, ti, skip_flags)) continue;
        if (out && found < cap) out[found] = ti;
        found++;
      }
    }
  }
  return found;
}

/* ---- paths ---------------------------------------------------------------------------------- */

/* A moving sphere's path in cell coordinates, where cell (x, z) covers [x, x + 1) by [z, z + 1)
 * (the edge cells reaching on to infinity). The cells visited in each row are those the path's
 * stretch in that row, widened by the radius and a little more for rounding, lies over. */
typedef struct Path {
  float ax, az, bx, bz; /* the ends */
  float rx, rz;         /* the radius, padded */
  uint32_t z0, z1;      /* rows */
  GeomVec3 lo, hi;      /* the bounding box of the whole swept volume, in world space */
} Path;

static uint32_t clamp_cell(float c, uint32_t cells) {
  if (!(c > 0.0f)) return 0;
  if (c >= (float)cells) return cells - 1;
  return (uint32_t)c;
}

static int finite3(GeomVec3 v) { return v.x - v.x == 0.0f && v.y - v.y == 0.0f && v.z - v.z == 0.0f; }

static int path_init(const GeomGrid* g, GeomVec3 from, GeomVec3 to, float radius, Path* p) {
  if (!finite3(from) || !finite3(to) || !(radius - radius == 0.0f)) return 0;
  if (radius < 0.0f) radius = 0.0f;
  p->ax = (from.x - g->min_x) * g->cells_per_x;
  p->az = (from.z - g->min_z) * g->cells_per_z;
  p->bx = (to.x - g->min_x) * g->cells_per_x;
  p->bz = (to.z - g->min_z) * g->cells_per_z;
  /* rounding in the cell coordinates is far below a hundredth of a cell unless the path is
   * millions of cells from the grid; the relative term covers that */
  float big = fabsf(p->ax) + fabsf(p->az) + fabsf(p->bx) + fabsf(p->bz);
  float pad = 0.01f + big * 1e-6f;
  p->rx = radius * g->cells_per_x + pad;
  p->rz = radius * g->cells_per_z + pad;
  float zlo = p->az < p->bz ? p->az : p->bz, zhi = p->az < p->bz ? p->bz : p->az;
  p->z0 = clamp_cell(zlo - p->rz, g->cells);
  p->z1 = clamp_cell(zhi + p->rz, g->cells);
  GeomVec3 r3 = geom_v3(radius, radius, radius);
  p->lo = geom_v3_sub(geom_v3_min(from, to), r3);
  p->hi = geom_v3_add(geom_v3_max(from, to), r3);
  return 1;
}

/* The cells the path covers in row j, or 0 when it misses the row. */
static int path_row(const GeomGrid* g, const Path* p, uint32_t j, uint32_t* x0, uint32_t* x1) {
  if (j < p->z0 || j > p->z1) return 0;
  float lo = j == 0 ? -HUGE_VALF : (float)j - p->rz;
  float hi = j == g->cells - 1 ? HUGE_VALF : (float)(j + 1) + p->rz;
  float t0 = 0.0f, t1 = 1.0f;
  float dz = p->bz - p->az;
  if (dz == 0.0f) {
    if (!(p->az >= lo && p->az <= hi)) return 0;
  } else {
    float ta = (lo - p->az) / dz, tb = (hi - p->az) / dz;
    if (ta > tb) {
      float s = ta;
      ta = tb, tb = s;
    }
    if (ta > t0) t0 = ta;
    if (tb < t1) t1 = tb;
    if (!(t0 <= t1)) return 0;
  }
  float dx = p->bx - p->ax;
  float xa = p->ax + dx * t0, xb = p->ax + dx * t1;
  float xlo = xa < xb ? xa : xb, xhi = xa < xb ? xb : xa;
  *x0 = clamp_cell(xlo - p->rx, g->cells);
  *x1 = clamp_cell(xhi + p->rx, g->cells);
  return 1;
}

/* Whether (x, z) is the first cell of the path's, in visiting order, that is also one of the
 * triangle's. */
static int first_on_path(const GeomGrid* g, const Path* p, Rect t, uint32_t x, uint32_t z) {
  uint32_t a, b;
  for (uint32_t j = umax(t.z0, p->z0); j < z; j++) {
    if (path_row(g, p, j, &a, &b) && a <= t.x1 && b >= t.x0) return 0;
  }
  if (!path_row(g, p, z, &a, &b)) return 0;
  return x == umax(t.x0, a);
}

typedef int (*VisitFn)(void* ctx, uint32_t tri, const GeomVec3* v);

/* Calls fn for each triangle near the path, once each, in order; stops early when fn returns
 * nonzero. */
static void visit_path(const GeomGrid* g, const Path* p, uint32_t skip_flags, VisitFn fn, void* ctx) {
  for (uint32_t z = p->z0; z <= p->z1; z++) {
    uint32_t x0, x1;
    if (!path_row(g, p, z, &x0, &x1)) continue;
    for (uint32_t x = x0; x <= x1; x++) {
      uint32_t c = z * g->cells + x;
      for (uint32_t i = g->cell_start[c]; i < g->cell_start[c + 1]; i++) {
        uint32_t ti = g->refs[i];
        const GeomVec3* v = geom__tri_at(g->tris, g->stride, ti);
        Rect t = tri_rect(g, v);
        if (!first_on_path(g, p, t, x, z)) continue;
        if (skipped(g, ti, skip_flags) || !tri_meets_box(v, p->lo, p->hi)) continue;
        if (fn(ctx, ti, v)) return;
      }
    }
  }
}

typedef struct ListCtx {
  uint32_t* out;
  uint32_t cap, found;
} ListCtx;

static int list_visit(void* vctx, uint32_t ti, const GeomVec3* v) {
  ListCtx* c = (ListCtx*)vctx;
  (void)v;
  if (c->out && c->found < c->cap) c->out[c->found] = ti;
  c->found++;
  return 0;
}

uint32_t geom_grid_path(const GeomGrid* g, GeomVec3 from, GeomVec3 to, float radius, uint32_t skip_flags,
                        uint32_t* out, uint32_t cap) {
  Path p;
  if (!g || !g->count || !path_init(g, from, to, radius, &p)) return 0;
  ListCtx c;
  c.out = out, c.cap = cap, c.found = 0;
  visit_path(g, &p, skip_flags, list_visit, &c);
  return c.found;
}

typedef struct RayCtx {
  GeomVec3 from, to;
  float best;
  uint32_t best_tri;
  const GeomVec3* best_v;
} RayCtx;

static int ray_visit(void* vctx, uint32_t ti, const GeomVec3* v) {
  RayCtx* c = (RayCtx*)vctx;
  GeomTri t;
  t.v[0] = v[0], t.v[1] = v[1], t.v[2] = v[2];
  float d;
  if (geom_segment_tri(c->from, c->to, &t, 0, &d) && d < c->best) {
    c->best = d;
    c->best_tri = ti;
    c->best_v = v;
  }
  return 0;
}

int geom_grid_ray(const GeomGrid* g, GeomVec3 from, GeomVec3 to, uint32_t skip_flags, GeomGridRayHit* out) {
  Path p;
  if (!g || !g->count || !path_init(g, from, to, 0.0f, &p)) return 0;
  RayCtx c;
  c.from = from, c.to = to, c.best = 2.0f, c.best_tri = 0, c.best_v = NULL;
  visit_path(g, &p, skip_flags, ray_visit, &c);
  if (!c.best_v) return 0;
  if (out) {
    /* the normal as world.c works it out, dividing by the length */
    const GeomVec3* v = c.best_v;
    GeomVec3 n = geom_v3_cross(geom_v3_sub(v[1], v[0]), geom_v3_sub(v[2], v[0]));
    float len = sqrtf(geom_v3_dot(n, n));
    if (len > 0.0f) n.x /= len, n.y /= len, n.z /= len;
    GeomVec3 dir = geom_v3_sub(to, from);
    out->back = geom_v3_dot(n, dir) > 0.0f;
    if (out->back) n = geom_v3_neg(n);
    out->t = c.best;
    out->point = geom_v3(from.x + dir.x * c.best, from.y + dir.y * c.best, from.z + dir.z * c.best);
    out->normal = n;
    out->tri = c.best_tri;
    out->reserved[0] = out->reserved[1] = out->reserved[2] = 0;
  }
  return 1;
}

typedef struct SweepVisit {
  GeomSweepCtx s;
  GeomSweepHit best;
  int found;
} SweepVisit;

static int sweep_visit(void* vctx, uint32_t ti, const GeomVec3* v) {
  SweepVisit* c = (SweepVisit*)vctx;
  GeomSweepHit h;
  if (!geom__sweep_tri(&c->s, v, &h)) return 0;
  if (!c->found || h.t < c->best.t) {
    c->best = h;
    c->best.tri = ti;
    c->best.reserved[0] = c->best.reserved[1] = 0;
    c->found = 1;
  }
  return c->best.t == 0.0f;
}

int geom_grid_sweep_sphere(const GeomGrid* g, GeomVec3 center, float radius, GeomVec3 move, uint32_t skip_flags,
                           GeomSweepHit* out) {
  Path p;
  if (!g || !g->count || !path_init(g, center, geom_v3_add(center, move), radius, &p)) return 0;
  SweepVisit c;
  memset(&c, 0, sizeof c);
  geom__sweep_init(&c.s, center, radius, move);
  visit_path(g, &p, skip_flags, sweep_visit, &c);
  if (c.found && out) *out = c.best;
  return c.found;
}
