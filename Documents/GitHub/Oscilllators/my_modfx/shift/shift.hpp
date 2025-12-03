#pragma once

#include "usermodfx.h"

struct Shift {
  // Parameters
  float shift_param;
  float mix_param;

  // State
  float phase;
  float phase_q; // Quadrature phase

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
