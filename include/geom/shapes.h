/* geom/shapes.h: boxes, spheres, planes, triangles, rays and segments, and the small
 * operations on each. The tests between two shapes are in geom/query.h. */
#ifndef GEOM_SHAPES_H
#define GEOM_SHAPES_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

GeomAabb geom_aabb(GeomVec3 min, GeomVec3 max);
/* A box with min above max, which geom_aabb_add_point and geom_aabb_union grow from. */
GeomAabb geom_aabb_empty(void);
GeomAabb geom_aabb_from_points(const GeomVec3* points, uint32_t count);
GeomAabb geom_aabb_from_tri(const GeomTri* tri);
GeomAabb geom_aabb_from_sphere(GeomVec3 center, float radius);
GeomAabb geom_aabb_add_point(GeomAabb box, GeomVec3 p);
GeomAabb geom_aabb_union(GeomAabb a, GeomAabb b);
/* Grown by r on every side. */
GeomAabb geom_aabb_expand(GeomAabb box, float r);
GeomVec3 geom_aabb_center(GeomAabb box);
/* Boxes that only touch count as overlapping, as do points on a box's surface. */
int geom_aabb_overlap(GeomAabb a, GeomAabb b);
int geom_aabb_contains_point(GeomAabb box, GeomVec3 p);
GeomVec3 geom_aabb_closest_point(GeomAabb box, GeomVec3 p);

GeomSphere geom_sphere(GeomVec3 center, float radius);
/* Touching counts as overlapping. */
int geom_sphere_overlap(GeomSphere a, GeomSphere b);
int geom_sphere_aabb_overlap(GeomSphere s, GeomAabb box);

/* The plane through three points, with its normal by the counter-clockwise rule. Returns 0 and
 * a plane with a zero normal when the points are on one line. */
int geom_plane_from_points(GeomVec3 a, GeomVec3 b, GeomVec3 c, GeomPlane* out);
/* The plane through p with the given normal, normalized here (zero stays zero). */
GeomPlane geom_plane_from_normal_point(GeomVec3 normal, GeomVec3 p);
/* Signed: positive on the side the normal points to. */
float geom_plane_distance(GeomPlane plane, GeomVec3 p);
GeomVec3 geom_plane_project(GeomPlane plane, GeomVec3 p);

GeomTri geom_tri(GeomVec3 a, GeomVec3 b, GeomVec3 c);
/* cross(v1 - v0, v2 - v0): twice the area, along the front normal. */
GeomVec3 geom_tri_cross(const GeomTri* tri);
/* The unit front normal, or zero when the triangle is degenerate (geom_tri_is_degenerate). */
GeomVec3 geom_tri_normal(const GeomTri* tri);
GeomVec3 geom_tri_centroid(const GeomTri* tri);
/* 1 when the triangle has no usable normal: its area is zero or tiny next to its edge lengths
 * (sin of every angle below about 1e-6), or a coordinate isn't finite. */
int geom_tri_is_degenerate(const GeomTri* tri);

GeomRay geom_ray(GeomVec3 origin, GeomVec3 dir);
GeomVec3 geom_ray_at(GeomRay ray, float t);
GeomSegment geom_segment(GeomVec3 a, GeomVec3 b);
/* The point of the segment nearest p, and its parameter in [0, 1] (0 for a segment of zero
 * length). out_t may be NULL. */
GeomVec3 geom_segment_closest_point(GeomSegment seg, GeomVec3 p, float* out_t);

#ifdef __cplusplus
}
#endif

#endif
