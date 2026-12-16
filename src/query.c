/* Static shape tests. See geom/query.h. */
#include "geom/query.h"

#include "geom/shapes.h"
#include "geom/vec.h"

/* Moller-Trumbore with t limited to [0, t_max]. The determinant tolerance is the framework's
 * world.c's, an absolute 1e-12. */
static int ray_tri_core(GeomVec3 from, GeomVec3 dir, const GeomTri* t, int cull_back, float t_max, float* out_t) {
  GeomVec3 e1 = geom_v3_sub(t->v[1], t->v[0]);
  GeomVec3 e2 = geom_v3_sub(t->v[2], t->v[0]);
  GeomVec3 p = geom_v3_cross(dir, e2);
  float det = geom_v3_dot(e1, p);
  if (cull_back) {
    if (!(det >= 1e-12f)) return 0;
  } else if (!(det <= -1e-12f || det >= 1e-12f)) {
    return 0;
  }
  float inv = 1.0f / det;
  GeomVec3 s = geom_v3_sub(from, t->v[0]);
  float u = geom_v3_dot(s, p) * inv;
  if (u < 0.0f || u > 1.0f) return 0;
  GeomVec3 q = geom_v3_cross(s, e1);
  float v = geom_v3_dot(dir, q) * inv;
  if (v < 0.0f || u + v > 1.0f) return 0;
  float d = geom_v3_dot(e2, q) * inv;
  if (!(d >= 0.0f && d <= t_max)) return 0;
  if (out_t) *out_t = d;
  return 1;
}

int geom_ray_tri(const GeomRay* ray, const GeomTri* tri, int cull_back, float* out_t) {
  return ray_tri_core(ray->origin, ray->dir, tri, cull_back, 3.4028235e38f, out_t);
}

int geom_segment_tri(GeomVec3 from, GeomVec3 to, const GeomTri* tri, int cull_back, float* out_t) {
  return ray_tri_core(from, geom_v3_sub(to, from), tri, cull_back, 1.0f, out_t);
}

static int ray_aabb_core(GeomVec3 o, GeomVec3 d, const GeomAabb* box, float t_max, float* out_t) {
  float tmin = 0.0f, tmax = t_max;
  const float* op = &o.x;
  const float* dp = &d.x;
  const float* lo = &box->min.x;
  const float* hi = &box->max.x;
  for (int i = 0; i < 3; i++) {
    if (dp[i] == 0.0f) {
      if (!(op[i] >= lo[i] && op[i] <= hi[i])) return 0;
      continue;
    }
    float inv = 1.0f / dp[i];
    float t1 = (lo[i] - op[i]) * inv, t2 = (hi[i] - op[i]) * inv;
    if (t1 > t2) {
      float s = t1;
      t1 = t2, t2 = s;
    }
    if (t1 > tmin) tmin = t1;
    if (t2 < tmax) tmax = t2;
    /* also false when a NaN got in */
    if (!(tmin <= tmax)) return 0;
  }
  if (out_t) *out_t = tmin;
  return 1;
}

int geom_ray_aabb(const GeomRay* ray, const GeomAabb* box, float* out_t) {
  return ray_aabb_core(ray->origin, ray->dir, box, 3.4028235e38f, out_t);
}

int geom_segment_aabb(GeomVec3 from, GeomVec3 to, const GeomAabb* box, float* out_t) {
  return ray_aabb_core(from, geom_v3_sub(to, from), box, 1.0f, out_t);
}

static GeomVec3 closest_on_edges(GeomVec3 p, const GeomTri* t) {
  GeomVec3 best = geom_segment_closest_point(geom_segment(t->v[0], t->v[1]), p, NULL);
  float best_d = geom_v3_dist_sq(best, p);
  for (int i = 1; i < 3; i++) {
    GeomVec3 q = geom_segment_closest_point(geom_segment(t->v[i], t->v[(i + 1) % 3]), p, NULL);
    float d = geom_v3_dist_sq(q, p);
    if (d < best_d) best = q, best_d = d;
  }
  return best;
}

GeomVec3 geom_closest_point_tri(GeomVec3 p, const GeomTri* t) {
  if (geom_tri_is_degenerate(t)) return closest_on_edges(p, t);
  GeomVec3 a = t->v[0], b = t->v[1], c = t->v[2];
  GeomVec3 ab = geom_v3_sub(b, a), ac = geom_v3_sub(c, a), ap = geom_v3_sub(p, a);
  float d1 = geom_v3_dot(ab, ap), d2 = geom_v3_dot(ac, ap);
  if (d1 <= 0.0f && d2 <= 0.0f) return a;

  GeomVec3 bp = geom_v3_sub(p, b);
  float d3 = geom_v3_dot(ab, bp), d4 = geom_v3_dot(ac, bp);
  if (d3 >= 0.0f && d4 <= d3) return b;

  float vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return geom_v3_add_scaled(a, ab, d1 / (d1 - d3));

  GeomVec3 cp = geom_v3_sub(p, c);
  float d5 = geom_v3_dot(ab, cp), d6 = geom_v3_dot(ac, cp);
  if (d6 >= 0.0f && d5 <= d6) return c;

  float vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return geom_v3_add_scaled(a, ac, d2 / (d2 - d6));

  float va = d3 * d6 - d5 * d4;
  if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
    return geom_v3_add_scaled(b, geom_v3_sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6)));
  }

  float sum = va + vb + vc;
  if (!(sum > 0.0f)) return closest_on_edges(p, t);
  float denom = 1.0f / sum;
  return geom_v3_add(a, geom_v3_add(geom_v3_scale(ab, vb * denom), geom_v3_scale(ac, vc * denom)));
}

int geom_sphere_tri(const GeomSphere* s, const GeomTri* t, GeomContact* out) {
  GeomVec3 q = geom_closest_point_tri(s->center, t);
  GeomVec3 d = geom_v3_sub(s->center, q);
  float dist_sq = geom_v3_dot(d, d);
  if (!(dist_sq <= s->radius * s->radius)) return 0;
  if (out) {
    GeomVec3 n = geom_tri_normal(t);
    if (n.x == 0.0f && n.y == 0.0f && n.z == 0.0f) n = geom_v3(0.0f, 1.0f, 0.0f);
    out->point = q;
    out->normal = geom_v3_normalize_or(d, n);
    out->depth = s->radius - geom_v3_len(d);
    if (out->depth < 0.0f) out->depth = 0.0f;
  }
  return 1;
}
