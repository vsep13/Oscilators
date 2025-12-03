#pragma once

#include "userosc.h"

struct ObxaState {
  // Phase accumulators
  float phi_a;
  float phi_b;

  // Drift / Slop state
  uint32_t rng_state; // Simple LCG for internal randomness
  float voice_slop_a; // Static offset for A (cents)
  float voice_slop_b; // Static offset for B (cents)

  // Slow Drift LFO
  float drift_phi;
  float drift_val; // Current smoothed drift value

  // Vibrato LFO
  float vib_phi;

  // Parameters
  float p_detune;  // OSC2 Detune (cents)
  float p_slop;    // Slop amount (0-1)
  float p_drift;   // Drift amount (0-1)
  float p_mix;     // Mix balance (0-1, 0.5 = equal)
  float p_vibrato; // Vibrato amount (0-1)
  float p_drive;   // Overdrive amount (0-1)

  // Shape params
  float shape;
  float shiftshape;

  // Output LPF state
  float lpf_state;
};

enum {
  k_param_detune = 0,
  k_param_slop,
  k_param_drift,
  k_param_mix,
  k_param_vibrato,
  k_param_drive,
  k_num_params
};
