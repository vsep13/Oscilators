#pragma once

#include "userosc.h"
#include <cstdint>

struct ModelD {
  // Parameters
  float mix;        // Shape: 0.0 (Osc1 only) -> 1.0 (Osc 1+2+3)
  float detune;     // Shift-Shape: Detune amount
  uint8_t waveform; // Param 1: 0=Saw, 1=Tri, 2=Pulse, 3=Shark
  float sub_level;  // Param 2: Sub/Noise level
  float drift_amt;  // Param 3: Analog Drift amount

  // Oscillator State
  float phi[3];  // Phases for Osc 1, 2, 3
  float phi_sub; // Phase for Sub-osc

  // Drift State
  uint32_t rng_state;
  float drift_val[3];    // Current drift offset for each osc
  float drift_target[3]; // Target drift offset

  // Methods
  void Init(const user_osc_param_t *const params);
  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);
  void OnParam(uint16_t index, uint16_t value);

  // Helper for PolyBLEP
  float PolyBLEP(float t, float dt);
};
