#pragma once

#include "userrevfx.h"

// Dattorro-style Plate Reverb
// Requires ~10-20KB of delay memory.
// We will use SDRAM to be safe and allow for long decays.
#define MAX_DELAY_RAM 65536 // 64k floats = 256KB

struct Albedo {
  // Audio Buffer
  float *delay_ram;

  // Delay Line Offsets (fixed)
  // Pre-delay: 0
  // Input APFs: 4
  // Tank Left:
  // Tank Right:

  // State
  uint32_t write_pos;

  // Parameters
  float decay;
  float diffusion;
  float mix;

  // Smoothed params
  float damp;

  // Tank State
  float tank_L;
  float tank_R;

  void Init(uint32_t platform, uint32_t api);
  void Process(float *xn, uint32_t frames);
  void OnParam(uint8_t index, int32_t value);
};
