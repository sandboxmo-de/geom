/* geom/sweep.h: a sphere moving in a straight line, against triangles or another sphere.
 *
 * The sphere starts at `center` and moves by `move` over the sweep, so t = 0 is the start and
 * t = 1 the end. A hit is the earliest t at which it touches something.
 *
 * Starting inside. When the sphere already touches or overlaps a triangle at t = 0, that
 * triangle is a hit at t = 0 with started_inside set, unless the move takes the center away
 * from the triangle's nearest point (a sphere resting on a floor can always lift off it). A
 * zero move that starts overlapping is a hit; one that doesn't is never a hit. Such a hit's
 * point is the triangle's nearest point to the center and its feature is GEOM_FEATURE_FACE.
 *
 * Ties. Among triangles hit at the same t, the first in the order given wins. Within one
 * triangle the face is tried first, then the edges v0-v1, v1-v2, v2-v0, then the corners.
 *
 * Triangles are two-sided, and degenerate ones (see geom_tri_is_degenerate) are swept as their
 * edges and corners, so a triangle collapsed to a segment or a point still blocks. */
#ifndef GEOM_SWEEP_H
#define GEOM_SWEEP_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* GeomSweepHit::feature: what part of the triangle was hit. */
#define GEOM_FEATURE_FACE 0u
#define GEOM_FEATURE_EDGE0 1u /* v0-v1; EDGE0 + i is the edge from v[i] to v[(i + 1) % 3] */
#define GEOM_FEATURE_VERTEX0 4u /* VERTEX0 + i is v[i] */
#define GEOM_FEATURE_SPHERE 7u  /* geom_sweep_sphere_sphere */

typedef struct GeomSweepHit {
  float t;         /* in [0, 1] */
  GeomVec3 point;  /* where they touch, at time t */
  GeomVec3 normal; /* unit length, from the point toward the moving sphere's center at time t */
  uint32_t tri;    /* which triangle: its index in the array, or the list entry for _list */
  uint8_t feature; /* GEOM_FEATURE_* */
  uint8_t started_inside;
  uint8_t reserved[2];
} GeomSweepHit;

/* One triangle; out->tri is 0. */
int geom_sweep_sphere_tri(GeomVec3 center, float radius, GeomVec3 move, const GeomTri* tri, GeomSweepHit* out);

/* An array of triangles. */
int geom_sweep_sphere_tris(GeomVec3 center, float radius, GeomVec3 move, const GeomTri* tris, uint32_t count,
                           GeomSweepHit* out);

/* An indexed mesh: triangle i is verts[indices[3i]], verts[indices[3i + 1]], verts[indices[3i + 2]]. */
int geom_sweep_sphere_mesh(GeomVec3 center, float radius, GeomVec3 move, const GeomVec3* verts,
                           const uint32_t* indices, uint32_t tri_count, GeomSweepHit* out);

/* Triangles in an array of records that each start with three GeomVec3 (a GeomTri, or the
 * framework's SbxWorldTri), `stride` bytes apart. list, if not NULL, holds count indices into
 * that array, as sbx_world_tris_in_box returns them, and out->tri is the index from the list;
 * with list NULL the first count records are swept. */
int geom_sweep_sphere_list(GeomVec3 center, float radius, GeomVec3 move, const void* tris, size_t stride,
                           const uint32_t* list, uint32_t count, GeomSweepHit* out);

/* A moving sphere a against a moving sphere b. The hit's point is on b's surface and its
 * normal points from b's center toward a's, at time t; out->tri is 0. */
int geom_sweep_sphere_sphere(GeomVec3 center_a, float radius_a, GeomVec3 move_a, GeomVec3 center_b,
                             float radius_b, GeomVec3 move_b, GeomSweepHit* out);

#ifdef __cplusplus
}
#endif

#endif
