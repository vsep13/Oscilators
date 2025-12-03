#pragma once

#include "usermodfx.h"

struct Atom {
  // Parameters
  float cutoff_param;
  float res_param;
  float sens_param;

  // State
  float env;
  float lpf;
  float bpf;

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
