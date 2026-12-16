/* Units, the random generator and the damped oscillator (spec A6). */
#include "gf_internal.h"

float geom_gf_meters(float m) { return m * 4096.0f; }

float geom_gf_to_meters(float u) { return u / 4096.0f; }

float geom_gf_rad_to_turn(float r) { return r * gf_from_bits(0x4622f983u); }

float geom_gf_turn_to_rad(float a) { return a * gf_from_bits(0x38c90fdbu); }

void geom_gf_rng_seed(GeomGfRng* g, float f) { g->r = 0x3f800000u | (gf_bits(f) & 0x007fffffu); }

float geom_gf_rng_next(GeomGfRng* g) {
  if (g->replay) return g->replay(g->replay_ctx);
  uint32_t cur = g->r;
  uint32_t x = (cur >> 4) & 1u;
  uint32_t y = (cur >> 22) & 1u;
  uint32_t n = (cur << 1) ^ x ^ y;
  if (g->host) n ^= g->host(g->host_ctx);
  g->r = 0x3f800000u | (n & 0x007fffffu);
  return gf_from_bits(cur) - 1.0f;
}

float geom_gf_rng_range(GeomGfRng* g, float lo, float hi) {
  float d = hi - lo;
  float v = geom_gf_rng_next(g);
  return lo + (v * d);
}

int geom_gf_osc_active(const GeomGfOsc* s) { return s->amp < 0.0f || s->amp > 0.0f; }

void geom_gf_osc_clear(GeomGfOsc* s) {
  s->period = 0.0f;
  s->duration = 0.0f;
  s->amp = 0.0f;
  s->damp_amp = 0.0f;
  s->damp_period = 0.0f;
  s->last = 0.0f;
}

/* e = elapsed ticks; returns ph, the time into the current period */
static float osc_phase(const GeomGfOsc* s, int64_t now, float* e_out) {
  float e = geom_gf_to_float((int64_t)((uint64_t)now - (uint64_t)s->start));
  float p = s->period;
  float q = geom_gf_checked_div(e, p);
  float k = geom_gf_to_float(geom_gf_to_int(q));
  *e_out = e;
  return e - (k * p);
}

float geom_gf_osc_sample(const GeomGfOsc* s, int64_t now) {
  if (!geom_gf_osc_active(s)) return 0.0f;
  float e;
  float ph = osc_phase(s, now, &e);
  float a = geom_gf_checked_div(65536.0f * ph, s->period);
  float f = geom_gf_checked_div(s->duration - e, s->duration);
  return geom_gf_tsin(a) * (s->amp * f);
}

float geom_gf_osc_update(GeomGfOsc* s, int64_t now) {
  if (!geom_gf_osc_active(s)) return 0.0f;
  float e;
  float ph = osc_phase(s, now, &e);
  if ((e - s->last) >= s->period) {
    s->amp = s->amp * s->damp_amp;
    s->period = s->period * s->damp_period;
    s->last = e;
    if (s->damp_period < 0.0f) geom_gf_osc_clear(s);
  }
  if (e >= s->duration) geom_gf_osc_clear(s);
  float a = geom_gf_checked_div(65536.0f * ph, s->period);
  float f = geom_gf_checked_div(s->duration - e, s->duration);
  return geom_gf_tsin(a) * (s->amp * f);
}

void geom_gf_osc_stop_soon(GeomGfOsc* s) {
  if (geom_gf_osc_active(s)) s->damp_period = -1.0f;
}

void geom_gf_osc_start(GeomGfOsc* s, float amplitude, int32_t period_ticks, int32_t duration_ticks, float damp_amp,
                       float damp_period, int64_t now, int64_t start_tick) {
  if (geom_gf_abs_cmp(geom_gf_checked_div(s->amp, 5.0f)) >= geom_gf_abs_cmp(geom_gf_osc_sample(s, now))) {
    s->amp = amplitude;
    s->period = geom_gf_to_float(period_ticks);
    s->duration = geom_gf_to_float(duration_ticks);
    s->damp_amp = damp_amp;
    s->damp_period = damp_period;
    s->last = 0.0f;
    s->start = start_tick;
  }
}
