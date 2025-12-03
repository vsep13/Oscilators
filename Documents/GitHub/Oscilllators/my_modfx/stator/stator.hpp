#pragma once

#include "usermodfx.h"

struct Stator {
  // Parameters
  float speed_param;
  float depth_param;

  // State
  float lfo_phase;
  float flutter_phase;

  static const int kDelaySize = 4096;
  float *delay_buffer;
  uint32_t write_pos;

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
