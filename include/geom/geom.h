/* geom: deterministic math and collision in C99.
 *
 * Includes every header of the library. The trigonometry under the rotations is samebits's, a
 * library geom links; its headers aren't included here, so code that calls sb_sinf and the rest
 * includes samebits/samebits.h itself. Conventions: right-handed, y up, meters, radians; column-major 4x4
 * matrices for column vectors with the translation in elements 12 to 14; quaternions stored
 * x, y, z, w. Nothing needs more than 4-byte alignment, nothing allocates, and there's no
 * global state.
 *
 * Building. geom gives the same bits on every platform only when its sources are compiled
 * without floating-point contraction, so that a * b + c is a multiply and an add, each
 * rounded, and never a fused multiply-add:
 *   GCC and Clang:  -ffp-contract=off
 *   clang-cl:       /clang:-ffp-contract=off
 *   MSVC:           /fp:precise, and not /fp:contract or /fp:fast
 * geom's CMake target sets this for its own sources and for everything that links it. If you
 * compile geom's .c files into your own project some other way, you have to add the flag
 * yourself. Without it GCC fuses by default, and so does Clang on ARM, and the Wii, arm64 and
 * x86-64 builds stop agreeing. Never build geom with -ffast-math or anything that implies it.
 *
 * Floating-point environment: round to nearest, and denormals kept (not flushed to zero).
 * libogc starts a Wii program's main thread with FPSCR[NI] set, which flushes denormals; clear
 * it (test/wii/wii_main.c shows how) before relying on bit-exact results there. */
#ifndef GEOM_GEOM_H
#define GEOM_GEOM_H

#include "geom/types.h"
#include "geom/vec.h"
#include "geom/mat4.h"
#include "geom/quat.h"
#include "geom/shapes.h"
#include "geom/query.h"
#include "geom/sweep.h"
#include "geom/grid.h"
#include "geom/mover.h"
#include "geom/slide.h"
#include "geom/kinds.h"

/* The version, in semantic versioning terms (CHANGELOG.md): a new function raises the minor
 * number, and any change to what an existing function returns, which shows up as a changed
 * determinism digest, raises the major number. GEOM_VERSION_NUMBER packs it as
 * major << 16 | minor << 8 | patch for comparisons, and geom_version() returns the number the
 * library was compiled with, which differs from the header's if the two are out of step. */
#define GEOM_VERSION_MAJOR 3
#define GEOM_VERSION_MINOR 1
#define GEOM_VERSION_PATCH 0
#define GEOM_VERSION "3.1.0"
/* No casts, so it works in #if as well as in C. */
#define GEOM_VERSION_NUMBER (GEOM_VERSION_MAJOR * 65536 + GEOM_VERSION_MINOR * 256 + GEOM_VERSION_PATCH)

/* Which results geom's functions give. It goes up by one whenever any of them returns something
 * different for any input, fixes included, and stays put for changes that keep every result and
 * for new functions. Two programs with the same revision, built with samebits of the same
 * SB_F32_REVISION, get the same results, so networked peers can compare the two numbers and
 * replays can record them. The one exception is the sign and payload of a NaN, which the hardware
 * picks. A plain integer, usable in #if. */
#define GEOM_F32_REVISION 1

#ifdef __cplusplus
extern "C" {
#endif

uint32_t geom_version(void);

#ifdef __cplusplus
}
#endif

#endif
