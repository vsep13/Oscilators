#include "vibrant.hpp"
#include "utils/float_math.h"

static Vibrant s_vibrant;

void Vibrant::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;
  feedback = 0.0f;

  for (int i = 0; i < kStages; i++) {
    ap_state[i] = 0.0f;
  }
}

void Vibrant::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                      float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Parameters
  float speed = 0.0001f + speed_param * 0.002f;
  float depth = depth_param;

  // Feedback amount
  float fb = 0.7f;

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // LFO
    lfo_phase += speed;
    if (lfo_phase >= 1.0f)
      lfo_phase -= 1.0f;

    float mod = fastsinf(lfo_phase * 6.28318f) * 0.5f + 0.5f; // 0..1

    // All-Pass Coefficient
    // Map mod to frequency range?
    // Simple 1-pole allpass: y[n] = a*x[n] + x[n-1] - a*y[n-1]
    // a = (tan(pi*fc/fs) - 1) / (tan(pi*fc/fs) + 1)
    // Approx: a varies -1 to 1?
    // Let's use simple delay-free loop approximation or just standard
    // difference equation. y[n] = x[n-1] + g * (y[n-1] - x[n]) -> This is not
    // correct. Correct: y[n] = -g * x[n] + x[n-1] + g * y[n-1]

    float g = -0.9f + mod * 1.8f * depth; // -0.9 to 0.9

    float dry = in_mono;
    float wet = dry + feedback * fb;

    for (int i = 0; i < kStages; i++) {
      float tmp = wet;
      wet = -g * tmp + ap_state[i] + g * wet; // Wait, this is recursive?
      // Standard: y[n] = -g * x[n] + x[n-1] + g * y[n-1]
      // Let's use:
      // y = x + g * (y_prev - x) -> No
      // y[n] = g * (x[n] - y[n-1]) + x[n-1] ?
      // Let's use: y[n] = allpass(x[n])
      // w[n] = x[n] + g * w[n-1]
      // y[n] = -g * w[n] + w[n-1]
      // This is canonical form.

      // Let's use simpler one:
      // y[n] = x[n-1] + g * (y[n-1] - x[n])
      // This has delay free loop if x[n] depends on y[n].
      // But here it doesn't.

      float input = wet;
      float output = ap_state[i] + g * (input - wet); // Wait, wet is output?
      // Let's use:
      // y[n] = g * (x[n] + y[n-1]) - x[n-1] ? No.

      // Correct 1st order allpass:
      // H(z) = (g + z^-1) / (1 + g*z^-1)
      // Y(z) * (1 + g*z^-1) = X(z) * (g + z^-1)
      // y[n] + g*y[n-1] = g*x[n] + x[n-1]
      // y[n] = g*x[n] + x[n-1] - g*y[n-1]

      output = g * input + ap_state[i] - g * wet; // wet is y[n-1]? No.
      // Need to store x[n-1] and y[n-1].
      // Or use: y[n] = g * (x[n] - y[n-1]) + x[n-1] ? No.

      // Let's use the structure:
      // y[n] = x[n-1] + g * (y[n-1] - x[n])
      // This is stable.
      // ap_state[i] stores x[n-1] + g*y[n-1]?

      // Let's try:
      // y[n] = g * x[n] + buf[i]
      // buf[i] = x[n] - g * y[n]

      output = g * input + ap_state[i];
      ap_state[i] = input - g * output;

      wet = output;
    }

    feedback = wet;

    // Mix
    *y++ = (in_L + wet) * 0.5f;
    *y++ = (in_R + wet) * 0.5f;
  }
}

void Vibrant::OnParam(uint8_t index, int32_t value) {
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
  s_vibrant.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_vibrant.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_vibrant.OnParam(index, value);
}
}
