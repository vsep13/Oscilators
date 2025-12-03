#pragma once

#include "usermodfx.h"

enum CorrosionAlgo {
  kAlgoSoftClip = 0,
  kAlgoHardClip,
  kAlgoFoldback,
  kAlgoBitCrush,
  kAlgoRectify,
  kNumAlgos
};

struct Corrosion {
  float drive;
  float mix;
  uint8_t algo;

  void Init(uint32_t platform, uint32_t api);
  void Process(const float *main_xn, float *main_yn, const float *sub_xn,
               float *sub_yn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
