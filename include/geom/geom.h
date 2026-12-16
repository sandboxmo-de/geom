/* geom: deterministic math and collision in C99.
 *
 * Includes every module. Conventions: right-handed, y up, meters, radians; column-major 4x4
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
#include "geom/trig.h"
#include "geom/exp.h"
#include "geom/shapes.h"
#include "geom/query.h"
#include "geom/sweep.h"
#include "geom/grid.h"

#define GEOM_VERSION_MAJOR 0
#define GEOM_VERSION_MINOR 1
#define GEOM_VERSION_PATCH 0

#endif
