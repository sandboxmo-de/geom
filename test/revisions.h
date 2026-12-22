/* The digest test's results for each GEOM_F32_REVISION and GEOM_FX_REVISION, oldest first
 * (f64/f64_revisions.h has the f64 module's). Only ever add rows: the ones before the last are
 * what programs built with those revisions compute. A digest test for new functions goes in a
 * section of its own, with 0 for it in the older rows, since new functions don't raise a revision.
 *
 * The digests are samples, so a change that only touches other inputs can get past them. Whoever
 * changes the arithmetic, constants or tables has to raise the revision unless they can show that
 * every result keeps its bits. */
#ifndef GEOM_TEST_REVISIONS_H
#define GEOM_TEST_REVISIONS_H

#include <stdint.h>

#include "geom/geom.h"

enum { F32_SECTIONS = 6 };

typedef struct F32Revision {
  int revision;
  uint64_t digest[F32_SECTIONS]; /* in the order of the digest test's sections */
} F32Revision;

static const F32Revision f32_revisions[] = {
    /* 2.1.0; the results are 2.0.0's */
    {1,
     {0x8b338f1869fd6134ull,   /* trig */
      0x92c3e13a107162aaull,   /* vec, mat4 and quat */
      0x595babc338672525ull,   /* shapes and queries */
      0x1bbf17d9c75b19c8ull,   /* sweeps */
      0x69faef0743461e2full,   /* grid */
      0xb9948aed26483238ull}}, /* exp2 */
};

#define F32_REVISION_COUNT ((int)(sizeof f32_revisions / sizeof f32_revisions[0]))

#if GEOM_FX
#include "geom/fx/fx.h"

typedef struct FxRevision {
  int revision;
  uint64_t digest;
} FxRevision;

static const FxRevision fx_revisions[] = {
    {1, 0x8a72371365641b2eull}, /* 2.1.0; the results are 0.6.0's */
};

#define FX_REVISION_COUNT ((int)(sizeof fx_revisions / sizeof fx_revisions[0]))
#endif

#endif
