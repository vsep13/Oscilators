#include "eternal.hpp"
#include "utils/float_math.h"

static Eternal s_eternal;

__sdram float s_eternal_ram[Eternal::kDelaySize];

void Eternal::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_buffer = s_eternal_ram;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;
  write_pos = 0;
  for (int i = 0; i < kDelaySize; i++) {
    delay_buffer[i] = 0.0f;
  }
}

void Eternal::Process(const float *main_xn, float *main_yn, const float *sub_xn,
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

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_buffer[write_pos] = in_mono;

    // LFO Phase
    lfo_phase += speed;
    if (lfo_phase >= 1.0f)
      lfo_phase -= 1.0f;

    // Voice 1
    float p1 = lfo_phase;
    float d1 = 240.0f + p1 * depth;
    float amp1 = fastsinf(p1 * 3.14159f);

    // Voice 2
    float p2 = lfo_phase + 0.5f;
    if (p2 >= 1.0f)
      p2 -= 1.0f;
    float d2 = 240.0f + p2 * depth;
    float amp2 = fastsinf(p2 * 3.14159f);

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

    float wet = read_delay(d1) * amp1 + read_delay(d2) * amp2;

    // Normalize (sum of amps can be > 1, max sqrt(2)?)
    // sin(x) + sin(x+pi/2) = sin(x) + cos(x) -> max 1.414
    wet *= 0.707f;

    // Mix 50/50
    *y++ = (in_L + wet) * 0.5f;
    *y++ = (in_R + wet) * 0.5f;

    // Increment Write Pos
    write_pos++;
    if (write_pos >= kDelaySize)
      write_pos = 0;
  }
}

void Eternal::OnParam(uint8_t index, int32_t value) {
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
  s_eternal.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_eternal.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_eternal.OnParam(index, value);
}
}
