// geom from C++: every header compiles as C++, and geom's sources, compiled as C++ into the
// geom_cxx library this links against, give the same answers as the C build.
#include "geom/geom.h"
#include "samebits/samebits.h"

#include <cstdio>
#include <cstring>

static int sweep_one(void* user, GeomVec3 center, float radius, GeomVec3 move, GeomSweepHit* out) {
  return geom_sweep_sphere_tri(center, radius, move, static_cast<const GeomTri*>(user), out);
}

int main() {
  int failures = 0;
  GeomVec3 a = geom_v3(1, 2, 3);
  GeomQuat q = geom_quat_from_axis_angle(geom_v3(0, 1, 0), 0.5f);
  GeomMat4 m;
  geom_mat4_from_trs(a, q, geom_v3(1, 1, 1), &m);
  GeomVec3 p = geom_mat4_transform_point(&m, geom_v3(0, 0, 1));
  float s = sb_sinf(0.5f), c = sb_cosf(0.5f);
  // q rotates (0, 0, 1) by 0.5 rad about y to (sin 0.5, 0, cos 0.5)
  if (p.x != a.x + s || p.y != a.y || p.z != a.z + c) {
    std::printf("transform: %.9g %.9g %.9g\n", p.x, p.y, p.z);
    failures++;
  }
  GeomTri t = {{{-10, 0, -10}, {0, 0, 10}, {10, 0, -10}}};
  GeomSweepHit h;
  if (!geom_sweep_sphere_tri(geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), &t, &h) || h.t != 0.4f) {
    std::printf("sweep\n");
    failures++;
  }
  GeomGridDesc d;
  std::memset(&d, 0, sizeof d);
  d.tris = &t;
  d.stride = sizeof t;
  d.count = 1;
  d.flags_offset = GEOM_GRID_NO_FLAGS;
  d.cells = 2;
  uint32_t cells[5], refs[8];
  GeomGrid g;
  if (geom_grid_build(&d, cells, refs, 8, &g) != GEOM_GRID_OK) failures++;
  GeomGridRayHit rh;
  if (!geom_grid_ray(&g, geom_v3(0, 1, 0), geom_v3(0, -1, 0), 0, &rh) || rh.t != 0.5f) failures++;
  // the same floor as an object that rises by 10 m under a standing sphere, then a slide onto it
  GeomMat4 low, high;
  geom_mat4_translation(geom_v3(0, -5, 0), &low);
  geom_mat4_translation(geom_v3(0, 5, 0), &high);
  if (geom_mover_displacement(&low, &high, a).y != 10) failures++;
  if (!geom_sweep_sphere_mover(geom_v3(0, 0, 0), 1, geom_v3(0, 0, 0), &low, &high, &t, sizeof t, NULL, 1, &h) ||
      h.t != 0.4f)
    failures++;
  GeomSlideResult slid;
  if (geom_slide_sphere(NULL, geom_v3(0, 5, 0), 1, geom_v3(0, -10, 0), sweep_one, &t, NULL, 0, &slid) != 1 ||
      slid.touched != GEOM_SLIDE_FLOOR || slid.center.y < 1 || slid.center.y > 1.01f)
    failures++;
  GeomKindSphere ks[2] = {{{{0, 0, 0}, 1}, 1, 0}, {{{1, 0, 0}, 1}, 0, 1}};
  GeomKindPair pair;
  if (geom_kinds_pairs(ks, sizeof ks[0], 2, &pair, 1) != 1 || pair.found != GEOM_KINDS_B_FINDS_A) failures++;
  std::printf("test_cxx: %s\n", failures ? "failed" : "ok");
  return failures ? 1 : 0;
}
