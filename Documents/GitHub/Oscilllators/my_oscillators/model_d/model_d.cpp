#include "model_d.hpp"
#include "userosc.h"
#include "utils/float_math.h"

static ModelD s_osc;

// Helper: Random float 0.0 - 1.0
static inline float frand(uint32_t *state) {
  *state = *state * 1664525 + 1013904223;
  return (float)(*state) / (float)0xFFFFFFFF;
}

void ModelD::Init(const user_osc_param_t *const params) {
  mix = 0.0f;
  detune = 0.0f;
  waveform = 0;
  sub_level = 0.0f;
  drift_amt = 0.0f;

  for (int i = 0; i < 3; i++) {
    phi[i] = 0.0f;
    drift_val[i] = 0.0f;
    drift_target[i] = 0.0f;
  }
  phi_sub = 0.0f;
  rng_state = 0xDEADBEEF;
}

// PolyBLEP for anti-aliasing
// t: current phase (0.0 - 1.0)
// dt: phase increment per sample
float ModelD::PolyBLEP(float t, float dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1.0f;
  } else if (t > 1.0f - dt) {
    t = (t - 1.0f) / dt;
    return t * t + t + t + 1.0f;
  }
  return 0.0f;
}

void ModelD::Cycle(const user_osc_param_t *const params, int32_t *yn,
                   const uint32_t frames) {
  // Base frequency
  float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF);

  // Drift update (slow random walk)
  // Only update drift occasionally to save cycles, or just very slowly every
  // sample? Let's do a simple per-sample slew towards a target
  for (int i = 0; i < 3; i++) {
    if (fabsf(drift_target[i] - drift_val[i]) < 0.0001f) {
      drift_target[i] = (frand(&rng_state) - 0.5f) * 0.005f *
                        drift_amt; // Small pitch deviation
    }
    drift_val[i] += (drift_target[i] - drift_val[i]) * 0.001f;
  }

  // Detune amounts for Osc 2 and 3
  // Shift-Shape controls spread.
  // Osc 2: +Detune, Osc 3: -Detune
  float detune_factor = detune * 0.05f; // Max 5% detune

  float w[3];
  w[0] = w0 * (1.0f + drift_val[0]);
  w[1] = w0 * (1.0f + detune_factor + drift_val[1]);
  w[2] = w0 * (1.0f - detune_factor + drift_val[2]);

  // Sub osc is 1 octave down
  float w_sub = w0 * 0.5f;

  q31_t *__restrict y = (q31_t *)yn;
  const q31_t *y_e = y + frames;

  for (; y != y_e;) {
    float sig = 0.0f;

    // Generate 3 Oscillators
    for (int i = 0; i < 3; i++) {
      float osc_out = 0.0f;
      float t = phi[i];
      float dt = w[i];

      switch (waveform) {
      case 0: // Sawtooth
        osc_out = (2.0f * t) - 1.0f;
        osc_out -= PolyBLEP(t, dt);
        break;
      case 1: // Triangle
        // Integrated Square
        // Naive Tri: 4 * abs(t - 0.5) - 1
        // Better: Integrate PolyBLEP Square?
        // Let's stick to naive with some smoothing or just use the logue-sdk
        // helper if available? Actually, let's use a simple naive tri for now,
        // it's usually "warm" enough. Or: 2 * (2 * abs(t - 0.5) - 0.5) ? No.
        // 0->0.5 goes -1 to 1. 0.5->1 goes 1 to -1.
        osc_out = -1.0f + 4.0f * (t < 0.5f ? t : 1.0f - t);
        break;
      case 2: // Pulse (Square)
        osc_out = (t < 0.5f) ? 1.0f : -1.0f;
        osc_out += PolyBLEP(t, dt);
        osc_out -= PolyBLEP(fmodf(t + 0.5f, 1.0f), dt);
        break;
      case 3: // Sharktooth (Saw + Tri mix)
        float saw = (2.0f * t) - 1.0f;
        saw -= PolyBLEP(t, dt);
        float tri = -1.0f + 4.0f * (t < 0.5f ? t : 1.0f - t);
        osc_out = (saw + tri) * 0.5f;
        break;
      }

      // Mix logic
      // If Mix (Shape) is 0: Only Osc 1
      // If Mix is 1: Osc 1 + Osc 2 + Osc 3
      float level = 1.0f;
      if (i > 0) {
        level = mix; // Osc 2 and 3 fade in with Mix knob
      }

      sig += osc_out * level;

      // Increment phase
      phi[i] += w[i];
      if (phi[i] >= 1.0f)
        phi[i] -= 1.0f;
    }

    // Normalize logic
    // If mix is high, we sum 3 oscs, so we should scale down to avoid clipping
    // 1 osc = 1.0, 3 oscs = 3.0.
    // Scale by 1 / (1 + 2*mix)
    sig *= 1.0f / (1.0f + 1.5f * mix);

    // Sub Oscillator (Square)
    if (sub_level > 0.0f) {
      float sub_out = (phi_sub < 0.5f) ? 1.0f : -1.0f;
      // Simple anti-aliasing for sub
      sub_out += PolyBLEP(phi_sub, w_sub);
      sub_out -= PolyBLEP(fmodf(phi_sub + 0.5f, 1.0f), w_sub);

      sig += sub_out * sub_level;

      phi_sub += w_sub;
      if (phi_sub >= 1.0f)
        phi_sub -= 1.0f;
    }

    *y++ = f32_to_q31(sig);
  }
}

void ModelD::OnParam(uint16_t index, uint16_t value) {
  float val_f = (float)value * 0.01f; // 0.0 - 1.0

  switch (index) {
  case k_user_osc_param_shape: // Mix
    mix = val_f;
    break;
  case k_user_osc_param_shiftshape: // Detune
    detune = val_f;
    break;
  case k_user_osc_param_id1: // Waveform
    waveform = value;
    if (waveform > 3)
      waveform = 3;
    break;
  case k_user_osc_param_id2: // Sub Level
    sub_level = val_f;
    break;
  case k_user_osc_param_id3: // Drift
    drift_amt = val_f;
    break;
  default:
    break;
  }
}

// Hooks
void OSC_INIT(uint32_t platform, uint32_t api) { s_osc.Init(NULL); }

void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_osc.Cycle(params, yn, frames);
}

void OSC_NOTEON(const user_osc_param_t *const params) {
  // Reset phases for punchy bass?
  // Minimoog is free-running usually, but for digital consistency reset is
  // often preferred. Let's make it free running (don't reset) for that "Drift"
  // feel, OR reset if it's a mono synth emulation. Let's reset for now to
  // ensure consistent attack.
  for (int i = 0; i < 3; i++)
    s_osc.phi[i] = 0.0f;
  s_osc.phi_sub = 0.0f;
}

void OSC_NOTEOFF(const user_osc_param_t *const params) { (void)params; }

void OSC_PARAM(uint16_t index, uint16_t value) { s_osc.OnParam(index, value); }
