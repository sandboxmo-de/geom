/* geom/query.h: static tests between two shapes. Moving spheres are in geom/sweep.h. */
#ifndef GEOM_QUERY_H
#define GEOM_QUERY_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where a shape meets a triangle. */
typedef struct GeomContact {
  GeomVec3 point;  /* on the triangle */
  GeomVec3 normal; /* unit length, from the triangle toward the other shape */
  float depth;     /* how far the shapes overlap along the normal; 0 when they just touch */
} GeomContact;

/* Moller and Trumbore's ray-triangle test. With cull_back 0 a hit from either side counts;
 * otherwise only a ray coming at the front face (against its normal) hits. A ray in the
 * triangle's plane, or a degenerate triangle, never hits. *out_t (if not NULL) gets the hit
 * parameter, in units of ray->dir. */
int geom_ray_tri(const GeomRay* ray, const GeomTri* tri, int cull_back, float* out_t);
/* The same for the segment from `from` to `to`; *out_t is in [0, 1]. Two-sided, this is the
 * test the framework's sbx_world_ray does, with the same tolerances. */
int geom_segment_tri(GeomVec3 from, GeomVec3 to, const GeomTri* tri, int cull_back, float* out_t);

/* The slab test. *out_t (if not NULL) gets where the ray enters the box, which is 0 when the
 * origin is inside. A zero component of dir is handled without dividing by it. */
int geom_ray_aabb(const GeomRay* ray, const GeomAabb* box, float* out_t);
/* The same for a segment; *out_t is in [0, 1]. */
int geom_segment_aabb(GeomVec3 from, GeomVec3 to, const GeomAabb* box, float* out_t);

/* The point of the triangle (its face, edges or corners) nearest p, by Ericson's Voronoi-region
 * method. A degenerate triangle is treated as its three edges, so the answer is still the
 * nearest point of what's there. */
GeomVec3 geom_closest_point_tri(GeomVec3 p, const GeomTri* tri);

/* Whether a sphere touches or overlaps a triangle, from either side. out (if not NULL) gets the
 * nearest point of the triangle and the direction from it to the center. When the center lies
 * on the triangle that direction is the front normal, or +y for a degenerate triangle. */
int geom_sphere_tri(const GeomSphere* sphere, const GeomTri* tri, GeomContact* out);

#ifdef __cplusplus
}
#endif

#endif
