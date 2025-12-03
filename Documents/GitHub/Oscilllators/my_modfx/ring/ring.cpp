#include "ring.hpp"
#include "utils/float_math.h"

static Ring s_ring;

void Ring::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  freq_param = 0.5f;
  mix_param = 0.5f;
  phase = 0.0f;
}

void Ring::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Frequency: 0Hz to 2kHz?
  // Exponential mapping for better control
  float freq = 20.0f * fasterpow2f(freq_param * 7.0f); // 20Hz to ~2.5kHz
  float inc = freq * (1.0f / 48000.0f);

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;

    float carrier = fastsinf(phase * 6.28318f);

    float wet_L = in_L * carrier;
    float wet_R = in_R * carrier;

    *y++ = in_L * (1.0f - mix_param) + wet_L * mix_param;
    *y++ = in_R * (1.0f - mix_param) + wet_R * mix_param;

    phase += inc;
    if (phase >= 1.0f)
      phase -= 1.0f;
  }
}

void Ring::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023
  switch (index) {
  case k_user_modfx_param_time: // Freq
    freq_param = val_f;
    break;
  case k_user_modfx_param_depth: // Mix
    mix_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void MODFX_INIT(uint32_t platform, uint32_t api) { s_ring.Init(platform, api); }
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_ring.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) { s_ring.OnParam(index, value); }
}
