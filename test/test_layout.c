/* geom's types against the Sandbox framework's, using the framework's own headers: a GeomVec3
 * must be an SbxVec3 and a GeomMat4 an SbxMat4 with no conversion, and the framework's triangle
 * records must work as geom's strided triangles. Built only when the framework's include
 * folder is found (GEOM_SANDBOX_INCLUDE). */
#include <stddef.h>

#include "sbx/base.h"
#include "sbx/transform.h"
#include "sbx/world.h"

#include "check.h"

GEOM_STATIC_ASSERT(sizeof(GeomVec3) == sizeof(SbxVec3), sbx_vec3_size);
GEOM_STATIC_ASSERT(offsetof(GeomVec3, x) == offsetof(SbxVec3, x), vec3_x);
GEOM_STATIC_ASSERT(offsetof(GeomVec3, y) == offsetof(SbxVec3, y), vec3_y);
GEOM_STATIC_ASSERT(offsetof(GeomVec3, z) == offsetof(SbxVec3, z), vec3_z);
GEOM_STATIC_ASSERT(sizeof(GeomMat4) == sizeof(SbxMat4), sbx_mat4_size);
GEOM_STATIC_ASSERT(offsetof(GeomMat4, m) == offsetof(SbxMat4, m), mat4_m);
GEOM_STATIC_ASSERT(sizeof(((GeomMat4*)0)->m) == sizeof(((SbxMat4*)0)->m), mat4_elems);
/* the framework's transform keeps its rotation as qx, qy, qz, qw, a GeomQuat's order */
GEOM_STATIC_ASSERT(offsetof(SbxTransform, qy) - offsetof(SbxTransform, qx) == offsetof(GeomQuat, y), quat_y);
GEOM_STATIC_ASSERT(offsetof(SbxTransform, qz) - offsetof(SbxTransform, qx) == offsetof(GeomQuat, z), quat_z);
GEOM_STATIC_ASSERT(offsetof(SbxTransform, qw) - offsetof(SbxTransform, qx) == offsetof(GeomQuat, w), quat_w);
/* SbxWorldTri starts with its three corners, so geom's strided calls can read it directly */
GEOM_STATIC_ASSERT(offsetof(SbxWorldTri, v) == 0, world_tri_v);
GEOM_STATIC_ASSERT(sizeof(((SbxWorldTri*)0)->v) == sizeof(GeomTri), world_tri_corners);
GEOM_STATIC_ASSERT(offsetof(SbxWorldTri, flags) % 4 == 0, world_tri_flags);
GEOM_STATIC_ASSERT(sizeof(SbxWorldTri) % 4 == 0, world_tri_stride);
/* the world's hit and the grid's agree on what a point and a normal are */
GEOM_STATIC_ASSERT(sizeof(((SbxWorldHit*)0)->point) == sizeof(GeomVec3), hit_point);

int main(void) {
  /* a pointer to one is a pointer to the other */
  SbxVec3 sv = {1, 2, 3};
  GeomVec3* gv = (GeomVec3*)&sv;
  CHECK(geom_v3_len_sq(*gv) == 14.0f);
  SbxMat4 sm;
  geom_mat4_translation(geom_v3(4, 5, 6), (GeomMat4*)&sm);
  CHECK(sm.m[12] == 4 && sm.m[13] == 5 && sm.m[14] == 6);

  /* a world's triangles, swept and gridded in place, with flags skipping */
  SbxWorldTri tris[2];
  memset(tris, 0, sizeof tris);
  SbxVec3 a = {-10, 0, -10}, b = {0, 0, 10}, c = {10, 0, -10};
  tris[0].v[0] = a, tris[0].v[1] = b, tris[0].v[2] = c;
  tris[1] = tris[0];
  for (int k = 0; k < 3; k++) tris[1].v[k].y = 2;
  tris[1].flags = SBX_SURF_NO_BODY;
  uint32_t list[2] = {1, 0};
  GeomSweepHit h;
  CHECK(geom_sweep_sphere_list(geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), tris, sizeof(SbxWorldTri), list, 2, &h));
  CHECK(h.tri == 1);

  GeomGridDesc d;
  d.tris = tris;
  d.stride = sizeof(SbxWorldTri);
  d.count = 2;
  d.flags_offset = (uint32_t)offsetof(SbxWorldTri, flags);
  d.cells = 4;
  uint32_t cells[4 * 4 + 1], refs[64];
  GeomGrid g;
  CHECK(geom_grid_build(&d, cells, refs, 64, &g) == GEOM_GRID_OK);
  CHECK(geom_grid_sweep_sphere(&g, geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), SBX_SURF_NO_BODY, &h));
  CHECK(h.tri == 0);
  CHECK_NEAR(h.t, 0.4f, 1e-7);
  GeomGridRayHit rh;
  CHECK(geom_grid_ray(&g, geom_v3(0, 5, 0), geom_v3(0, -5, 0), 0, &rh) && rh.tri == 1);
  return check_done("test_layout");
}
