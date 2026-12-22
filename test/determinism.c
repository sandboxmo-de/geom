/* The determinism digest: runs every geom function over a large fixed set of inputs and hashes
 * the bit patterns of what comes out. Every platform has to print the same digests, and they
 * have to equal the ones checked in below.
 *
 * Inputs come from integer arithmetic only (an xorshift generator, and integers scaled by
 * powers of two), so they're the same everywhere before geom touches them. NaN results are
 * hashed as one pattern, since IEEE 754 leaves a NaN's sign and payload to the hardware. */
#include "determinism.h"

#include <stdio.h>
#include <string.h>

#include "geom/geom.h"
#if GEOM_DTAB
#include "geom/dtab/dtab.h"
#endif
#if GEOM_FX
#include "geom/fx/fx.h"
#endif
#if GEOM_F64
#include "geom/f64/f64.h"
#include "f64/f64_revisions.h"
#endif

/* The expected digests, from the first run on macOS arm64. Section order as in `sections`. */
static const uint64_t expected[] = {
    0x8b338f1869fd6134ull, /* trig */
    0x92c3e13a107162aaull, /* vec, mat4 and quat */
    0x595babc338672525ull, /* shapes and queries */
    0x1bbf17d9c75b19c8ull, /* sweeps */
    0x69faef0743461e2full, /* grid */
    0xb9948aed26483238ull, /* exp2 */
#if GEOM_DTAB
    0xc297075636711d5aull, /* dtab tables, only with GEOM_DTAB */
#endif
#if GEOM_DTAB_EXTENDED
    0x752daab78c999f92ull, /* dtab extended tables, only with GEOM_DTAB_EXTENDED */
#endif
#if GEOM_FX
    0x8a72371365641b2eull, /* fx, only with GEOM_FX */
#endif
#if GEOM_F64
    0, /* f64, only with GEOM_F64: f64_revisions.h has it, under GEOM_F64_REVISION */
#endif
};

typedef struct Hash {
  uint64_t h;
  uint32_t rng;
} Hash;

static void hash_u32(Hash* s, uint32_t u) {
  /* FNV-1a over the four bytes, low byte first */
  for (int i = 0; i < 4; i++) {
    s->h ^= (u >> (8 * i)) & 0xFFu;
    s->h *= 0x100000001B3ull;
  }
}

static void hash_f(Hash* s, float f) {
  uint32_t u;
  memcpy(&u, &f, sizeof u);
  if ((u & 0x7FFFFFFFu) > 0x7F800000u) u = 0x7FC00000u;
  hash_u32(s, u);
}

static void hash_v3(Hash* s, GeomVec3 v) {
  hash_f(s, v.x);
  hash_f(s, v.y);
  hash_f(s, v.z);
}

static void hash_q(Hash* s, GeomQuat q) {
  hash_f(s, q.x);
  hash_f(s, q.y);
  hash_f(s, q.z);
  hash_f(s, q.w);
}

static void hash_m(Hash* s, const GeomMat4* m) {
  for (int i = 0; i < 16; i++) hash_f(s, m->m[i]);
}

static void hash_hit(Hash* s, int hit, const GeomSweepHit* h) {
  hash_u32(s, (uint32_t)hit);
  if (!hit) return;
  hash_f(s, h->t);
  hash_v3(s, h->point);
  hash_v3(s, h->normal);
  hash_u32(s, h->tri);
  hash_u32(s, (uint32_t)h->feature | ((uint32_t)h->started_inside << 8));
}

static uint32_t next(Hash* s) {
  uint32_t x = s->rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  s->rng = x;
  return x;
}

/* A float in [lo, hi): 24 random bits scaled by 2^-24, then one multiply and one add. */
static float frand(Hash* s, float lo, float hi) {
  float u = (float)(next(s) >> 8) * (1.0f / 16777216.0f);
  return lo + (hi - lo) * u;
}

static GeomVec3 vrand(Hash* s, float lo, float hi) {
  float x = frand(s, lo, hi), y = frand(s, lo, hi), z = frand(s, lo, hi);
  return geom_v3(x, y, z);
}

static float from_bits(uint32_t u) {
  float f;
  memcpy(&f, &u, sizeof f);
  return f;
}

static void section_trig(Hash* s) {
  /* 2^20 bit patterns spread over all of them (NaNs and infinities included), and 2^19 evenly
   * spaced arguments in [-32, 32) and [-1, 1) */
  for (uint32_t i = 0; i < (1u << 20); i++) {
    float x = from_bits(i * 4099u + 17u);
    float sn, cs;
    geom_sincosf(x, &sn, &cs);
    hash_f(s, geom_sinf(x));
    hash_f(s, geom_cosf(x));
    hash_f(s, sn);
    hash_f(s, cs);
    hash_f(s, geom_tanf(x));
    hash_f(s, geom_atanf(x));
    hash_f(s, geom_asinf(x));
    hash_f(s, geom_acosf(x));
    hash_f(s, geom_atan2f(x, from_bits(i * 2654435761u)));
  }
  for (int32_t i = -(1 << 18); i < (1 << 18); i++) {
    float x = (float)i * (1.0f / 8192.0f);
    float u = (float)i * (1.0f / 262144.0f);
    hash_f(s, geom_sinf(x));
    hash_f(s, geom_cosf(x));
    hash_f(s, geom_tanf(x));
    hash_f(s, geom_atanf(x));
    hash_f(s, geom_asinf(u));
    hash_f(s, geom_acosf(u));
    hash_f(s, geom_atan2f(x, u));
  }
}

static void section_vmq(Hash* s) {
  for (int i = 0; i < 20000; i++) {
    GeomVec3 a = vrand(s, -100, 100), b = vrand(s, -100, 100);
    hash_v3(s, geom_v3_cross(a, b));
    hash_f(s, geom_v3_dot(a, b));
    hash_f(s, geom_v3_len(a));
    hash_v3(s, geom_v3_normalize(a));
    hash_v3(s, geom_v3_lerp(a, b, frand(s, 0, 1)));

    /* one draw per statement: the order a call's arguments are evaluated in isn't fixed */
    GeomVec3 axis_q = vrand(s, -1, 1);
    float angle_q = frand(s, -10, 10);
    GeomVec3 axis_r = vrand(s, -1, 1);
    float angle_r = frand(s, -10, 10);
    GeomQuat q = geom_quat_from_axis_angle(axis_q, angle_q);
    GeomQuat r = geom_quat_from_axis_angle(axis_r, angle_r);
    float t = frand(s, 0, 1);
    hash_q(s, q);
    hash_q(s, geom_quat_mul(q, r));
    hash_q(s, geom_quat_slerp(q, r, t));
    hash_q(s, geom_quat_nlerp(q, r, t));
    hash_q(s, geom_quat_inverse(q));
    hash_v3(s, geom_quat_rotate(q, a));

    GeomMat4 m, n, p, inv;
    geom_mat4_from_trs(a, q, vrand(s, 0.1f, 3), &m);
    geom_quat_to_mat4(r, &n);
    hash_q(s, geom_quat_from_mat4(&n));
    geom_mat4_mul(&m, &n, &p);
    hash_m(s, &p);
    geom_mat4_mul_affine(&m, &n, &p);
    hash_m(s, &p);
    hash_u32(s, (uint32_t)geom_mat4_inverse(&p, &inv));
    hash_m(s, &inv);
    hash_u32(s, (uint32_t)geom_mat4_affine_inverse(&p, &inv));
    hash_m(s, &inv);
    hash_f(s, geom_mat4_determinant(&p));
    geom_mat4_transpose(&p, &inv);
    hash_m(s, &inv);
    hash_v3(s, geom_mat4_transform_point(&p, b));
    hash_v3(s, geom_mat4_transform_dir(&p, b));
    geom_mat4_look_at(a, b, vrand(s, -1, 1), &m);
    hash_m(s, &m);
    float fov = frand(s, 0.2f, 2.5f);
    float aspect = frand(s, 0.5f, 2.5f);
    float near_plane = frand(s, 0.01f, 1);
    float far_plane = frand(s, 10, 1000);
    geom_mat4_perspective(fov, aspect, near_plane, far_plane, (GeomClipDepth)(i & 1), &n);
    hash_m(s, &n);
    geom_mat4_mul(&n, &m, &p);
    GeomVec3 c;
    hash_u32(s, (uint32_t)geom_mat4_project_point(&p, b, &c));
    hash_v3(s, c);
    geom_mat4_rotation_x(t * 7, &m);
    hash_m(s, &m);
    geom_mat4_rotation_y(t * 7, &m);
    hash_m(s, &m);
    geom_mat4_rotation_z(t * 7, &m);
    hash_m(s, &m);
  }
}

static GeomTri tri_rand(Hash* s, float lo, float hi) {
  GeomTri t;
  t.v[0] = vrand(s, lo, hi);
  t.v[1] = vrand(s, lo, hi);
  t.v[2] = vrand(s, lo, hi);
  return t;
}

static void section_query(Hash* s) {
  for (int i = 0; i < 20000; i++) {
    GeomTri t = tri_rand(s, -5, 5);
    GeomVec3 p = vrand(s, -8, 8), q = vrand(s, -8, 8);
    float d = -1.0f;
    hash_u32(s, (uint32_t)geom_tri_is_degenerate(&t));
    hash_v3(s, geom_tri_normal(&t));
    hash_v3(s, geom_closest_point_tri(p, &t));
    hash_u32(s, (uint32_t)geom_segment_tri(p, q, &t, i & 1, &d));
    hash_f(s, d);
    GeomRay ray = geom_ray(p, geom_v3_sub(q, p));
    hash_u32(s, (uint32_t)geom_ray_tri(&ray, &t, 0, &d));
    hash_f(s, d);
    GeomAabb box = geom_aabb_from_tri(&t);
    d = -1.0f;
    hash_u32(s, (uint32_t)geom_ray_aabb(&ray, &box, &d));
    hash_f(s, d);
    hash_u32(s, (uint32_t)geom_segment_aabb(p, q, &box, &d));
    hash_f(s, d);
    GeomSphere sp = geom_sphere(p, frand(s, 0, 6));
    GeomContact c;
    memset(&c, 0, sizeof c);
    hash_u32(s, (uint32_t)geom_sphere_tri(&sp, &t, &c));
    hash_v3(s, c.point);
    hash_v3(s, c.normal);
    hash_f(s, c.depth);
    GeomPlane pl;
    hash_u32(s, (uint32_t)geom_plane_from_points(t.v[0], t.v[1], t.v[2], &pl));
    hash_f(s, geom_plane_distance(pl, p));
    float st;
    hash_v3(s, geom_segment_closest_point(geom_segment(p, q), t.v[0], &st));
    hash_f(s, st);
  }
}

static void section_sweep(Hash* s) {
  static GeomTri tris[64];
  for (int round = 0; round < 400; round++) {
    for (int k = 0; k < 64; k++) {
      tris[k] = tri_rand(s, -10, 10);
      if (k % 9 == 0) tris[k].v[2] = tris[k].v[1]; /* degenerate */
    }
    for (int j = 0; j < 50; j++) {
      GeomVec3 c = vrand(s, -12, 12), m = vrand(s, -15, 15);
      float r = frand(s, 0, 2);
      if (j % 10 == 0) m = geom_v3_zero();
      GeomSweepHit h;
      memset(&h, 0, sizeof h);
      int hit = geom_sweep_sphere_tris(c, r, m, tris, 64, &h);
      hash_hit(s, hit, &h);
      hit = geom_sweep_sphere_tri(c, r, m, &tris[j], &h);
      hash_hit(s, hit, &h);
      GeomVec3 c2 = vrand(s, -10, 10);
      float r2 = frand(s, 0, 3);
      GeomVec3 m2 = vrand(s, -5, 5);
      hit = geom_sweep_sphere_sphere(c, r, m, c2, r2, m2, &h);
      hash_hit(s, hit, &h);
    }
  }
}

#define GRID_TRIS 4000
static GeomTri grid_tris[GRID_TRIS];
static uint32_t grid_cells[32 * 32 + 1];
static uint32_t grid_refs[60000];
static uint32_t grid_out[GRID_TRIS];

static void section_grid(Hash* s) {
  for (int i = 0; i < GRID_TRIS; i++) {
    GeomVec3 c = vrand(s, -200, 200);
    c.y *= 0.05f;
    for (int k = 0; k < 3; k++) grid_tris[i].v[k] = geom_v3_add(c, vrand(s, -4, 4));
  }
  GeomGridDesc d;
  d.tris = grid_tris;
  d.stride = sizeof(GeomTri);
  d.count = GRID_TRIS;
  d.flags_offset = GEOM_GRID_NO_FLAGS;
  d.cells = 32;
  GeomGrid g;
  uint32_t need = geom_grid_refs_needed(&d);
  hash_u32(s, need);
  hash_u32(s, (uint32_t)geom_grid_build(&d, grid_cells, grid_refs, 60000, &g));
  for (uint32_t i = 0; i < 32 * 32 + 1; i++) hash_u32(s, grid_cells[i]);
  for (uint32_t i = 0; i < need && i < 60000; i++) hash_u32(s, grid_refs[i]);
  for (int q = 0; q < 2000; q++) {
    GeomVec3 a = vrand(s, -220, 220), b = vrand(s, -220, 220);
    a.y *= 0.05f, b.y *= 0.05f;
    GeomVec3 lo = geom_v3_min(a, b), hi = geom_v3_add(lo, vrand(s, 0, 30));
    uint32_t n = geom_grid_box(&g, lo, hi, 0, grid_out, GRID_TRIS);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) hash_u32(s, grid_out[i]);
    float r = frand(s, 0, 3);
    n = geom_grid_path(&g, a, b, r, 0, grid_out, GRID_TRIS);
    hash_u32(s, n);
    for (uint32_t i = 0; i < n; i++) hash_u32(s, grid_out[i]);
    GeomGridRayHit rh;
    memset(&rh, 0, sizeof rh);
    int hit = geom_grid_ray(&g, a, b, 0, &rh);
    hash_u32(s, (uint32_t)hit);
    hash_f(s, rh.t);
    hash_v3(s, rh.point);
    hash_v3(s, rh.normal);
    hash_u32(s, rh.tri | ((uint32_t)rh.back << 31));
    GeomSweepHit h;
    memset(&h, 0, sizeof h);
    hit = geom_grid_sweep_sphere(&g, a, r, geom_v3_sub(b, a), 0, &h);
    hash_hit(s, hit, &h);
  }
}

static void section_exp2(Hash* s) {
  /* 2^20 bit patterns spread over all of them, every 1/4096 over [-152, 130), and every 1/65536
   * over [-10, 10) where callers use it */
  for (uint32_t i = 0; i < (1u << 20); i++) hash_f(s, geom_exp2f(from_bits(i * 4099u + 17u)));
  for (int32_t i = -152 * 4096; i < 130 * 4096; i++) hash_f(s, geom_exp2f((float)i * (1.0f / 4096.0f)));
  for (int32_t i = -10 * 65536; i < 10 * 65536; i++) hash_f(s, geom_exp2f((float)i * (1.0f / 65536.0f)));
}

#if GEOM_DTAB
static void hash_dtab_tables(Hash* s, int first_id, int end_id) {
  for (int id = first_id; id < end_id; id++) {
    const GeomDtabTable* t = geom_dtab_table(id);
    hash_u32(s, (uint32_t)t->first);
    hash_u32(s, (uint32_t)t->count);
    for (int i = 0; i < t->count; i++) {
      uint64_t u;
      memcpy(&u, &t->values[i], sizeof u);
      hash_u32(s, (uint32_t)u);
      hash_u32(s, (uint32_t)(u >> 32));
    }
  }
}

/* every core table entry, low word first, with each table's first input and count; the same
 * with or without GEOM_DTAB_LIBM, since that changes only what the functions return */
static void section_dtab(Hash* s) { hash_dtab_tables(s, 0, GEOM_DTAB_TABLE_COUNT); }
#endif

#if GEOM_DTAB_EXTENDED
/* the extended tables the same way, in a section of their own so the core section's digest is
 * the same whether they're built or not */
static void section_dtab_ext(Hash* s) { hash_dtab_tables(s, GEOM_DTAB_TABLE_COUNT, GEOM_DTAB_TABLE_ALL); }
#endif

#if GEOM_FX
/* sine and cosine of every angle in a turn and of 2^16 int32 angles spread over the whole range,
 * then 2^x for every x in [-18, 16) in Q16 and for the same spread. It draws nothing from the
 * random generator, so its digest doesn't depend on where it sits in the list, and
 * scripts/gen_fx_tables.py prints the same value from its correctly rounded references. */
static void section_fx(Hash* s) {
  for (int32_t u = 0; u < 65536; u++) hash_u32(s, (uint32_t)geom_fx_sin(u));
  for (int32_t u = 0; u < 65536; u++) hash_u32(s, (uint32_t)geom_fx_cos(u));
  for (uint32_t i = 0; i < 65536u; i++) {
    int32_t a = (int32_t)(i * 0x9E3779B1u);
    hash_u32(s, (uint32_t)geom_fx_sin(a));
    hash_u32(s, (uint32_t)geom_fx_cos(a));
  }
  for (int32_t x = -18 * 65536; x < 16 * 65536; x++) hash_u32(s, (uint32_t)geom_fx_exp2(x));
  for (uint32_t i = 0; i < 65536u; i++) hash_u32(s, (uint32_t)geom_fx_exp2((int32_t)(i * 0x9E3779B1u)));
}
#endif

#if GEOM_F64
/* The bits as they are, NaNs included, since the f64 module returns only one. */
static void hash_d(Hash* s, double d) {
  uint64_t u;
  memcpy(&u, &d, sizeof u);
  hash_u32(s, (uint32_t)u);
  hash_u32(s, (uint32_t)(u >> 32));
}

static double d_from_bits(uint64_t u) {
  double d;
  memcpy(&d, &u, sizeof d);
  return d;
}

/* A double with the given sign bit and exponent field and 52 bits from r. */
static double d_make(uint64_t sign, uint32_t field, uint64_t r) {
  return d_from_bits(((sign & 1u) << 63) | ((uint64_t)field << 52) | (r & 0xFFFFFFFFFFFFFull));
}

static void f64_all(Hash* s, double x, double y) {
  double sn, cs;
  geom_f64_sincos(x, &sn, &cs);
  hash_d(s, geom_f64_sin(x));
  hash_d(s, geom_f64_cos(x));
  hash_d(s, sn);
  hash_d(s, cs);
  hash_d(s, geom_f64_tan(x));
  hash_d(s, geom_f64_asin(x));
  hash_d(s, geom_f64_acos(x));
  hash_d(s, geom_f64_atan(x));
  hash_d(s, geom_f64_atan2(x, y));
  hash_d(s, geom_f64_exp(x));
  hash_d(s, geom_f64_exp2(x));
  hash_d(s, geom_f64_log(x));
  hash_d(s, geom_f64_log2(x));
  hash_d(s, geom_f64_pow(x, y));
}

/* Every f64 function on: all pairs of 24 special values; 2^17 bit patterns spread over all
 * doubles; 2^17 numbers of ordinary size, |x| from 2^-16 to 2^16; and 2^16 each close to 1, in
 * [-1, 1) and in [-745, 745). The inputs are made from bits, and it draws nothing from the shared
 * generator, so its digest doesn't depend on where it sits in the list. */
static void section_f64(Hash* s) {
  static const uint64_t special[24] = {
      0x0000000000000000ull, 0x8000000000000000ull, 0x3FF0000000000000ull, 0xBFF0000000000000ull,
      0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull, 0xFFFC000000001234ull,
      0x7FF0000000000001ull, 0x0000000000000001ull, 0x8000000000000001ull, 0x000FFFFFFFFFFFFFull,
      0x0010000000000000ull, 0x7FEFFFFFFFFFFFFFull, 0xFFEFFFFFFFFFFFFFull, 0x4000000000000000ull,
      0xC008000000000000ull, 0x3FE0000000000000ull, 0xBFE0000000000000ull, 0x3FF921FB54442D18ull,
      0x400921FB54442D18ull, 0x4340000000000001ull, 0x3FEFFFFFFFFFFFFFull, 0x3FF0000000000001ull,
  };
  for (int i = 0; i < 24; i++)
    for (int j = 0; j < 24; j++) f64_all(s, d_from_bits(special[i]), d_from_bits(special[j]));
  uint64_t a = 0x243F6A8885A308D3ull;
  for (uint32_t i = 0; i < (1u << 17); i++) {
    a = a * 6364136223846793005ull + 1442695040888963407ull;
    uint64_t u = a ^ (a >> 32), v = (u * 0x9E3779B97F4A7C15ull) ^ (u >> 29);
    f64_all(s, d_from_bits(u), d_from_bits(v));
    f64_all(s, d_make(u >> 63, 1007u + (uint32_t)((u >> 52) & 31u), u), d_make(v >> 63, 1018u + (uint32_t)((v >> 52) & 7u), v));
    if (i & 1u) continue;
    double w = d_make(0, 1023, v) - 1.0; /* [0, 1) in steps of 2^-52 */
    double one = d_make(0, 1023, u >> 7);
    f64_all(s, (i & 2u) ? one : 2.0 - one, d_make(v >> 63, 1023u + (uint32_t)((v >> 52) & 15u), v));
    f64_all(s, (i & 2u) ? w : w - 1.0, w);
    f64_all(s, (w - 0.5) * 1490.0, (w - 0.5) * 8.0);
  }
}
#endif

#if GEOM_F64
/* The digest listed for GEOM_F64_REVISION, or 0 when the list doesn't end with that revision or
 * isn't numbered 1, 2, 3 and so on. */
static uint64_t f64_expected_digest(void) {
  for (int i = 0; i < F64_REVISION_COUNT; i++)
    if (f64_revisions[i].revision != i + 1) return 0;
  return F64_REVISION_COUNT == GEOM_F64_REVISION ? f64_revisions[F64_REVISION_COUNT - 1].digest : 0;
}
#endif

typedef struct Section {
  const char* name;
  void (*run)(Hash* s);
} Section;

static const Section sections[] = {
    {"trig", section_trig},
    {"vec, mat4 and quat", section_vmq},
    {"shapes and queries", section_query},
    {"sweeps", section_sweep},
    {"grid", section_grid},
    {"exp2", section_exp2},
#if GEOM_DTAB
    {"dtab tables", section_dtab},
#endif
#if GEOM_DTAB_EXTENDED
    {"dtab extended", section_dtab_ext},
#endif
#if GEOM_FX
    {"fx", section_fx},
#endif
#if GEOM_F64
    {"f64", section_f64},
#endif
};

int geom_determinism_run(int print_all) {
  int bad = 0;
  for (size_t i = 0; i < sizeof sections / sizeof sections[0]; i++) {
    Hash s;
    s.h = 0xCBF29CE484222325ull;
    s.rng = 0x9E3779B9u + (uint32_t)i;
    sections[i].run(&s);
    uint64_t want = expected[i];
#if GEOM_F64
    if (sections[i].run == section_f64) want = f64_expected_digest();
#endif
    int ok = s.h == want;
    if (!ok) bad++;
    if (print_all || !ok) {
      printf("geom digest %-20s %08lx%08lx %s\n", sections[i].name, (unsigned long)(s.h >> 32),
             (unsigned long)(s.h & 0xFFFFFFFFu), ok ? "ok" : "MISMATCH");
    }
#if GEOM_F64
    if (!ok && sections[i].run == section_f64)
      printf("  This isn't the digest test/f64/f64_revisions.h has for GEOM_F64_REVISION %d. If the\n"
             "  results are meant to change, raise GEOM_F64_REVISION and add the new digest there.\n",
             GEOM_F64_REVISION);
#endif
  }
  printf("geom determinism: %s\n", bad ? "FAILED" : "all digests match");
  return bad ? 1 : 0;
}
