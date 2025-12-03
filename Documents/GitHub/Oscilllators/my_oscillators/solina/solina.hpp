#pragma once

#include "userosc.h"

// Phaser struct
struct Phaser {
  float lfo_phase;
  float lfo_inc;
  float allpass_buffer[6];

  void Init(float sample_rate) {
    lfo_phase = 0.f;
    lfo_inc = 0.f;
    for (int i = 0; i < 6; ++i)
      allpass_buffer[i] = 0.f;
  }
};

// BBD Chorus Struct
struct BBDChorus {
  static const int k_delay_len = 1024;
  float delay_buffer[k_delay_len];
  int write_idx;
  float lfo_phase;
  float lfo_inc;

  void Init() {
    for (int i = 0; i < k_delay_len; ++i)
      delay_buffer[i] = 0.f;
    write_idx = 0;
    lfo_phase = 0.f;
    lfo_inc = 0.f;
  }
};

// State Variable Filter for Formant Voicing
struct SVF {
  float low, band, high, notch;
  float q, f;

  void Init() {
    low = band = high = notch = 0.f;
    q = 0.5f;
    f = 0.1f;
  }

  // Calculate coefficients (Call once per block or when parameters change)
  inline void SetCoeffs(float cutoff, float res) {
    f = 2.f * sinf(3.14159265f * cutoff);
    q = 1.f / res;
  }

  // Chamberlin SVF (Per sample)
  inline float Process(float in) {
    low = low + f * band;
    high = in - low - q * band;
    band = band + f * high;
    notch = high + low;

    return band; // Bandpass for formant
  }
};

// Triple Chorus (Ensemble) struct
struct Chorus {
  static const int k_delay_len = 1024;
  float delay_buffer[3][k_delay_len];
  int write_idx;

  float lfo_phase_slow; // Triangle
  float lfo_phase_fast; // Sine

  void Init(void) {
    for (int i = 0; i < 3; ++i) {
      for (int j = 0; j < k_delay_len; ++j) {
        delay_buffer[i][j] = 0.f;
      }
    }
    write_idx = 0;
    lfo_phase_slow = 0.f;
    lfo_phase_fast = 0.f;
  }
};

struct Solina {
  // Phase accumulator
  float phase;

  // Parameters
  float shape_val;       // Formant (Filter Cutoff)
  float shift_shape_val; // Ensemble Mix

  float vib_depth;
  float chorus_rate;
  float chorus_depth;
  float phaser_mix;
  float phaser_speed;

  // Effects
  Chorus chorus; // Ensemble
  BBDChorus bbd; // New BBD Chorus
  Phaser phaser;
  SVF svf; // Single SVF for Viola

  // Constants
  const float sample_rate_ = 48000.f;

  // Solina Ensemble Rates
  const float k_lfo_slow_rate = 0.6f; // Hz
  const float k_lfo_fast_rate = 6.0f; // Hz

  void Init(void) {
    phase = 0.f;
    shape_val = 0.f;
    shift_shape_val = 0.f;
    vib_depth = 0.f;
    chorus_rate = 0.f;
    chorus_depth = 0.f;
    phaser_mix = 0.f;
    phaser_speed = 0.f;

    chorus.Init();
    bbd.Init();
    phaser.Init(sample_rate_);
    svf.Init();
  }

  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);

  void OnParam(uint16_t index, uint16_t value);
};
