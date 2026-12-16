/* Reading and comparing CRV1 vector records (the format in lib/cleanroom-spec/spec/vectors.md).
 *
 * A record is I input words followed by O output words. A test computes its own output words
 * from the inputs, and crv1_same() compares them with the expected ones: integer words exactly,
 * float words bit for bit except that any NaN matches an expected NaN. Which words are floats
 * comes from the schema text. */
#ifndef GEOM_TEST_CRV1_H
#define GEOM_TEST_CRV1_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CRV1_MAX_WORDS 512

/* Fills mask[k] with 1 for each output word that holds a float. Returns the number of output
 * words the schema describes, or -1 for a type it doesn't know. */
static int crv1_out_mask(const char* schema, unsigned char* mask) {
  const char* p = strchr(schema, ';');
  int n = 0;
  if (!p) return -1;
  p++;
  while (*p) {
    char type[32];
    const char* colon;
    size_t len = 0;
    int words, fl, i;
    while (*p == ' ') p++;
    if (!*p) break;
    colon = strchr(p, ':');
    if (!colon) break;
    p = colon + 1;
    while (p[len] && p[len] != ' ') len++;
    if (len >= sizeof type) return -1;
    memcpy(type, p, len);
    type[len] = 0;
    p += len;
#define CRV1_T(name, w, f) else if (!strcmp(type, name)) { words = (w); fl = (f); }
    if (0) { words = 0; fl = 0; }
    CRV1_T("f32", 1, 1) CRV1_T("u32", 1, 0) CRV1_T("i32", 1, 0) CRV1_T("i64", 2, 0)
    CRV1_T("vec4", 4, 1) CRV1_T("quat", 4, 1) CRV1_T("vec4x3", 12, 1) CRV1_T("mat4", 16, 1)
    CRV1_T("f32x32", 32, 1) CRV1_T("u32x4", 4, 0) CRV1_T("u32x32", 32, 0)
    CRV1_T("tri", 16, 2) CRV1_T("trix2", 32, 2) CRV1_T("trix8", 128, 2)
    CRV1_T("core", 8, 3) CRV1_T("prim", 12, 4) CRV1_T("primx4", 48, 4)
    CRV1_T("result", 22, 5) CRV1_T("osc", 8, 6) CRV1_T("clock", 8, 7)
    else return -1;
#undef CRV1_T
    for (i = 0; i < words; i++) {
      unsigned char m = 0;
      switch (fl) {
        case 1: m = 1; break;
        case 2: m = (i % 16) < 12; break; /* triangle: vertices, then pat, source, index, user */
        case 3: m = i < 4; break;         /* prim core: sphere, then integers */
        case 4: m = (i % 12) < 4; break;  /* cache prim: sphere, then integers */
        case 5: m = i < 20; break;        /* hit result: five Vec4, then pat and source */
        case 6: m = i >= 2; break;        /* oscillator: i64 start, then six floats */
        case 7: m = i >= 4; break;        /* clock: two i64, then four floats */
        default: m = 0;
      }
      if (n + i < CRV1_MAX_WORDS) mask[n + i] = m;
    }
    n += words;
  }
  return n;
}

static int crv1_is_nan(uint32_t u) { return (u & 0x7f800000u) == 0x7f800000u && (u & 0x007fffffu) != 0; }

/* Index of the first output word that differs, or -1 when they match. */
static int crv1_same(const uint32_t* expected, const uint32_t* got, int ow, const unsigned char* mask) {
  int j;
  for (j = 0; j < ow; j++) {
    if (expected[j] == got[j]) continue;
    if (mask[j] && crv1_is_nan(expected[j]) && crv1_is_nan(got[j])) continue;
    return j;
  }
  return -1;
}

/* A loaded file. */
typedef struct Crv1File {
  uint32_t n, iw, ow;
  char schema[512];
  uint32_t* recs; /* n * (iw + ow) words */
} Crv1File;

static uint32_t crv1_le32(const unsigned char* b) {
  return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

/* Reads a CRV1 file. Returns 0 on success. Byte order is converted, so this works on the
 * big-endian Wii too. */
static int crv1_load(const char* path, Crv1File* f) {
  FILE* fp = fopen(path, "rb");
  unsigned char head[20];
  uint32_t slen, pad, total, k;
  unsigned char* buf;
  memset(f, 0, sizeof *f);
  if (!fp) return -1;
  if (fread(head, 1, 20, fp) != 20 || memcmp(head, "CRV1", 4) != 0) {
    fclose(fp);
    return -1;
  }
  f->n = crv1_le32(head + 4);
  f->iw = crv1_le32(head + 8);
  f->ow = crv1_le32(head + 12);
  slen = crv1_le32(head + 16);
  pad = (4u - slen % 4u) % 4u;
  if (slen + pad >= sizeof f->schema || f->iw + f->ow > CRV1_MAX_WORDS) {
    fclose(fp);
    return -1;
  }
  if (fread(f->schema, 1, slen + pad, fp) != slen + pad) {
    fclose(fp);
    return -1;
  }
  f->schema[slen] = 0;
  total = f->n * (f->iw + f->ow);
  f->recs = (uint32_t*)malloc((size_t)total * 4u + 4u);
  if (!f->recs || fread(f->recs, 4, total, fp) != total) {
    free(f->recs);
    f->recs = NULL;
    fclose(fp);
    return -1;
  }
  /* the words are little-endian in the file; convert in place */
  buf = (unsigned char*)f->recs;
  for (k = 0; k < total; k++) f->recs[k] = crv1_le32(buf + 4u * k);
  fclose(fp);
  return 0;
}

static void crv1_free(Crv1File* f) {
  free(f->recs);
  f->recs = NULL;
}

#endif
