#pragma once

#include "userdelfx.h"

#define MAX_DELAY_RAM 192000 // 48000 * 4s (or 2s stereo)
// 192000 * 4 = 768KB. Fits in 2.4MB.

struct Time {
  float time_param;
  float depth_param;
  float mix;

  float *delay_ram;
  uint32_t write_pos;

  // Granular state
  struct Grain {
    float pos;
    float start;
    float size;
    float speed;
    float amp;
    bool active;
  };

  static const int kNumGrains = 16;
  Grain grains[kNumGrains];
  float spawn_timer;

  void Init(uint32_t platform, uint32_t api);
  void Process(float *xn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
