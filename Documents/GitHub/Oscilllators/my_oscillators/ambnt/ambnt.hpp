#pragma once

#include "userosc.h"
#include <cstdint>

struct Ambnt {
  // Oscillators
  float phase;
  float phase2;
  float sub_phase;

  // Drift LFO
  float drift_phase;

  // Envelope / State
  float env_val;
  bool note_on;

  // Parameters
  float shape_val; // Mood: 0=Lush (Unison/Consonant), 1=Horror (Dissonant/FM)
  float shift_shape_val; // Texture: 0=Clean, 1=Complex/Noisy

  // Menu Parameters
  float detune_val;
  float sub_mix;
  float space_val; // Release time
  float grit_val;  // Bitcrush/Drive

  void Init() {
    phase = 0.f;
    phase2 = 0.f;
    sub_phase = 0.f;
    drift_phase = 0.f;

    env_val = 0.f;
    note_on = false;

    // Defaults
    shape_val = 0.f;
    shift_shape_val = 0.f;

    detune_val = 0.f;
    sub_mix = 0.f;
    space_val = 0.5f;
    grit_val = 0.f;
  }

  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);
  void OnParam(uint16_t index, uint16_t value);
  void OnNoteOn(const user_osc_param_t *const params);
  void OnNoteOff(const user_osc_param_t *const params);
};
