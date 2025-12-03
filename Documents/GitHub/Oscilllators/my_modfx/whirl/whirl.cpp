#include "whirl.hpp"
#include "utils/float_math.h"

static Whirl s_whirl;

void Whirl::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  speed_param = 0.5f;
  depth_param = 0.5f;
  lfo_phase = 0.0f;

  for (int i = 0; i < kStages; i++) {
    ap_state[i] = 0.0f;
  }

  for (int i = 0; i < kVoices; i++) {
    voice_phases[i] = (float)i / (float)kVoices;
  }
}

void Whirl::Process(const float *main_xn, float *main_yn, const float *sub_xn,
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

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Barber-pole LFO
    // We need to modulate the center frequency of the notches continuously
    // upwards or downwards. But phaser notches are periodic? No. Barber-pole
    // phaser usually involves cross-fading between multiple phaser lines. Or
    // just one phaser line with a sawtooth LFO? Let's try sawtooth LFO.

    lfo_phase += speed;
    if (lfo_phase >= 1.0f)
      lfo_phase -= 1.0f;

    // We need to hide the jump.
    // Usually done with 2 voices 180 deg apart and windowing.

    float p1 = lfo_phase;
    float p2 = lfo_phase + 0.5f;
    if (p2 >= 1.0f)
      p2 -= 1.0f;

    float w1 = fastsinf(p1 * 3.14159f); // Half sine window 0..1
    float w2 = fastsinf(p2 * 3.14159f);

    // Modulate APF coefficients
    // p1 goes 0..1
    float mod1 = p1;
    float mod2 = p2;

    float g1 = -0.9f + mod1 * 1.8f * depth;
    float g2 = -0.9f + mod2 * 1.8f * depth;

    // We need separate APF chains for each voice?
    // That's expensive.
    // Let's just do a single chain but modulate it with a single LFO?
    // That's just a normal phaser.
    // Barber-pole requires infinite rising/falling.
    // So we need at least 2 chains.
    // But we only have limited CPU.
    // Let's try 2 chains of 4 stages each?
    // Or just 1 chain of 6 stages and accept the jump?
    // No, jump is audible.
    // Let's do 2 chains of 4 stages.

    // Wait, I defined kStages=8.
    // Let's split ap_state into 2 banks of 4.

    float wet1 = in_mono;
    for (int i = 0; i < 4; i++) {
      float input = wet1;
      float output = g1 * input + ap_state[i];
      ap_state[i] = input - g1 * output;
      wet1 = output;
    }

    float wet2 = in_mono;
    for (int i = 4; i < 8; i++) {
      float input = wet2;
      float output = g2 * input + ap_state[i];
      ap_state[i] = input - g2 * output;
      wet2 = output;
    }

    float wet = wet1 * w1 + wet2 * w2;

    // Mix
    *y++ = (in_L + wet) * 0.5f;
    *y++ = (in_R + wet) * 0.5f;
  }
}

void Whirl::OnParam(uint8_t index, int32_t value) {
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
  s_whirl.Init(platform, api);
}
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_whirl.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) {
  s_whirl.OnParam(index, value);
}
}
