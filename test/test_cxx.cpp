// geom from C++: every header compiles as C++, and geom's sources, compiled as C++ into the
// geom_cxx library this links against, give the same answers as the C build.
#include "geom/geom.h"
#if GEOM_DTAB
#include "geom/dtab/dtab.h"
#endif
#if GEOM_FX
#include "geom/fx/fx.h"
#endif
#if GEOM_F64
#include "geom/f64/f64.h"
#endif

#include <cstdio>
#include <cstring>

int main() {
  int failures = 0;
  GeomVec3 a = geom_v3(1, 2, 3);
  GeomQuat q = geom_quat_from_axis_angle(geom_v3(0, 1, 0), 0.5f);
  GeomMat4 m;
  geom_mat4_from_trs(a, q, geom_v3(1, 1, 1), &m);
  GeomVec3 p = geom_mat4_transform_point(&m, geom_v3(0, 0, 1));
  float s = geom_sinf(0.5f), c = geom_cosf(0.5f);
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
#if GEOM_DTAB
  // the C++ build reads the same tables, or calls the same libm
#ifdef GEOM_DTAB_LIBM
  const int libm = 1;
#else
  const int libm = 0;
#endif
  const GeomDtabTable* tab = geom_dtab_table(GEOM_DTAB_TABLE_PENV);
  if (!tab || tab->count != 2049 || geom_dtab_penv(1024) != 1.0 || geom_dtab_ln(2) != 0.6931471805599453 ||
      geom_dtab_libm() != libm || !(geom_dtab_sin(128) != geom_dtab_sin(128))) {
    std::printf("dtab\n");
    failures++;
  }
  int from = -1, from_none = -1;
  double v = geom_dtab_penv_or_libm(1024, &from);
  double none = geom_dtab_cut_c2_or_libm(2048, &from_none);
  if (v != 1.0 || from != (libm ? GEOM_DTAB_FROM_LIBM : GEOM_DTAB_FROM_CORE) || none == none ||
      from_none != GEOM_DTAB_FROM_NONE) {
    std::printf("dtab\n");
    failures++;
  }
#endif
#if GEOM_FX
  // the C++ build of fx gives the same integers: 1 / sqrt 2 at an eighth of a turn, sqrt 2
  int32_t fs = 0, fc = 0;
  geom_fx_sincos(8192, &fs, &fc);
  if (fs != 46341 || fc != 46341 || geom_fx_sin(16384) != 65536 || geom_fx_exp2(32768) != 92682 ||
      geom_fx_exp2(-17 * 65536) != 0) {
    std::printf("fx\n");
    failures++;
  }
#endif
#if GEOM_F64
  // exact results, so the C++ build has to give them too; pi / 6 is asin 1/2 correctly rounded
  if (geom_f64_pow(3.0, 33.0) != 5559060566555523.0 || geom_f64_log2(0.125) != -3.0 || geom_f64_exp2(10.0) != 1024.0 ||
      geom_f64_asin(0.5) != 0.5235987755982989 || geom_f64_atan2(-0.0, -1.0) != -3.141592653589793) {
    std::printf("f64\n");
    failures++;
  }
#endif
  std::printf("test_cxx: %s\n", failures ? "failed" : "ok");
  return failures ? 1 : 0;
}
