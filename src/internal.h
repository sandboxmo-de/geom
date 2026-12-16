/* Shared between geom's own sources; not installed. */
#ifndef GEOM_INTERNAL_H
#define GEOM_INTERNAL_H

#include "geom/shapes.h"
#include "geom/sweep.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A sphere sweep's setup, worked out once for all the triangles it's tested against. */
typedef struct GeomSweepCtx {
  GeomVec3 center;
  float radius;
  GeomVec3 move;
  float move_sq;
  GeomAabb box; /* around the whole swept volume */
} GeomSweepCtx;

void geom__sweep_init(GeomSweepCtx* ctx, GeomVec3 center, float radius, GeomVec3 move);
/* One triangle given by its corners. out->tri is left alone. */
int geom__sweep_tri(const GeomSweepCtx* ctx, const GeomVec3* v, GeomSweepHit* out);

/* The corners of record i of an array of records `stride` bytes apart that start with them. */
static inline const GeomVec3* geom__tri_at(const void* base, size_t stride, uint32_t i) {
  return (const GeomVec3*)(const void*)((const unsigned char*)base + (size_t)i * stride);
}

#ifdef __cplusplus
}
#endif

#endif
