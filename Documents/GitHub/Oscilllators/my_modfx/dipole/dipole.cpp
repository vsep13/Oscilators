#include "dipole.hpp"
#include "utils/float_math.h"

static Dipole s_dipole;

__sdram float s_dipole_ram[Dipole::kDelaySize];

void Dipole::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_buffer = s_dipole_ram;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;
  write_pos = 0;
  for (int i = 0; i < kDelaySize; i++) {
    delay_buffer[i] = 0.0f;
  }
}

void Dipole::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                     float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // LFO Rate
  float lfo_inc = (0.0001f + speed_param * 0.001f) * 3.14159f;

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_buffer[write_pos] = in_mono;

    // Through-Zero Flanger
    // Fixed Delay: 5ms (240 samples)
    float base_delay = 240.0f;
    // Modulated Delay: 5ms +/- 4ms
    float mod_depth = depth_param * 200.0f;
    float mod = fastsinf(lfo_phase);
    float d_mod = base_delay + mod * mod_depth;
    float d_fixed = base_delay;

    // Read Interpolated
    auto read_delay = [&](float delay) -> float {
      float r_idx = (float)write_pos - delay;
      if (r_idx < 0)
        r_idx += kDelaySize;
      int i = (int)r_idx;
      float frac = r_idx - i;
      int i2 = (i + 1) % kDelaySize;
      return delay_buffer[i] * (1.0f - frac) + delay_buffer[i2] * frac;
    };

    float v_mod = read_delay(d_mod);
    float v_fixed = read_delay(d_fixed);

    // Mix (Sum)
    float out = (v_mod + v_fixed) * 0.5f;

    // Output (100% Wet)
    *y++ = out;
    *y++ = out;

    // Increment Write Pos
    write_pos++;
    if (write_pos >= kDelaySize)
      write_pos = 0;

    // Increment LFO
    lfo_phase += lfo_inc;
    if (lfo_phase > 6.28318f)
      lfo_phase -= 6.28318f;
  }
}

void Dipole::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023
  switch (index) {
  case k_user_modfx_param_time: // Speed
    speed_param = val_f;
    break;
  case k_user_modfx_param_depth: // Depth
    depth_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void MODFX_INIT(uint32_t platform, uint32_t api) {
  s_dipole.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_dipole.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_dipole.OnParam(index, value);
}
}
