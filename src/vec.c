/* Vector arithmetic. See geom/vec.h. */
#include "geom/vec.h"

#include "root.h"

GeomVec3 geom_v3(float x, float y, float z) {
  GeomVec3 r;
  r.x = x, r.y = y, r.z = z;
  return r;
}

GeomVec3 geom_v3_zero(void) { return geom_v3(0.0f, 0.0f, 0.0f); }
GeomVec3 geom_v3_add(GeomVec3 a, GeomVec3 b) { return geom_v3(a.x + b.x, a.y + b.y, a.z + b.z); }
GeomVec3 geom_v3_sub(GeomVec3 a, GeomVec3 b) { return geom_v3(a.x - b.x, a.y - b.y, a.z - b.z); }
GeomVec3 geom_v3_scale(GeomVec3 a, float s) { return geom_v3(a.x * s, a.y * s, a.z * s); }
GeomVec3 geom_v3_mul(GeomVec3 a, GeomVec3 b) { return geom_v3(a.x * b.x, a.y * b.y, a.z * b.z); }
GeomVec3 geom_v3_neg(GeomVec3 a) { return geom_v3(-a.x, -a.y, -a.z); }

GeomVec3 geom_v3_add_scaled(GeomVec3 a, GeomVec3 b, float s) {
  return geom_v3(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s);
}

float geom_v3_dot(GeomVec3 a, GeomVec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

GeomVec3 geom_v3_cross(GeomVec3 a, GeomVec3 b) {
  return geom_v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

float geom_v3_len_sq(GeomVec3 a) { return geom_v3_dot(a, a); }
float geom_v3_len(GeomVec3 a) { return geom__root(geom_v3_dot(a, a)); }
float geom_v3_dist_sq(GeomVec3 a, GeomVec3 b) { return geom_v3_len_sq(geom_v3_sub(a, b)); }
float geom_v3_dist(GeomVec3 a, GeomVec3 b) { return geom_v3_len(geom_v3_sub(a, b)); }

GeomVec3 geom_v3_normalize_or(GeomVec3 a, GeomVec3 fallback) {
  float n = geom_v3_dot(a, a);
  if (!(n > 1e-30f && n < 1e30f)) {
    /* both comparisons are false for a NaN, which falls back */
    if (!(n >= 1e30f)) return fallback;
    /* a long vector, whose square may have overflowed: scale it down first, unless a
     * component is infinite */
    float m = fabsf(a.x);
    if (fabsf(a.y) > m) m = fabsf(a.y);
    if (fabsf(a.z) > m) m = fabsf(a.z);
    if (!(m <= 3.4028235e38f)) return fallback;
    a = geom_v3_scale(a, 1.0f / m);
    n = geom_v3_dot(a, a);
  }
  float inv = 1.0f / geom__root(n);
  return geom_v3(a.x * inv, a.y * inv, a.z * inv);
}

GeomVec3 geom_v3_normalize(GeomVec3 a) { return geom_v3_normalize_or(a, geom_v3_zero()); }

GeomVec3 geom_v3_lerp(GeomVec3 a, GeomVec3 b, float t) {
  return geom_v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
}

static float minf(float a, float b) { return b < a ? b : a; }
static float maxf(float a, float b) { return b > a ? b : a; }

GeomVec3 geom_v3_min(GeomVec3 a, GeomVec3 b) { return geom_v3(minf(a.x, b.x), minf(a.y, b.y), minf(a.z, b.z)); }
GeomVec3 geom_v3_max(GeomVec3 a, GeomVec3 b) { return geom_v3(maxf(a.x, b.x), maxf(a.y, b.y), maxf(a.z, b.z)); }
GeomVec3 geom_v3_abs(GeomVec3 a) { return geom_v3(fabsf(a.x), fabsf(a.y), fabsf(a.z)); }
int geom_v3_equal(GeomVec3 a, GeomVec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

GeomVec4 geom_v4(float x, float y, float z, float w) {
  GeomVec4 r;
  r.x = x, r.y = y, r.z = z, r.w = w;
  return r;
}

GeomVec4 geom_v4_from_v3(GeomVec3 a, float w) { return geom_v4(a.x, a.y, a.z, w); }
GeomVec3 geom_v4_xyz(GeomVec4 a) { return geom_v3(a.x, a.y, a.z); }
GeomVec4 geom_v4_add(GeomVec4 a, GeomVec4 b) { return geom_v4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
GeomVec4 geom_v4_sub(GeomVec4 a, GeomVec4 b) { return geom_v4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
GeomVec4 geom_v4_scale(GeomVec4 a, float s) { return geom_v4(a.x * s, a.y * s, a.z * s, a.w * s); }
float geom_v4_dot(GeomVec4 a, GeomVec4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

GeomVec4 geom_v4_lerp(GeomVec4 a, GeomVec4 b, float t) {
  return geom_v4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}
