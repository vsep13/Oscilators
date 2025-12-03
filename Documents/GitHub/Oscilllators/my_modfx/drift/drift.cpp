#include "drift.hpp"
#include "utils/float_math.h"

static Drift s_drift;

__sdram float s_drift_ram[Drift::kDelaySize];

// Helper: Random float 0..1 (LCG)
static uint32_t s_rand_seed = 1;
static inline float random_f() {
  s_rand_seed = s_rand_seed * 1664525 + 1013904223;
  return (float)s_rand_seed / 4294967296.0f;
}

void Drift::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_buffer = s_drift_ram;
  speed_param = 0.5f;
  depth_param = 0.5f;
  drift_L = 0.0f;
  drift_R = 0.0f;
  write_pos = 0;
  for (int i = 0; i < kDelaySize; i++) {
    delay_buffer[i] = 0.0f;
  }
}

void Drift::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                    float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Parameters
  float speed = speed_param * 0.01f;
  float depth = depth_param * 200.0f; // +/- 4ms

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_buffer[write_pos] = in_mono;

    // Update Drift (Random Walk)
    drift_L += (random_f() - 0.5f) * speed;
    drift_L *= 0.999f; // Leak
    drift_L = clip1m1f(drift_L);

    drift_R += (random_f() - 0.5f) * speed;
    drift_R *= 0.999f; // Leak
    drift_R = clip1m1f(drift_R);

    // Calculate Delay Times
    float base_delay = 240.0f; // 5ms
    float d_L = base_delay + drift_L * depth;
    float d_R = base_delay + drift_R * depth;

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

    float wet_L = read_delay(d_L);
    float wet_R = read_delay(d_R);

    // Mix 50/50
    *y++ = (in_L + wet_L) * 0.5f;
    *y++ = (in_R + wet_R) * 0.5f;

    // Increment Write Pos
    write_pos++;
    if (write_pos >= kDelaySize)
      write_pos = 0;
  }
}

void Drift::OnParam(uint8_t index, int32_t value) {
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
  s_drift.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_drift.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_drift.OnParam(index, value);
}
}
