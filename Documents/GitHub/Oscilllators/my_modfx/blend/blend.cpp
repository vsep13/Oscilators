#include "blend.hpp"
#include "utils/float_math.h"

static Blend s_blend;

__sdram float s_delay_ram[Blend::kDelaySize];

void Blend::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_buffer = s_delay_ram;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;
  write_pos = 0;
  for (int i = 0; i < kDelaySize; i++) {
    delay_buffer[i] = 0.0f;
  }
}

void Blend::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                    float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // LFO Rate
  // 0.1Hz to 5Hz?
  float lfo_inc = (0.0001f + speed_param * 0.001f) * 3.14159f;

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_buffer[write_pos] = in_mono;

    // 3 Voices
    float out_L = 0.0f;
    float out_R = 0.0f;

    // Base delay ~10ms
    float base_delay = 480.0f;
    float mod_depth = depth_param * 200.0f; // +/- 4ms

    // Voice 1: Phase 0
    float mod1 = fastsinf(lfo_phase);
    float d1 = base_delay + mod1 * mod_depth;

    // Voice 2: Phase 120 (2pi/3)
    float mod2 = fastsinf(lfo_phase + 2.094f);
    float d2 = base_delay + mod2 * mod_depth;

    // Voice 3: Phase 240 (4pi/3)
    float mod3 = fastsinf(lfo_phase + 4.188f);
    float d3 = base_delay + mod3 * mod_depth;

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

    float v1 = read_delay(d1);
    float v2 = read_delay(d2);
    float v3 = read_delay(d3);

    // Mix
    // Left: v1 + v2? Right: v2 + v3?
    // Or spread them?
    // Let's put v1 Left, v2 Center, v3 Right.
    out_L = v1 + v2 * 0.5f;
    out_R = v3 + v2 * 0.5f;

    // Dry/Wet 50/50
    *y++ = (in_L + out_L) * 0.5f;
    *y++ = (in_R + out_R) * 0.5f;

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

void Blend::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.01f;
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
  s_blend.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_blend.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_blend.OnParam(index, value);
}
}
