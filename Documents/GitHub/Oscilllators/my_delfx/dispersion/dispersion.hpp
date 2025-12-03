#pragma once

#include "userdelfx.h"

#define MAX_DELAY_RAM 96000 // 2 seconds at 48kHz

struct Dispersion {
  // Parameters
  float time_param;
  float bounce_param;
  float mix_param;

  // State
  float *delay_ram;
  uint32_t write_pos;

  void Init(uint32_t platform, uint32_t api);
  void Process(float *xn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
