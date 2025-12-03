#pragma once

#include "userdelfx.h"

#define MAX_DELAY_RAM 96000 // 2 seconds at 48kHz

struct Grain {
  bool active;
  float start_pos;
  float play_pos;
  float speed;
};

struct Finite {
  // Parameters
  float pitch_param;
  float fine_param;
  float mix_param;

  // State
  float *delay_ram;
  uint32_t write_pos;

  static const int kNumGrains = 4;
  Grain grains[kNumGrains];
  float spawn_timer;

  void Init(uint32_t platform, uint32_t api);
  void Process(float *xn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
