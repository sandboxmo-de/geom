/* Collide and slide. See geom/slide.h.
 *
 * The sphere is swept with its radius grown by the skin, and stopped a margin of half a skin
 * before it touches. Moving along a surface then has the margin to absorb rounding, and doesn't
 * hit that surface again.
 *
 * Every surface hit during the call stays as a constraint dot(v, n) >= 0. The directions that meet
 * all of them form a convex cone, and each new direction is the original move, scaled to what's
 * left of it, projected onto that cone. Projecting onto a convex cone never lengthens a vector or
 * turns it more than 90 degrees, and that's where the header's guarantees on length and direction
 * come from. The projection is the vector itself when it's inside the cone, and otherwise lies on
 * one plane, on the line where two planes meet, or at the tip, so trying each of those finds it.
 *
 * A sweep that reports no hit can't get closer to a triangle than it was: the distance to a convex
 * shape along a line is a convex function, so when it doesn't fall at the start it never does. */
#include "geom/slide.h"

#include "geom/vec.h"

#include <string.h>

/* The most constraints kept in a call; a wall takes two with GEOM_SLIDE_VERTICAL_WALLS. */
#define MAX_PLANES 16

/* How far a direction may lead into a constraint, next to the length of the wanted move. Covers
 * the rounding in the line between two nearly parallel planes. */
#define INTO_TOLERANCE 1e-3f

typedef struct Plane {
  GeomVec3 n;
  float lack; /* how much of the margin is missing, or 0 or less */
} Plane;

typedef struct Planes {
  Plane p[MAX_PLANES];
  int count;
} Planes;

static int finite_f(float f) { return f - f == 0.0f; }
static int finite_v(GeomVec3 v) { return finite_f(v.x) && finite_f(v.y) && finite_f(v.z); }
static int is_zero(GeomVec3 v) { return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f; }

/* Returns 0 when there's no room. A repeated normal only updates what's missing. */
static int add_plane(Planes* ps, GeomVec3 n, float lack) {
  for (int i = 0; i < ps->count; i++) {
    if (geom_v3_equal(ps->p[i].n, n)) {
      if (lack > ps->p[i].lack) ps->p[i].lack = lack;
      return 1;
    }
  }
  if (ps->count == MAX_PLANES) return 0;
  ps->p[ps->count].n = n;
  ps->p[ps->count].lack = lack;
  ps->count++;
  return 1;
}

/* Takes v as the answer so far when it meets every constraint and is longer than the one before.
 * All candidates are perpendicular projections of the same vector, so the longest is the
 * nearest to it. */
static void consider(const Planes* ps, GeomVec3 v, float into, GeomVec3* best, float* best_sq) {
  float sq = geom_v3_dot(v, v);
  if (!(sq > *best_sq)) return;
  for (int i = 0; i < ps->count; i++)
    if (!(geom_v3_dot(v, ps->p[i].n) >= -into)) return;
  *best = v;
  *best_sq = sq;
}

/* w projected onto the directions that lead into none of the planes. One plane is enough whenever
 * its candidate meets every constraint. The lines are tried only after that, since they're
 * slower and the line between two nearly parallel planes isn't exact. */
static GeomVec3 project(const Planes* ps, GeomVec3 w) {
  float into = geom_v3_len(w) * INTO_TOLERANCE;
  GeomVec3 best = geom_v3_zero();
  float best_sq = 0.0f;
  consider(ps, w, into, &best, &best_sq);
  if (best_sq > 0.0f) return best;
  for (int i = 0; i < ps->count; i++) {
    GeomVec3 n = ps->p[i].n;
    consider(ps, geom_v3_add_scaled(w, n, -geom_v3_dot(w, n)), into, &best, &best_sq);
  }
  if (best_sq > 0.0f) return best;
  for (int i = 0; i < ps->count; i++) {
    for (int j = i + 1; j < ps->count; j++) {
      GeomVec3 e = geom_v3_normalize(geom_v3_cross(ps->p[i].n, ps->p[j].n));
      consider(ps, geom_v3_scale(e, geom_v3_dot(w, e)), into, &best, &best_sq);
    }
  }
  return best;
}

/* Tilts v away from the planes the sphere is too close to, by at most 1/64 of the distance and no
 * further than it takes. The tilt gets smaller as v turns away from w, and the result is cut
 * to w's length, so v still doesn't exceed w or go back against it. */
static GeomVec3 ease_out(const Planes* ps, GeomVec3 v, GeomVec3 w) {
  float vv = geom_v3_dot(v, v), ww = geom_v3_dot(w, w);
  float most = vv / geom_v3_len(w) * (1.0f / 64.0f);
  GeomVec3 r = v;
  for (int i = 0; i < ps->count; i++) {
    float lack = ps->p[i].lack;
    if (lack > 0.0f) r = geom_v3_add_scaled(r, ps->p[i].n, lack < most ? lack : most);
  }
  float rr = geom_v3_dot(r, r);
  if (rr > ww) r = geom_v3_scale(r, geom_v3_len(w) / geom_v3_len(r));
  return geom_v3_dot(r, w) >= 0.0f ? r : v;
}

typedef struct Settings {
  GeomVec3 up;
  float floor_cos, ceiling_cos, skin;
  uint32_t flags, max_sweeps;
} Settings;

static Settings settings(const GeomSlideParams* params) {
  GeomSlideParams p;
  memset(&p, 0, sizeof p);
  if (params) {
    size_t size = params->struct_size;
    if (size == 0 || size > sizeof p) size = sizeof p;
    memcpy(&p, params, size);
  }
  Settings s;
  s.up = geom_v3_normalize_or(p.up, geom_v3(0.0f, 1.0f, 0.0f));
  s.floor_cos = finite_f(p.floor_cos) && p.floor_cos != 0.0f ? p.floor_cos : GEOM_SLIDE_DEFAULT_FLOOR_COS;
  s.ceiling_cos = finite_f(p.ceiling_cos) && p.ceiling_cos != 0.0f ? p.ceiling_cos : GEOM_SLIDE_DEFAULT_CEILING_COS;
  s.skin = finite_f(p.skin) && p.skin > 0.0f ? p.skin : GEOM_SLIDE_DEFAULT_SKIN;
  s.flags = p.flags;
  s.max_sweeps = p.max_sweeps ? p.max_sweeps : GEOM_SLIDE_DEFAULT_SWEEPS;
  return s;
}

/* Adds a hit to the result and the caller's list, and returns its kind. */
static uint32_t record(const Settings* s, const GeomSweepHit* h, GeomVec3 center, GeomSlideContact* contacts,
                       uint32_t cap, GeomSlideResult* res) {
  float c = geom_v3_dot(h->normal, s->up);
  GeomSlideContact k;
  k.hit = *h;
  k.center = center;
  k.kind = c >= s->floor_cos ? GEOM_SLIDE_FLOOR : c <= s->ceiling_cos ? GEOM_SLIDE_CEILING : GEOM_SLIDE_WALL;
  if (k.kind == GEOM_SLIDE_FLOOR &&
      (!(res->touched & GEOM_SLIDE_FLOOR) || c > geom_v3_dot(res->floor.hit.normal, s->up)))
    res->floor = k;
  res->touched |= k.kind;
  if (res->num_contacts < cap) contacts[res->num_contacts] = k;
  res->num_contacts++;
  return k.kind;
}

uint32_t geom_slide_sphere(const GeomSlideParams* params, GeomVec3 center, float radius, GeomVec3 move,
                           GeomSlideSweepFn sweep, void* user, GeomSlideContact* contacts, uint32_t cap,
                           GeomSlideResult* out) {
  const Settings s = settings(params);
  GeomSlideResult res;
  memset(&res, 0, sizeof res);
  res.center = center;
  const float move_len = geom_v3_len(move);
  if (!finite_v(center) || !finite_f(move_len) || !finite_f(radius) || !(radius >= 0.0f)) {
    if (out) *out = res;
    return 0;
  }

  GeomSweepHit h;
  if (move_len == 0.0f) {
    memset(&h, 0, sizeof h);
    res.sweeps = 1;
    if (sweep(user, center, radius + 2.0f * s.skin, geom_v3_zero(), &h) && finite_v(h.normal) && !is_zero(h.normal))
      record(&s, &h, center, contacts, cap, &res);
    if (out) *out = res;
    return res.num_contacts;
  }

  const float margin = s.skin * 0.5f;
  Planes ps;
  ps.count = 0;
  GeomVec3 v = move;
  float rest = 1.0f; /* the fraction of the move still to make */
  while (res.sweeps < s.max_sweeps) {
    memset(&h, 0, sizeof h);
    res.sweeps++;
    if (!sweep(user, res.center, radius + s.skin, v, &h)) {
      res.center = geom_v3_add(res.center, v);
      break;
    }
    if (!finite_v(h.normal) || is_zero(h.normal)) break;
    float t = h.t > 0.0f ? (h.t < 1.0f ? h.t : 1.0f) : 0.0f;
    uint32_t kind = record(&s, &h, geom_v3_add_scaled(res.center, v, t), contacts, cap, &res);

    /* Stop where the plane through the contact is still the margin away. */
    float len = geom_v3_len(v);
    float go = len * t, lack = 0.0f;
    float toward = -geom_v3_dot(v, h.normal) / len;
    if (toward > 0.0f) {
      lack = margin - go * toward;
      go -= margin / toward;
    }
    /* A step this small is what's left over from rounding when the sphere is already at rest. */
    if (!(go > margin * (1.0f / 32.0f))) go = 0.0f;
    float f = go / len;
    if (f > 0.0f) {
      res.center = geom_v3_add_scaled(res.center, v, f);
      rest *= 1.0f - f;
      for (int i = 0; i < ps.count; i++) ps.p[i].lack -= f * geom_v3_dot(v, ps.p[i].n);
    }

    if (kind == GEOM_SLIDE_WALL && (s.flags & GEOM_SLIDE_VERTICAL_WALLS)) {
      /* The upright plane keeps the slide level. The wall's own plane is needed as well, for a
       * rise or a fall that runs into it. */
      GeomVec3 upright =
          geom_v3_normalize(geom_v3_add_scaled(h.normal, s.up, -geom_v3_dot(h.normal, s.up)));
      if (!is_zero(upright) && !add_plane(&ps, upright, lack)) break;
      if (!add_plane(&ps, h.normal, 0.0f)) break;
    } else if (!add_plane(&ps, h.normal, lack)) {
      break;
    }

    GeomVec3 w = geom_v3_scale(move, rest);
    v = project(&ps, w);
    /* Less than this is rounding, or too little to matter. */
    if (!(geom_v3_dot(v, v) > 1e-8f * geom_v3_dot(w, w))) break;
    v = ease_out(&ps, v, w);
  }

  res.moved = geom_v3_sub(res.center, center);
  res.left = geom_v3_sub(move, res.moved);
  if (out) *out = res;
  return res.num_contacts;
}
