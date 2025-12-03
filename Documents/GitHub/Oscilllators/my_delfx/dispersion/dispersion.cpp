#include "dispersion.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Dispersion s_dispersion;

void Dispersion::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  time_param = 0.5f;
  bounce_param = 0.5f;
  mix_param = 0.5f;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Dispersion::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Time: 10ms to 500ms
  float t0 = 480.0f + time_param * 24000.0f;

  // Bounce: 0.1 to 1.5
  float k = 0.1f + bounce_param * 1.4f;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_ram[write_pos] = in_mono;

    // Read Taps
    float wet_L = 0.0f;
    float wet_R = 0.0f;

    float current_delay = t0;
    float amp = 1.0f;

    for (int i = 0; i < 4; i++) {
      float r_idx = (float)write_pos - current_delay;
      if (r_idx < 0)
        r_idx += MAX_DELAY_RAM;

      int idx = (int)r_idx;
      float frac = r_idx - idx;
      int idx2 = (idx + 1);
      if (idx2 >= MAX_DELAY_RAM)
        idx2 = 0;

      float val = delay_ram[idx] * (1.0f - frac) + delay_ram[idx2] * frac;

      wet_L += val * amp;
      wet_R += val * amp;

      // Update delay for next tap
      // t_next = t_current + t0 * k^(i+1)
      // Actually, bouncing ball: t1 = t0, t2 = t1 + t0*k, t3 = t2 + t0*k^2
      current_delay += t0 * fasterpowf(k, (float)(i + 1));

      amp *= 0.8f; // Decay amplitude
    }

    // Normalize?
    wet_L *= 0.4f;
    wet_R *= 0.4f;

    *x = in_L * (1.0f - mix_param) + wet_L * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet_R * mix_param;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Dispersion::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Time
    time_param = val_f;
    break;
  case k_user_delfx_param_depth: // Bounce
    bounce_param = val_f;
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
  s_dispersion.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) {
  s_dispersion.Process(xn, frames);
}
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_dispersion.OnParam(index, value);
}
}
