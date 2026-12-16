/* geom/gamefloat/types.h: the 16-byte-aligned types of the gamefloat module.
 *
 * gamefloat is an optional part of geom (CMake option GEOM_GAMEFLOAT) with a second set of
 * float rules: binary32 arithmetic in a fixed operation order, a checked division, turn-unit
 * trigonometry from short polynomials, and matrices for row vectors. Its results are meant to
 * match a particular existing engine bit for bit, so none of geom's own arithmetic is used here.
 * The specification it was written from is the clean-room spec in lib/cleanroom-spec; each
 * function's comment gives the spec's name for it.
 *
 * Layouts (byte offsets are part of the interface; consumers embed these in larger structs):
 *
 *   GeomGfVec4        16 bytes, align 16: x @0, y @4, z @8, w @12
 *   GeomGfQuat        16 bytes, align 16: x, y, z (vector part), w (scalar part)
 *   GeomGfMat4        64 bytes, align 16: four GeomGfVec4 rows, translation in row 3
 *   GeomGfTransformQ  48 bytes, align 16: translation @0, rotation @16, scale @32
 *
 * GeomGfMat4 holds the same 16 floats in the same order as geom's GeomMat4 for the same
 * transform (row vectors here, column vectors there), so the two can be reinterpreted as each
 * other. GeomGfVec4 and GeomGfQuat have GeomVec4's and GeomQuat's field order with a stricter
 * alignment. The static asserts at the end of this file check both. */
#ifndef GEOM_GAMEFLOAT_TYPES_H
#define GEOM_GAMEFLOAT_TYPES_H

#include <stddef.h>
#include <stdint.h>

#include "geom/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Asks for n-byte alignment of a struct type. Put it between `struct` and the tag:
 *   typedef struct GEOM_GF_ALIGN(16) MyThing { ... } MyThing; */
#if defined(_MSC_VER) && !defined(__clang__)
#define GEOM_GF_ALIGN(n) __declspec(align(n))
#elif defined(__GNUC__) || defined(__clang__)
#define GEOM_GF_ALIGN(n) __attribute__((aligned(n)))
#else
#error "geom/gamefloat needs GEOM_GF_ALIGN for this compiler"
#endif

typedef struct GEOM_GF_ALIGN(16) GeomGfVec4 {
  float x, y, z, w;
} GeomGfVec4;

/* (0, 0, 0, 1) is no rotation. */
typedef struct GEOM_GF_ALIGN(16) GeomGfQuat {
  float x, y, z, w;
} GeomGfQuat;

/* Row vectors: transforming v gives v.x*row[0] + v.y*row[1] + v.z*row[2] + v.w*row[3].
 * The product A*B applies A first. Element (r, c) is lane c of row r. */
typedef struct GEOM_GF_ALIGN(16) GeomGfMat4 {
  GeomGfVec4 row[4];
} GeomGfMat4;

typedef struct GEOM_GF_ALIGN(16) GeomGfTransformQ {
  GeomGfVec4 trans;
  GeomGfQuat rot;
  GeomGfVec4 scale;
} GeomGfTransformQ;

GEOM_STATIC_ASSERT(sizeof(GeomGfVec4) == 16, gf_vec4_size);
GEOM_STATIC_ASSERT(sizeof(GeomGfQuat) == 16, gf_quat_size);
GEOM_STATIC_ASSERT(sizeof(GeomGfMat4) == 64, gf_mat4_size);
GEOM_STATIC_ASSERT(sizeof(GeomGfTransformQ) == 48, gf_transformq_size);
GEOM_STATIC_ASSERT(offsetof(GeomGfVec4, w) == 12, gf_vec4_w);
GEOM_STATIC_ASSERT(offsetof(GeomGfQuat, w) == 12, gf_quat_w);
GEOM_STATIC_ASSERT(offsetof(GeomGfTransformQ, rot) == 16, gf_transformq_rot);
GEOM_STATIC_ASSERT(offsetof(GeomGfTransformQ, scale) == 32, gf_transformq_scale);

/* The layouts shared with geom's own types. */
GEOM_STATIC_ASSERT(sizeof(GeomGfMat4) == sizeof(GeomMat4), gf_mat4_matches_geom);
GEOM_STATIC_ASSERT(sizeof(GeomGfVec4) == sizeof(GeomVec4), gf_vec4_matches_geom);
GEOM_STATIC_ASSERT(offsetof(GeomGfVec4, x) == offsetof(GeomVec4, x) && offsetof(GeomGfVec4, y) == offsetof(GeomVec4, y) &&
                       offsetof(GeomGfVec4, z) == offsetof(GeomVec4, z) && offsetof(GeomGfVec4, w) == offsetof(GeomVec4, w),
                   gf_vec4_fields_match_geom);
GEOM_STATIC_ASSERT(offsetof(GeomGfQuat, x) == offsetof(GeomQuat, x) && offsetof(GeomGfQuat, w) == offsetof(GeomQuat, w),
                   gf_quat_fields_match_geom);

#ifdef __cplusplus
}
#endif

#endif
