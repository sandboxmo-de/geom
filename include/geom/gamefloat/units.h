/* geom/gamefloat/units.h: game units, the shift-register random generator and the damped
 * oscillator (spec A6). Spec names are in brackets. */
#ifndef GEOM_GAMEFLOAT_UNITS_H
#define GEOM_GAMEFLOAT_UNITS_H

#include "geom/gamefloat/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Distances: 4096 units to a meter. Angles: 65536 units to a turn. Time: 300 ticks a second,
 * 5 ticks to a 60 Hz frame. */
#define GEOM_GF_UNITS_PER_METER 4096.0f
#define GEOM_GF_UNITS_PER_TURN 65536.0f
#define GEOM_GF_TICKS_PER_SECOND 300
#define GEOM_GF_FRAMES_PER_SECOND 60
#define GEOM_GF_TICKS_PER_FRAME 5

/* [meters] m * 4096. [to_meters] u / 4096. */
float geom_gf_meters(float m);
float geom_gf_to_meters(float u);
/* [rad_to_turn] r * 10430.3779 (0x4622f983). [turn_to_rad] a * 9.58738019e-05 (0x38c90fdb),
 * one ulp above the constant the trig functions use internally. */
float geom_gf_rad_to_turn(float r);
float geom_gf_turn_to_rad(float a);

/* The random generator: a 23-bit shift register kept in the mantissa of a float in [1, 2).
 *
 * host, when set, returns a 32-bit value per step that's XORed into the register (a host can
 * feed the C library's rand(), or a replay its recorded values). replay, when set, supplies
 * each draw itself and the register stays where it is. */
typedef uint32_t (*GeomGfRngHostFn)(void* ctx);
typedef float (*GeomGfRngReplayFn)(void* ctx);

typedef struct GeomGfRng {
  uint32_t r; /* always 0x3f800000 | 23 bits */
  GeomGfRngHostFn host;
  void* host_ctx;
  GeomGfRngReplayFn replay;
  void* replay_ctx;
} GeomGfRng;

/* [rng_seed] r = 0x3f800000 | the mantissa bits of f. Leaves the sources alone. */
void geom_gf_rng_seed(GeomGfRng* g, float f);
/* [rng_next] A draw in [0, 1): the register's value before the step, minus 1. */
float geom_gf_rng_next(GeomGfRng* g);
/* [rng_range] lo + draw * (hi - lo). */
float geom_gf_rng_range(GeomGfRng* g, float lo, float hi);

/* The damped oscillator: a sine whose amplitude and period are multiplied by damp_amp and
 * damp_period once a period. The layout (32 bytes) is part of the interface. */
typedef struct GeomGfOsc {
  int64_t start;     /* the tick it started at */
  float period;      /* ticks */
  float duration;    /* ticks */
  float amp;         /* current amplitude */
  float damp_amp;    /* applied to amp each period */
  float damp_period; /* applied to period each period; negative stops it at the next step */
  float last;        /* elapsed ticks at the last damping step */
} GeomGfOsc;

GEOM_STATIC_ASSERT(sizeof(GeomGfOsc) == 32, gf_osc_size);
GEOM_STATIC_ASSERT(offsetof(GeomGfOsc, period) == 8 && offsetof(GeomGfOsc, last) == 28, gf_osc_layout);

/* [active] amp < 0 or amp > 0. */
int geom_gf_osc_active(const GeomGfOsc* s);
/* [osc_clear] Everything but start becomes 0. */
void geom_gf_osc_clear(GeomGfOsc* s);
/* [osc_sample] The value at tick now, changing nothing. */
float geom_gf_osc_sample(const GeomGfOsc* s, int64_t now);
/* [osc_update] The value at tick now, damping once a period and clearing at the end. */
float geom_gf_osc_update(GeomGfOsc* s, int64_t now);
/* [osc_stop_soon] If active, the next damping step clears it. */
void geom_gf_osc_stop_soon(GeomGfOsc* s);
/* [osc_start] Starts a new oscillation unless the current one is still above a fifth of its
 * amplitude at tick now. start_tick is recorded as the start. */
void geom_gf_osc_start(GeomGfOsc* s, float amplitude, int32_t period_ticks, int32_t duration_ticks, float damp_amp,
                       float damp_period, int64_t now, int64_t start_tick);

#ifdef __cplusplus
}
#endif

#endif
