#include "integer.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Integer s_integer;

void Integer::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  time_param = 0.5f;
  depth_param = 0.0f;
  mix_param = 0.5f;

  rate_accum = 0.0f;
  hold_sample = 0.0f;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Integer::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Delay Time: 10ms to 1s
  float delay_time = 480.0f + time_param * 47520.0f;

  // Rate: 1.0 to 0.05
  float rate = 1.0f - depth_param * 0.95f;

  // Bits: 16 to 4
  float bits = 16.0f - depth_param * 12.0f;
  float levels = fasterpow2f(bits);
  float inv_levels = 1.0f / levels;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Sample Rate Reduction
    rate_accum += rate;
    if (rate_accum >= 1.0f) {
      rate_accum -= 1.0f;
      hold_sample = in_mono;

      // Bit Reduction
      // Scale to 0..1? Audio is -1..1
      float s_norm = (hold_sample + 1.0f) * 0.5f;
      s_norm = si_floorf(s_norm * levels) * inv_levels;
      hold_sample = s_norm * 2.0f - 1.0f;
    }

    // Write to buffer
    delay_ram[write_pos] = hold_sample;

    // Read from buffer
    float r_idx = (float)write_pos - delay_time;
    if (r_idx < 0)
      r_idx += MAX_DELAY_RAM;

    int idx = (int)r_idx;
    float frac = r_idx - idx;
    int idx2 = (idx + 1);
    if (idx2 >= MAX_DELAY_RAM)
      idx2 = 0;

    float wet = delay_ram[idx] * (1.0f - frac) + delay_ram[idx2] * frac;

    *x = in_L * (1.0f - mix_param) + wet * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet * mix_param;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Integer::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Time
    time_param = val_f;
    break;
  case k_user_delfx_param_depth: // Degrade
    depth_param = val_f;
    break;
  case k_user_delfx_param_shift_depth: // Mix
    mix_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void DELFX_INIT(uint32_t platform, uint32_t api) {
  s_integer.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) {
  s_integer.Process(xn, frames);
}
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_integer.OnParam(index, value);
}
}
