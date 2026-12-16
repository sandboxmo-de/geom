/* The gamefloat vector checks, independent of where the records come from. */
#ifndef GEOM_TEST_GF_VECTORS_H
#define GEOM_TEST_GF_VECTORS_H

#include <stdint.h>

/* Computes the output words of one record of the named file ("a1/fdiv" and so on) from its
 * input words. */
typedef void (*GfVecFn)(const uint32_t* in, uint32_t* out);

typedef struct GfVecEntry {
  const char* name;
  GfVecFn fn;
} GfVecEntry;

extern const GfVecEntry gf_vec_table[];
extern const int gf_vec_count;

/* Runs every record and returns how many differ. Prints the first few differences, each as
 * "name record k word j: expected X, got Y". */
uint32_t gf_vec_check(const char* name, GfVecFn fn, const char* schema, uint32_t iw, uint32_t ow, const uint32_t* recs,
                      uint32_t n);

#endif
