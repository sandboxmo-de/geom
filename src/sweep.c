/* Sphere sweeps. See geom/sweep.h.
 *
 * Against one triangle, after checking whether the sphere starts out touching it, this is the
 * usual three-stage test (Ericson, Real-Time Collision Detection 5.5.6; the edge quadratic is
 * the one Fauerby's "Improved Collision detection and Response" writes out):
 *   - the face: when the sphere starts clear of the triangle's plane, the moment it reaches
 *     the plane. If the point where it touches the plane is inside the triangle, that's the
 *     first contact and nothing else needs testing.
 *   - each edge: the moment the center comes within the radius of the edge's line, kept when
 *     the nearest point of the line is between the edge's ends.
 *   - each corner: the moment the center comes within the radius of it.
 * Everything is done relative to the sphere's starting center, which keeps the numbers small
 * when the level is far from the origin. */
#include "internal.h"

#include "geom/query.h"
#include "geom/vec.h"

#include <math.h>

void geom__sweep_init(GeomSweepCtx* s, GeomVec3 center, float radius, GeomVec3 move) {
  s->center = center;
  s->radius = radius;
  s->move = move;
  s->move_sq = geom_v3_dot(move, move);
  GeomAabb a = geom_aabb_from_sphere(center, radius);
  GeomAabb b = geom_aabb_from_sphere(geom_v3_add(center, move), radius);
  s->box = geom_aabb_union(a, b);
}

static int is_zero(GeomVec3 v) { return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f; }

/* A unit normal from the contact toward the center that can't come out as NaN or zero. */
static GeomVec3 contact_normal(GeomVec3 to_center, GeomVec3 tri_normal, GeomVec3 move) {
  GeomVec3 n = geom_v3_normalize(to_center);
  if (!is_zero(n)) return n;
  if (!is_zero(tri_normal)) {
    /* the side the sphere came from */
    return geom_v3_dot(tri_normal, move) > 0.0f ? geom_v3_neg(tri_normal) : tri_normal;
  }
  return geom_v3_normalize_or(geom_v3_neg(move), geom_v3(0.0f, 1.0f, 0.0f));
}

/* The smaller root of a t^2 + 2 bh t + c = 0 when the sphere is approaching (bh < 0) and
 * starts outside (c > 0); -1 when there's none. */
static float first_root(float a, float bh, float c) {
  if (!(a > 0.0f) || !(bh < 0.0f) || !(c > 0.0f)) return -1.0f;
  float disc = bh * bh - a * c;
  if (!(disc >= 0.0f)) return -1.0f;
  return (-bh - sqrtf(disc)) / a;
}

int geom__sweep_tri(const GeomSweepCtx* s, const GeomVec3* w, GeomSweepHit* out) {
  /* quick rejection by boxes; the comparisons are written so a NaN corner rejects too */
  for (int axis = 0; axis < 3; axis++) {
    const float* lo = &s->box.min.x;
    const float* hi = &s->box.max.x;
    float a = (&w[0].x)[axis], b = (&w[1].x)[axis], c = (&w[2].x)[axis];
    float mn = a < b ? (a < c ? a : c) : (b < c ? b : c);
    float mx = a > b ? (a > c ? a : c) : (b > c ? b : c);
    if (!(a == a && b == b && c == c && mn <= hi[axis] && mx >= lo[axis])) return 0;
  }

  const float r = s->radius;
  const GeomVec3 m = s->move;
  GeomTri tri;
  for (int i = 0; i < 3; i++) tri.v[i] = geom_v3_sub(w[i], s->center);
  const GeomVec3* v = tri.v;
  GeomVec3 n = geom_tri_normal(&tri);

  /* does it start out touching? */
  GeomVec3 q = geom_closest_point_tri(geom_v3_zero(), &tri);
  float dist_sq = geom_v3_dot(q, q);
  if (dist_sq <= r * r) {
    GeomVec3 to_center = geom_v3_neg(q);
    if (dist_sq > 0.0f && s->move_sq > 0.0f && !(geom_v3_dot(m, to_center) < 0.0f)) return 0;
    out->t = 0.0f;
    out->point = geom_v3_add(q, s->center);
    out->normal = contact_normal(to_center, n, m);
    out->feature = GEOM_FEATURE_FACE;
    out->started_inside = 1;
    return 1;
  }
  if (!(s->move_sq > 0.0f)) return 0;

  /* the face */
  if (!is_zero(n)) {
    float d0 = -geom_v3_dot(n, v[0]); /* the center's signed distance from the plane */
    float ad0 = d0 < 0.0f ? -d0 : d0;
    if (ad0 > r) {
      float side = d0 > 0.0f ? 1.0f : -1.0f;
      float approach = -side * geom_v3_dot(n, m);
      if (approach > 0.0f) {
        float t = (ad0 - r) / approach;
        if (t <= 1.0f) {
          GeomVec3 p = geom_v3_sub(geom_v3_scale(m, t), geom_v3_scale(n, side * r));
          int inside = 1;
          for (int i = 0; i < 3 && inside; i++) {
            GeomVec3 e = geom_v3_sub(v[(i + 1) % 3], v[i]);
            if (geom_v3_dot(geom_v3_cross(e, geom_v3_sub(p, v[i])), n) < 0.0f) inside = 0;
          }
          if (inside) {
            out->t = t;
            out->point = geom_v3_add(p, s->center);
            out->normal = geom_v3_scale(n, side);
            out->feature = GEOM_FEATURE_FACE;
            out->started_inside = 0;
            return 1;
          }
        }
      }
    }
  }

  float best = 2.0f;
  GeomVec3 best_point = geom_v3_zero();
  uint8_t best_feature = 0;

  /* the edges: with d the center relative to the edge's start, the squared distance from the
   * center at time t to the edge's line, times |e|^2, is |e x (d + t m)|^2 */
  for (int i = 0; i < 3; i++) {
    GeomVec3 a = v[i];
    GeomVec3 e = geom_v3_sub(v[(i + 1) % 3], a);
    float ee = geom_v3_dot(e, e);
    if (!(ee > 0.0f)) continue;
    GeomVec3 d = geom_v3_neg(a);
    GeomVec3 ed = geom_v3_cross(e, d), em = geom_v3_cross(e, m);
    float t = first_root(geom_v3_dot(em, em), geom_v3_dot(ed, em), geom_v3_dot(ed, ed) - r * r * ee);
    if (!(t >= 0.0f && t <= 1.0f && t < best)) continue;
    float f = (geom_v3_dot(d, e) + t * geom_v3_dot(m, e)) / ee;
    if (!(f >= 0.0f && f <= 1.0f)) continue;
    best = t;
    best_point = geom_v3_add_scaled(a, e, f);
    best_feature = (uint8_t)(GEOM_FEATURE_EDGE0 + (unsigned)i);
  }

  /* the corners: |t m - v|^2 = r^2 */
  for (int i = 0; i < 3; i++) {
    float t = first_root(s->move_sq, -geom_v3_dot(m, v[i]), geom_v3_dot(v[i], v[i]) - r * r);
    if (!(t >= 0.0f && t <= 1.0f && t < best)) continue;
    best = t;
    best_point = v[i];
    best_feature = (uint8_t)(GEOM_FEATURE_VERTEX0 + (unsigned)i);
  }

  if (!(best <= 1.0f)) return 0;
  out->t = best;
  out->point = geom_v3_add(best_point, s->center);
  out->normal = contact_normal(geom_v3_sub(geom_v3_scale(m, best), best_point), n, m);
  out->feature = best_feature;
  out->started_inside = 0;
  return 1;
}

int geom_sweep_sphere_tri(GeomVec3 center, float radius, GeomVec3 move, const GeomTri* tri, GeomSweepHit* out) {
  GeomSweepCtx s;
  geom__sweep_init(&s, center, radius, move);
  GeomSweepHit h;
  if (!geom__sweep_tri(&s, tri->v, &h)) return 0;
  h.tri = 0;
  h.reserved[0] = h.reserved[1] = 0;
  if (out) *out = h;
  return 1;
}

/* Keeps the earliest hit; a later one at the same t doesn't replace it. Returns 1 when the
 * search can stop, which is once something is hit at t = 0. */
static int keep(GeomSweepHit* best, int* found, const GeomSweepHit* h, uint32_t tri) {
  if (!*found || h->t < best->t) {
    *best = *h;
    best->tri = tri;
    best->reserved[0] = best->reserved[1] = 0;
    *found = 1;
  }
  return best->t == 0.0f;
}

int geom_sweep_sphere_list(GeomVec3 center, float radius, GeomVec3 move, const void* tris, size_t stride,
                           const uint32_t* list, uint32_t count, GeomSweepHit* out) {
  GeomSweepCtx s;
  geom__sweep_init(&s, center, radius, move);
  GeomSweepHit best, h;
  int found = 0;
  for (uint32_t i = 0; i < count; i++) {
    uint32_t ti = list ? list[i] : i;
    if (geom__sweep_tri(&s, geom__tri_at(tris, stride, ti), &h) && keep(&best, &found, &h, ti)) break;
  }
  if (found && out) *out = best;
  return found;
}

int geom_sweep_sphere_tris(GeomVec3 center, float radius, GeomVec3 move, const GeomTri* tris, uint32_t count,
                           GeomSweepHit* out) {
  return geom_sweep_sphere_list(center, radius, move, tris, sizeof(GeomTri), NULL, count, out);
}

int geom_sweep_sphere_mesh(GeomVec3 center, float radius, GeomVec3 move, const GeomVec3* verts,
                           const uint32_t* indices, uint32_t tri_count, GeomSweepHit* out) {
  GeomSweepCtx s;
  geom__sweep_init(&s, center, radius, move);
  GeomSweepHit best, h;
  int found = 0;
  for (uint32_t i = 0; i < tri_count; i++) {
    GeomVec3 v[3];
    v[0] = verts[indices[3 * i]], v[1] = verts[indices[3 * i + 1]], v[2] = verts[indices[3 * i + 2]];
    if (geom__sweep_tri(&s, v, &h) && keep(&best, &found, &h, i)) break;
  }
  if (found && out) *out = best;
  return found;
}

int geom_sweep_sphere_sphere(GeomVec3 ca, float ra, GeomVec3 ma, GeomVec3 cb, float rb, GeomVec3 mb,
                             GeomSweepHit* out) {
  GeomVec3 d = geom_v3_sub(ca, cb);
  GeomVec3 m = geom_v3_sub(ma, mb);
  float R = ra + rb;
  float c = geom_v3_dot(d, d) - R * R;
  float mm = geom_v3_dot(m, m);
  float bh = geom_v3_dot(m, d);
  float t;
  int inside = 0;
  if (c <= 0.0f) {
    /* touching or overlapping already: a hit unless they're moving apart */
    if (mm > 0.0f && geom_v3_dot(d, d) > 0.0f && !(bh < 0.0f)) return 0;
    t = 0.0f;
    inside = 1;
  } else {
    t = first_root(mm, bh, c);
    if (!(t >= 0.0f && t <= 1.0f)) return 0;
  }
  if (out) {
    GeomVec3 a_t = geom_v3_add_scaled(ca, ma, t), b_t = geom_v3_add_scaled(cb, mb, t);
    GeomVec3 n = geom_v3_normalize(geom_v3_sub(a_t, b_t));
    if (is_zero(n)) n = geom_v3_normalize_or(geom_v3_neg(m), geom_v3(0.0f, 1.0f, 0.0f));
    out->t = t;
    out->normal = n;
    out->point = geom_v3_add_scaled(b_t, n, rb);
    out->tri = 0;
    out->feature = (uint8_t)GEOM_FEATURE_SPHERE;
    out->started_inside = (uint8_t)inside;
    out->reserved[0] = out->reserved[1] = 0;
  }
  return 1;
}
