#pragma once

#include "usermodfx.h"

struct Whirl {
  // Parameters
  float speed_param;
  float depth_param;

  // State
  float lfo_phase;

  // All-pass filters for Phaser
  static const int kStages = 8;
  float ap_state[kStages];

  // Barber-pole needs multiple voices
  static const int kVoices = 4;
  float voice_phases[kVoices];

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
