/* geom/kinds.h: spheres that look for each other by kind, such as attacks and what they can hit.
 *
 * Each record has a sphere, bits for what it is and bits for what it looks for. One finds another
 * when they touch and the first one's `wants` shares a bit with the other's `kinds`. A record with
 * no kinds is never found, and one with no wants finds nothing, so clearing both turns it off.
 *
 * Records are `stride` bytes apart and start with a GeomKindSphere; what follows is the
 * caller's. Touching counts as overlapping, as in geom_sphere_overlap, and a sphere with a NaN in
 * it touches nothing.
 *
 * There's no index behind these. geom_kinds_touching looks at every record and geom_kinds_pairs
 * at every pair, which suits up to a few hundred records. The bits are compared first and then
 * the distance along x, so most pairs cost little. */
#ifndef GEOM_KINDS_H
#define GEOM_KINDS_H

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GeomKindSphere {
  GeomSphere sphere;
  uint32_t kinds; /* what it is */
  uint32_t wants; /* what it looks for */
} GeomKindSphere;

/* GeomKindPair::found */
#define GEOM_KINDS_A_FINDS_B 1u
#define GEOM_KINDS_B_FINDS_A 2u

typedef struct GeomKindPair {
  uint32_t a, b;  /* the two records' indices, a < b */
  uint32_t found; /* GEOM_KINDS_* bits: one way round or both */
} GeomKindPair;

/* The records that touch the sphere and whose kinds share a bit with wants, in increasing order.
 * Returns how many there are; at most cap are written, so a result above cap means out was too
 * small. out may be NULL when cap is 0. */
uint32_t geom_kinds_touching(GeomSphere sphere, uint32_t wants, const void* records, size_t stride, uint32_t count,
                             uint32_t* out, uint32_t cap);

/* The pairs of records that touch and where at least one finds the other. Each pair comes once,
 * ordered by a and then by b. The same count and cap rule; the count stops at 0xFFFFFFFF. */
uint32_t geom_kinds_pairs(const void* records, size_t stride, uint32_t count, GeomKindPair* out, uint32_t cap);

#ifdef __cplusplus
}
#endif

#endif
