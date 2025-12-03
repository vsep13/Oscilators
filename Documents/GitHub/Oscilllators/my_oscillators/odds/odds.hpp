#pragma once

#include "userosc.h"

struct Odds {
  // Oscillators
  float phase1;
  float phase2;

  // State
  bool note_on;
  float env_val;
  bool trigger_state; // Did the note trigger?

  // Random State per Note
  float rnd_pitch_offset; // In semitones
  float rnd_shape_offset;
  float rnd_shift_offset;

  // Filter State
  float lpf_state;

  // Parameters
  int mode;          // 0=VA, 1=FM, 2=Ring, 3=LoFi
  float probability; // 0-1
  float random_amt;  // 0-1
  float cutoff_val;
  float res_val;
  float release_val;

  float shape_val;
  float shift_shape_val;

  void Init() {
    phase1 = 0.f;
    phase2 = 0.f;

    note_on = false;
    env_val = 0.f;
    trigger_state = false;

    rnd_pitch_offset = 0.f;
    rnd_shape_offset = 0.f;
    rnd_shift_offset = 0.f;

    lpf_state = 0.f;

    mode = 0;
    probability = 1.0f;
    random_amt = 0.f;
    cutoff_val = 1.0f;
    res_val = 0.f;
    release_val = 0.f;

    shape_val = 0.f;
    shift_shape_val = 0.f;
  }

  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);
  void OnParam(uint16_t index, uint16_t value);
  void OnNoteOn(const user_osc_param_t *const params);
  void OnNoteOff(const user_osc_param_t *const params);
};
