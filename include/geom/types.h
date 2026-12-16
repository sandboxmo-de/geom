/* geom/types.h: the plain structs every geom module works with.
 *
 * Right-handed, y up, meters, radians. All of these are made of floats and need only 4-byte
 * alignment, so they can sit anywhere in a packed struct; the Wii traps on a float load from an
 * address that isn't 4-aligned, and nothing here asks for more than that.
 *
 * GeomVec3 has the layout of the Sandbox framework's SbxVec3 and GeomMat4 that of its SbxMat4,
 * so a pointer to one can be cast to the other. test/test_layout.c checks this against the
 * framework's headers. */
#ifndef GEOM_TYPES_H
#define GEOM_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A compile-time check that works in C99 and C++98 alike. */
#define GEOM_STATIC_ASSERT(cond, name) typedef char geom_static_assert_##name[(cond) ? 1 : -1]

typedef struct GeomVec3 {
  float x, y, z;
} GeomVec3;

typedef struct GeomVec4 {
  float x, y, z, w;
} GeomVec4;

/* x, y, z is the vector part and w the scalar part; (0, 0, 0, 1) is no rotation. */
typedef struct GeomQuat {
  float x, y, z, w;
} GeomQuat;

/* 16 floats in column-major order: element [c * 4 + r] is row r of column c, and the
 * translation is in elements 12, 13 and 14. Matrices multiply column vectors, so
 * transforming p is M * p and A * B applies B first. */
typedef struct GeomMat4 {
  float m[16];
} GeomMat4;

typedef struct GeomAabb {
  GeomVec3 min, max;
} GeomAabb;

typedef struct GeomSphere {
  GeomVec3 center;
  float radius;
} GeomSphere;

/* The points p with dot(normal, p) == d. normal is unit length when it comes from geom. */
typedef struct GeomPlane {
  GeomVec3 normal;
  float d;
} GeomPlane;

/* Counter-clockwise seen from the front, so the front normal is cross(v1 - v0, v2 - v0). */
typedef struct GeomTri {
  GeomVec3 v[3];
} GeomTri;

/* origin + t * dir for t >= 0. dir needn't be unit length; t is in units of dir. */
typedef struct GeomRay {
  GeomVec3 origin, dir;
} GeomRay;

/* The points from a to b. */
typedef struct GeomSegment {
  GeomVec3 a, b;
} GeomSegment;

GEOM_STATIC_ASSERT(sizeof(GeomVec3) == 12, vec3_size);
GEOM_STATIC_ASSERT(sizeof(GeomVec4) == 16, vec4_size);
GEOM_STATIC_ASSERT(sizeof(GeomQuat) == 16, quat_size);
GEOM_STATIC_ASSERT(sizeof(GeomMat4) == 64, mat4_size);
GEOM_STATIC_ASSERT(sizeof(GeomTri) == 36, tri_size);

#ifdef __cplusplus
}
#endif

#endif
