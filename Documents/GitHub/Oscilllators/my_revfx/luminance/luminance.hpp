#pragma once

#include "userrevfx.h"

#define MAX_DELAY_RAM 96000 // 2 seconds at 48kHz

struct Luminance {
  // Parameters
  float time_param;
  float shimmer_param;
  float mix_param;

  // State
  float *delay_ram;
  uint32_t write_pos;

  // Delay Line Offsets
  static const int kComb1Len = 1687;
  static const int kComb2Len = 1601;
  static const int kComb3Len = 2053;
  static const int kComb4Len = 2251;
  static const int kAP1Len = 225;
  static const int kAP2Len = 341;
  static const int kPSLen = 2400; // 50ms for pitch shifter

  int comb1_pos;
  int comb2_pos;
  int comb3_pos;
  int comb4_pos;
  int ap1_pos;
  int ap2_pos;

  float ps_phase;

  void Init(uint32_t platform, uint32_t api);
  void Process(float *xn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
