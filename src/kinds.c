/* Spheres that look for each other by kind. See geom/kinds.h. */
#include "geom/kinds.h"

static const GeomKindSphere* record_at(const void* base, size_t stride, uint32_t i) {
  return (const GeomKindSphere*)(const void*)((const unsigned char*)base + (size_t)i * stride);
}

/* geom_sphere_overlap's answer, with a way out after x. The squares only add to the sum, and
 * rounding keeps their order, so leaving early never changes the answer. */
static int touch(const GeomSphere* a, const GeomSphere* b) {
  float r = a->radius + b->radius;
  float rr = r * r;
  float x = a->center.x - b->center.x;
  float d = x * x;
  if (!(d <= rr)) return 0;
  float y = a->center.y - b->center.y, z = a->center.z - b->center.z;
  return d + y * y + z * z <= rr;
}

uint32_t geom_kinds_touching(GeomSphere sphere, uint32_t wants, const void* records, size_t stride, uint32_t count,
                             uint32_t* out, uint32_t cap) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < count; i++) {
    const GeomKindSphere* r = record_at(records, stride, i);
    if (!(r->kinds & wants) || !touch(&sphere, &r->sphere)) continue;
    if (n < cap) out[n] = i;
    n++;
  }
  return n;
}

uint32_t geom_kinds_pairs(const void* records, size_t stride, uint32_t count, GeomKindPair* out, uint32_t cap) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < count; i++) {
    const GeomKindSphere* a = record_at(records, stride, i);
    if (!(a->kinds | a->wants)) continue;
    for (uint32_t j = i + 1; j < count; j++) {
      const GeomKindSphere* b = record_at(records, stride, j);
      uint32_t found = 0;
      if (a->wants & b->kinds) found |= GEOM_KINDS_A_FINDS_B;
      if (b->wants & a->kinds) found |= GEOM_KINDS_B_FINDS_A;
      if (!found || !touch(&a->sphere, &b->sphere)) continue;
      if (n < cap) {
        out[n].a = i;
        out[n].b = j;
        out[n].found = found;
      }
      if (n != 0xFFFFFFFFu) n++;
    }
  }
  return n;
}
