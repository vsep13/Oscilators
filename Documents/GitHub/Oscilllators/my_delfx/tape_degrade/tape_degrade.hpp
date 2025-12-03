#pragma once

#include "dsp/delayline.hpp"
#include "userdelfx.h"
#include "utils/fixed_math.h"

// Constants
#define MAX_DELAY_SAMPLES 48000 // 1000ms at 48kHz
#define LFO_TABLE_SIZE 256

// Simple One-Pole Filter for Tone Shaping
struct OnePole {
  float z1;
  void process(float &x, float coeff) {
    z1 += coeff * (x - z1);
    x = z1;
  }
};

struct TapeDegradeState {
  // Delay Line
  dsp::DelayLine s_delay_ram;
  float *delay_buffer;

  // LFOs for Wow/Flutter
  float wow_phase;
  float flutter_phase;
  uint32_t rng_state;

  // Parameters
  float p_time;  // 0-1 (Delay Time)
  float p_depth; // 0-1 (Feedback + Degrade)

  // Filters
  OnePole lpf;
  OnePole hpf;
};

// Fast Sine Approximation (Bhaskara I)
inline float fast_sin(float x) {
  const float kPI = 3.14159265f;
  const float kPI_SQ_5 = 49.348022f;

  float num = 16.f * x * (kPI - x);
  float den = kPI_SQ_5 - 4.f * x * (kPI - x);
  return num / den;
}

// Soft Clipper (Tanh approximation)
inline float softclip(float x) {
  if (x < -3.0f)
    return -1.0f;
  if (x > 3.0f)
    return 1.0f;
  return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

// White Noise Generator
inline float osc_white(uint32_t &rng_state) {
  rng_state = rng_state * 1664525 + 1013904223;
  return (float)rng_state / (float)0xFFFFFFFF;
}
