/* Shapes. See geom/shapes.h. */
#include "geom/shapes.h"

#include "geom/vec.h"

GeomAabb geom_aabb(GeomVec3 min, GeomVec3 max) {
  GeomAabb b;
  b.min = min, b.max = max;
  return b;
}

GeomAabb geom_aabb_empty(void) {
  return geom_aabb(geom_v3(3.4028235e38f, 3.4028235e38f, 3.4028235e38f),
                   geom_v3(-3.4028235e38f, -3.4028235e38f, -3.4028235e38f));
}

GeomAabb geom_aabb_add_point(GeomAabb box, GeomVec3 p) {
  return geom_aabb(geom_v3_min(box.min, p), geom_v3_max(box.max, p));
}

GeomAabb geom_aabb_from_points(const GeomVec3* points, uint32_t count) {
  GeomAabb b = geom_aabb_empty();
  for (uint32_t i = 0; i < count; i++) b = geom_aabb_add_point(b, points[i]);
  return b;
}

GeomAabb geom_aabb_from_tri(const GeomTri* tri) { return geom_aabb_from_points(tri->v, 3); }

GeomAabb geom_aabb_from_sphere(GeomVec3 c, float r) {
  return geom_aabb(geom_v3(c.x - r, c.y - r, c.z - r), geom_v3(c.x + r, c.y + r, c.z + r));
}

GeomAabb geom_aabb_union(GeomAabb a, GeomAabb b) {
  return geom_aabb(geom_v3_min(a.min, b.min), geom_v3_max(a.max, b.max));
}

GeomAabb geom_aabb_expand(GeomAabb box, float r) {
  return geom_aabb(geom_v3(box.min.x - r, box.min.y - r, box.min.z - r),
                   geom_v3(box.max.x + r, box.max.y + r, box.max.z + r));
}

GeomVec3 geom_aabb_center(GeomAabb box) { return geom_v3_scale(geom_v3_add(box.min, box.max), 0.5f); }

int geom_aabb_overlap(GeomAabb a, GeomAabb b) {
  return a.min.x <= b.max.x && b.min.x <= a.max.x && a.min.y <= b.max.y && b.min.y <= a.max.y &&
         a.min.z <= b.max.z && b.min.z <= a.max.z;
}

int geom_aabb_contains_point(GeomAabb b, GeomVec3 p) {
  return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z &&
         p.z <= b.max.z;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

GeomVec3 geom_aabb_closest_point(GeomAabb b, GeomVec3 p) {
  return geom_v3(clampf(p.x, b.min.x, b.max.x), clampf(p.y, b.min.y, b.max.y), clampf(p.z, b.min.z, b.max.z));
}

GeomSphere geom_sphere(GeomVec3 center, float radius) {
  GeomSphere s;
  s.center = center, s.radius = radius;
  return s;
}

int geom_sphere_overlap(GeomSphere a, GeomSphere b) {
  float r = a.radius + b.radius;
  return geom_v3_dist_sq(a.center, b.center) <= r * r;
}

int geom_sphere_aabb_overlap(GeomSphere s, GeomAabb box) {
  return geom_v3_dist_sq(geom_aabb_closest_point(box, s.center), s.center) <= s.radius * s.radius;
}

int geom_plane_from_points(GeomVec3 a, GeomVec3 b, GeomVec3 c, GeomPlane* out) {
  GeomTri t = geom_tri(a, b, c);
  GeomVec3 n = geom_tri_normal(&t);
  out->normal = n;
  out->d = geom_v3_dot(n, a);
  return !(n.x == 0.0f && n.y == 0.0f && n.z == 0.0f);
}

GeomPlane geom_plane_from_normal_point(GeomVec3 normal, GeomVec3 p) {
  GeomPlane pl;
  pl.normal = geom_v3_normalize(normal);
  pl.d = geom_v3_dot(pl.normal, p);
  return pl;
}

float geom_plane_distance(GeomPlane plane, GeomVec3 p) { return geom_v3_dot(plane.normal, p) - plane.d; }

GeomVec3 geom_plane_project(GeomPlane plane, GeomVec3 p) {
  return geom_v3_sub(p, geom_v3_scale(plane.normal, geom_plane_distance(plane, p)));
}

GeomTri geom_tri(GeomVec3 a, GeomVec3 b, GeomVec3 c) {
  GeomTri t;
  t.v[0] = a, t.v[1] = b, t.v[2] = c;
  return t;
}

GeomVec3 geom_tri_cross(const GeomTri* t) {
  return geom_v3_cross(geom_v3_sub(t->v[1], t->v[0]), geom_v3_sub(t->v[2], t->v[0]));
}

int geom_tri_is_degenerate(const GeomTri* t) {
  GeomVec3 e0 = geom_v3_sub(t->v[1], t->v[0]), e1 = geom_v3_sub(t->v[2], t->v[0]);
  GeomVec3 e2 = geom_v3_sub(t->v[2], t->v[1]);
  float l0 = geom_v3_len_sq(e0), l1 = geom_v3_len_sq(e1), l2 = geom_v3_len_sq(e2);
  float c = geom_v3_len_sq(geom_v3_cross(e0, e1));
  /* |cross|^2 is the product of two edges' squared lengths times the squared sine of the angle
   * between them. The smallest angle is between the two longest edges, so dividing by their
   * product gives the smallest sine. The test is false for NaN, which counts as degenerate. */
  float longest_two = l0 <= l1 && l0 <= l2 ? l1 * l2 : l1 <= l2 ? l0 * l2 : l0 * l1;
  return !(c > 1e-12f * longest_two && c > 1e-30f);
}

GeomVec3 geom_tri_normal(const GeomTri* t) {
  if (geom_tri_is_degenerate(t)) return geom_v3_zero();
  return geom_v3_normalize(geom_tri_cross(t));
}

GeomVec3 geom_tri_centroid(const GeomTri* t) {
  return geom_v3_scale(geom_v3_add(geom_v3_add(t->v[0], t->v[1]), t->v[2]), 1.0f / 3.0f);
}

GeomRay geom_ray(GeomVec3 origin, GeomVec3 dir) {
  GeomRay r;
  r.origin = origin, r.dir = dir;
  return r;
}

GeomVec3 geom_ray_at(GeomRay ray, float t) { return geom_v3_add_scaled(ray.origin, ray.dir, t); }

GeomSegment geom_segment(GeomVec3 a, GeomVec3 b) {
  GeomSegment s;
  s.a = a, s.b = b;
  return s;
}

GeomVec3 geom_segment_closest_point(GeomSegment seg, GeomVec3 p, float* out_t) {
  GeomVec3 ab = geom_v3_sub(seg.b, seg.a);
  float len = geom_v3_dot(ab, ab);
  float t = 0.0f;
  if (len > 0.0f) {
    t = geom_v3_dot(geom_v3_sub(p, seg.a), ab) / len;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    if (t != t) t = 0.0f;
  }
  if (out_t) *out_t = t;
  return geom_v3_add_scaled(seg.a, ab, t);
}
