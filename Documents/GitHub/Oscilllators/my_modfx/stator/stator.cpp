#include "stator.hpp"
#include "utils/float_math.h"

static Stator s_stator;

__sdram float s_stator_ram[Stator::kDelaySize];

void Stator::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_buffer = s_stator_ram;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;
  flutter_phase = 0.0f;
  write_pos = 0;
  for (int i = 0; i < kDelaySize; i++) {
    delay_buffer[i] = 0.0f;
  }
}

void Stator::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                     float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Parameters
  float speed = 0.0001f + speed_param * 0.002f;
  float depth = depth_param * 200.0f; // +/- 4ms

  float flutter_speed = 0.05f; // Fast flutter

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_buffer[write_pos] = in_mono;

    // LFO (Wow)
    lfo_phase += speed;
    if (lfo_phase >= 1.0f)
      lfo_phase -= 1.0f;

    // Flutter
    flutter_phase += flutter_speed;
    if (flutter_phase >= 1.0f)
      flutter_phase -= 1.0f;

    float wow = fastsinf(lfo_phase * 6.28318f);
    float flutter = fastsinf(flutter_phase * 6.28318f) * 0.1f;

    float mod = wow + flutter;

    float d = 240.0f + mod * depth;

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

    float wet = read_delay(d);

    // Mix 50/50
    *y++ = (in_L + wet) * 0.5f;
    *y++ = (in_R + wet) * 0.5f;

    // Increment Write Pos
    write_pos++;
    if (write_pos >= kDelaySize)
      write_pos = 0;
  }
}

void Stator::OnParam(uint8_t index, int32_t value) {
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
  s_stator.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_stator.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_stator.OnParam(index, value);
}
}
