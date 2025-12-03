#include "dcm8.hpp"
#include "utils/float_math.h"

static DCM8 s_dcm8;

void DCM8::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  rate_param = 0.0f;
  bits_param = 1.0f; // Full bits
  rate_accum = 0.0f;
  hold_L = 0.0f;
  hold_R = 0.0f;
}

void DCM8::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Calculate Rate and Bits
  // Rate: 1.0 (no reduction) to 50.0 (heavy reduction)
  float rate_val = 1.0f + rate_param * 49.0f;

  // Bits: 16 (no reduction) to 1
  // bits_param 0 -> 16 bits
  // bits_param 1 -> 1 bit
  float bits_val = 16.0f - bits_param * 15.0f;
  if (bits_val < 1.0f)
    bits_val = 1.0f;

  float levels = fasterpow2f(bits_val);
  float inv_levels = 1.0f / levels;

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;

    rate_accum += 1.0f;
    if (rate_accum >= rate_val) {
      rate_accum -= rate_val;

      // Sample Hold
      hold_L = in_L;
      hold_R = in_R;

      // Quantize
      // Scale to 0..1? Audio is -1..1
      // floor(x * levels) / levels
      // But x is bipolar.
      // floor((x + 1) * 0.5 * levels) / levels * 2 - 1

      auto quantize = [&](float s) -> float {
        float s_norm = (s + 1.0f) * 0.5f;
        s_norm = si_floorf(s_norm * levels) * inv_levels;
        return s_norm * 2.0f - 1.0f;
      };

      hold_L = quantize(hold_L);
      hold_R = quantize(hold_R);
    }

    *y++ = hold_L;
    *y++ = hold_R;
  }
}

void DCM8::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023
  switch (index) {
  case k_user_modfx_param_time: // Rate
    rate_param = val_f;
    break;
  case k_user_modfx_param_depth: // Bits
    bits_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void MODFX_INIT(uint32_t platform, uint32_t api) { s_dcm8.Init(platform, api); }
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_dcm8.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) { s_dcm8.OnParam(index, value); }
}
