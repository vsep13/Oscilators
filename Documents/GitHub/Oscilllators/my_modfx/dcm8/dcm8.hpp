#pragma once

#include "usermodfx.h"

struct DCM8 {
  // Parameters
  float rate_param;
  float bits_param;

  // State
  float rate_accum;
  float hold_L;
  float hold_R;

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
