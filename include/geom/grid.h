/* geom/grid.h: a uniform grid over static triangles, for finding the few near a box or a path.
 *
 * The grid lies over x and z with the same number of cells along each, spanning the
 * triangles' extent; anything beyond the edge falls in the edge cells. Each triangle is listed
 * in every cell its x-z bounding box touches. This is the grid of the Sandbox framework's
 * world.c, with its layout and its answers to box queries kept (README.md lists what's
 * different).
 *
 * Memory is the caller's: geom_grid_refs_needed says how many list entries a set of triangles
 * takes, and geom_grid_build fills arrays the caller provides. The grid keeps a pointer to the
 * triangles, which must stay put and unchanged while it's in use. Queries don't change the grid, so any
 * number can run at once.
 *
 * Triangles are records that start with three GeomVec3 (a GeomTri, the framework's
 * SbxWorldTri), `stride` bytes apart. If flags_offset isn't GEOM_GRID_NO_FLAGS, each record
 * also has a uint32_t at that byte offset, and queries skip triangles whose flags share a bit
 * with their skip_flags. */
#ifndef GEOM_GRID_H
#define GEOM_GRID_H

#include "geom/sweep.h"
#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GEOM_GRID_NO_FLAGS 0xFFFFFFFFu
#define GEOM_GRID_DEFAULT_CELLS 64u

typedef enum GeomGridResult {
  GEOM_GRID_OK = 0,
  GEOM_GRID_FULL = 1,   /* more list entries than max_refs; the grid is left empty */
  GEOM_GRID_INVALID = 2 /* a NULL pointer, a stride too small for three corners, too many cells */
} GeomGridResult;

typedef struct GeomGridDesc {
  const void* tris;
  size_t stride;         /* sizeof(GeomTri) for a plain array */
  uint32_t count;
  uint32_t flags_offset; /* GEOM_GRID_NO_FLAGS when the records have none */
  uint32_t cells;        /* per side; 0 for GEOM_GRID_DEFAULT_CELLS. At most 65535. */
} GeomGridDesc;

/* Filled in by geom_grid_build; treat it as opaque. */
typedef struct GeomGrid {
  const void* tris;
  size_t stride;
  uint32_t count;
  uint32_t flags_offset;
  uint32_t cells;
  float min_x, min_z, cells_per_x, cells_per_z;
  const uint32_t* cell_start; /* cells * cells + 1 entries */
  const uint32_t* refs;
  uint32_t num_refs;
} GeomGrid;

/* How many uint32_t the cell_start array needs: cells * cells + 1 (cells 0 meaning the
 * default). */
uint32_t geom_grid_cell_start_len(uint32_t cells);
/* How many list entries building over these triangles takes, or 0xFFFFFFFF if it's more than
 * that. */
uint32_t geom_grid_refs_needed(const GeomGridDesc* desc);
/* Indexes the triangles. On GEOM_GRID_FULL the grid is valid and empty. Triangles with a NaN
 * coordinate aren't supported: where they're listed and whether a query finds them is
 * deterministic but unspecified. */
GeomGridResult geom_grid_build(const GeomGridDesc* desc, uint32_t* cell_start, uint32_t* refs, uint32_t max_refs,
                               GeomGrid* out);

/* The triangles whose bounding boxes touch the box, each once. Returns how many there are; at
 * most cap are written, so a result above cap means out was too small. The order is that of
 * world.c's sbx_world_tris_in_box: by the first cell (row by row in z, then along x) where the
 * triangle and the box meet, then by triangle index. */
uint32_t geom_grid_box(const GeomGrid* grid, GeomVec3 box_min, GeomVec3 box_max, uint32_t skip_flags,
                       uint32_t* out, uint32_t cap);

/* The triangles whose bounding boxes touch the bounding box of a sphere of the given radius
 * moving from `from` to `to` (radius 0 for a segment), looking only in the cells along the
 * path. Each comes once, ordered as for geom_grid_box; the same count and cap rule. A path
 * with a NaN in it finds nothing. */
uint32_t geom_grid_path(const GeomGrid* grid, GeomVec3 from, GeomVec3 to, float radius, uint32_t skip_flags,
                        uint32_t* out, uint32_t cap);

typedef struct GeomGridRayHit {
  float t;         /* 0 at from, 1 at to */
  GeomVec3 point;
  GeomVec3 normal; /* unit length, toward the side the segment came from */
  uint32_t tri;
  uint8_t back;    /* 1 when the segment came at the triangle from behind */
  uint8_t reserved[3];
} GeomGridRayHit;

/* The first triangle the segment crosses, from either side, as sbx_world_ray does for the
 * static triangles. Among hits at the same t the first one visited wins. */
int geom_grid_ray(const GeomGrid* grid, GeomVec3 from, GeomVec3 to, uint32_t skip_flags, GeomGridRayHit* out);

/* geom_sweep_sphere_list over the triangles near the path; out->tri is the triangle's index. */
int geom_grid_sweep_sphere(const GeomGrid* grid, GeomVec3 center, float radius, GeomVec3 move,
                           uint32_t skip_flags, GeomSweepHit* out);

#ifdef __cplusplus
}
#endif

#endif
