#include "corrosion.hpp"
#include "utils/float_math.h"

static Corrosion s_corrosion;

void Corrosion::Init(uint32_t platform, uint32_t api) {
  drive = 0.f;
  mix = 0.5f;
  algo = kAlgoSoftClip;
}

static inline float soft_clip(float x) {
  if (x > 3.0f)
    return 1.0f;
  if (x < -3.0f)
    return -1.0f;
  return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

static inline float hard_clip(float x) {
  if (x > 1.0f)
    return 1.0f;
  if (x < -1.0f)
    return -1.0f;
  return x;
}

static inline float foldback(float x) { return fastsinf(x); }

static inline float bitcrush(float x, float depth) {
  float s = 16.0f; // Fixed resolution for now
  return (int)(x * s) / s;
}

static inline float rectify(float x) { return (x < 0) ? -x : x; }

void Corrosion::Process(const float *main_xn, float *main_yn,
                        const float *sub_xn, float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  float gain = 1.0f + drive * 19.0f; // 1x to 20x

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;

    float wet_L = in_L * gain;
    float wet_R = in_R * gain;

    switch (algo) {
    case kAlgoSoftClip:
      wet_L = soft_clip(wet_L);
      wet_R = soft_clip(wet_R);
      break;
    case kAlgoHardClip:
      wet_L = hard_clip(wet_L);
      wet_R = hard_clip(wet_R);
      break;
    case kAlgoFoldback:
      wet_L = foldback(wet_L);
      wet_R = foldback(wet_R);
      break;
    case kAlgoBitCrush:
      wet_L = bitcrush(wet_L, 0.5f);
      wet_R = bitcrush(wet_R, 0.5f);
      break;
    case kAlgoRectify:
      wet_L = rectify(wet_L);
      wet_R = rectify(wet_R);
      break;
    }

    // Gain compensation
    float comp = 1.0f / (1.0f + drive * 2.0f);
    wet_L *= comp;
    wet_R *= comp;

    // Mix is 100% wet
    *y++ = wet_L;
    *y++ = wet_R;
  }
}

void Corrosion::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value / 1023.0f;

  switch (index) {
  case k_user_modfx_param_time: // Drive
    drive = val_f;
    break;
  case k_user_modfx_param_depth: // Algo
    algo = (uint8_t)(val_f * (float)kNumAlgos);
    if (algo >= kNumAlgos)
      algo = kNumAlgos - 1;
    break;
  default:
    break;
  }
}

extern "C" {
void MODFX_INIT(uint32_t platform, uint32_t api) {
  s_corrosion.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_corrosion.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_corrosion.OnParam(index, value);
}
}
