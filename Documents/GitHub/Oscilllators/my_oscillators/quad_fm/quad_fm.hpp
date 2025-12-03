#pragma once

#include "userosc.h"

struct Operator {
  float phase;
  float ratio;
  float level;     // Output level (controlled by envelope/velocity/params)
  float feedback;  // Only for Op 4 usually? Or configurable.
  float fb_state;  // Previous sample for feedback
  float fb_state2; // Second previous sample for averaging

  void Init() {
    phase = 0.f;
    ratio = 1.0f;
    level = 0.f;
    feedback = 0.f;
    fb_state = 0.f;
    fb_state2 = 0.f;
  }
};

struct QuadFM {
  // Operators
  Operator ops[4];

  // Global State
  bool note_on;
  float env_val; // Master envelope (Release)

  // Parameters
  int algorithm;
  float feedback_val;
  float release_val;

  // Shape Parameters
  float mod_depth; // Shape: Controls modulation index
  float tone_val;  // Shift Shape: Controls brightness/timbre (maybe Op Level
                   // scaling)

  void Init() {
    for (int i = 0; i < 4; i++)
      ops[i].Init();

    note_on = false;
    env_val = 0.f;

    algorithm = 0;
    feedback_val = 0.f;
    release_val = 0.f;
    mod_depth = 0.f;
    tone_val = 0.f;

    // Default Ratios (Distinct to show off algorithms)
    ops[0].ratio = 1.0f;
    ops[1].ratio = 2.0f;
    ops[2].ratio = 3.0f;
    ops[3].ratio = 4.0f;
  }

  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);
  void OnParam(uint16_t index, uint16_t value);
  void OnNoteOn(const user_osc_param_t *const params);
  void OnNoteOff(const user_osc_param_t *const params);

  // Helper to calculate sine with feedback
  float CalcOp(int op_idx, float mod_input);
};
