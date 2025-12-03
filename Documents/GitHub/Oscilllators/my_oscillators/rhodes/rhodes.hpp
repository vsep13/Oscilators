#pragma once

#include "userosc.h"

// Wavetable Constants
#define k_wave_size 256
#define k_wave_mask (k_wave_size - 1)

struct Rhodes {
  // Oscillators
  float phase;
  float tine_phase;
  float sub_phase; // Sub Oscillator

  // Tine Envelope
  float tine_env;
  float tine_dec;

  // Cabinet Sim
  float lpf_val;

  // Parameters
  float hammer_hardness; // Shape
  float pickup_pos;      // Shift Shape

  float trem_depth;
  float trem_speed;
  // float phaser_mix; // REMOVED V29
  // float phaser_speed; // REMOVED V29
  float drive_val;
  float sub_mix; // Sub Oscillator Level
  float trem_phase;
  float trem_inc;

  // Phaser phaser; // REMOVED V29

  // Sample Rate
  float sample_rate_;

  void Init() {
    phase = 0.f;
    tine_phase = 0.f;
    sub_phase = 0.f;

    tine_env = 0.f;
    tine_dec = 0.9995f; // Approx 1-2s decay at 48kHz

    trem_phase = 0.f;
    trem_inc = 0.f;

    sample_rate_ = 48000.f; // CRITICAL FIX: Initialize sample rate

    // Defaults
    hammer_hardness = 0.5f;
    pickup_pos = 0.5f;

    trem_depth = 0.f;
    trem_speed = 0.2f;
    // phaser_mix = 0.5f; // REMOVED V29
    // phaser_speed = 0.3f; // REMOVED V29
    drive_val = 0.f;
    sub_mix = 0.f;
  }

  void Cycle(const user_osc_param_t *const params, int32_t *yn,
             const uint32_t frames);

  void OnParam(uint16_t index, uint16_t value);
  void OnNoteOn();
  void OnNoteOff();
};
