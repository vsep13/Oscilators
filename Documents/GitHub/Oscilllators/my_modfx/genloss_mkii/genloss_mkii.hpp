#pragma once

#include "dsp/biquad.hpp"
#include "dsp/delayline.hpp"
#include "usermodfx.h"

// Constants
#define MAX_DELAY_SAMPLES 4800 // 100ms at 48kHz
#define LFO_TABLE_SIZE 256

// Fast Sine Approximation (Bhaskara I)
// Valid for range [0, PI]
inline float fast_sin(float x) {
  // Normalize to 0..1 range for convenience if needed, but Bhaskara uses
  // radians. x is in 0..PI. sin(x) ~= 16 * x * (PI - x) / (5 * PI^2 - 4 * x *
  // (PI - x))
  const float kPI = 3.14159265f;
  const float kPI_SQ_5 = 49.348022f; // 5 * PI^2

  float num = 16.f * x * (kPI - x);
  float den = kPI_SQ_5 - 4.f * x * (kPI - x);
  return num / den;
}

// Resonant State Variable Filter
struct SVF {
  float low, band, high, notch;
  float q, f;

  void set(float cutoff, float res) {
    // cutoff 0..0.5
    // f = 2.0f * sin(PI * cutoff)
    float angle = 3.14159f * cutoff;
    f = 2.0f * fast_sin(angle);
    q = res; // 0..1 (1 is max res)
  }

  void process(float &x) {
    low = low + f * band;
    high = x - low - q * band;
    band = band + f * high;
    notch = high + low;
  }
};

struct GenLossState {
  // Delay Lines
  dsp::DelayLine s_delay_ram_l;
  dsp::DelayLine s_delay_ram_r;
  float *delay_buffer_l;
  float *delay_buffer_r;

  // LFOs
  float wow_phase;
  float flutter_phase;
  float wow_val;
  float flutter_val;
  uint32_t rng_state;

  // Parameters
  float p_time;  // 0-1
  float p_depth; // 0-1

  // Failure State
  float drop_timer;
  bool dropping;

  // Filters
  SVF svf_l, svf_r;

  // Decimator
  float dec_accum;
};

// EQ Models (Simplified Biquad Coeffs for 48kHz)
enum { MODEL_CPR3300 = 0, MODEL_GEN2, MODEL_DICTATRON, MODEL_COUNT };
