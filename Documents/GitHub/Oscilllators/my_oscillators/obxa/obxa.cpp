#include "obxa.hpp"

static inline float osc_softclip(float x) {
  if (x > 3.0f)
    return 1.0f;
  if (x < -3.0f)
    return -1.0f;
  return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

static ObxaState s_state;

void OSC_INIT(uint32_t platform, uint32_t api) {
  s_state.phi_a = 0.f;
  s_state.phi_b = 0.f;
  s_state.drift_phi = 0.f;
  s_state.vib_phi = 0.f;

  // Initialize random seed based on some pointer address or just a default
  // In a real scenario, we might want a better seed, but this works for "per
  // boot" randomness
  s_state.rng_state = 0xDEADBEEF + (uint32_t)(uintptr_t)&s_state;

  // Initialize static voice slop (random +/- 5 cents approx)
  // We generate this once per session to simulate "calibrated but imperfect"
  // voice cards
  // osc_white() returns -1.0 to 1.0
  s_state.voice_slop_a = osc_white() * 0.05f; // +/- 5 cents (approx)
  s_state.voice_slop_b = osc_white() * 0.05f;
  s_state.lpf_state = 0.f;
}

void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {

  // --- 1. Parameter & State Setup ---

  const float note =
      (float)(params->pitch >> 8) + (float)(params->pitch & 0xFF) / 256.f;

  // LFOs
  const float drift_rate = 0.0001f + 0.0002f * s_state.p_drift;
  s_state.drift_phi += drift_rate;
  if (s_state.drift_phi > 1.f)
    s_state.drift_phi -= 1.f;

  // Drift: +/- 25 cents max
  // Use sinf with 2*PI to ensure full cycle if osc_sinf was problematic
  float drift_mod =
      sinf(s_state.drift_phi * 6.283185f) * s_state.p_drift * 0.25f;

  // Vibrato
  const float vib_rate = 0.01f + 0.05f * s_state.p_vibrato;
  s_state.vib_phi += vib_rate;
  if (s_state.vib_phi > 1.f)
    s_state.vib_phi -= 1.f;

  // Vibrato: +/- 50 cents max
  float vib_mod = sinf(s_state.vib_phi * 6.283185f) * s_state.p_vibrato * 0.5f;

  // Slop: +/- 20 cents max
  float slop_a = s_state.voice_slop_a * s_state.p_slop * 4.0f;
  float slop_b = s_state.voice_slop_b * s_state.p_slop * 4.0f;

  // Detune: +/- 50 cents
  float detune_b = (s_state.p_detune * 2.0f) / 100.0f;

  // Calculate final pitch
  float pitch_a = note + slop_a + drift_mod + vib_mod;
  float pitch_b = note + slop_b + drift_mod + vib_mod + detune_b;

  float w0_a = osc_w0f_for_note((uint8_t)pitch_a,
                                (uint8_t)((pitch_a - (int)pitch_a) * 255.f));
  float w0_b = osc_w0f_for_note((uint8_t)pitch_b,
                                (uint8_t)((pitch_b - (int)pitch_b) * 255.f));

  // --- 2. Waveform Logic ---

  // Apply onboard LFO to Shape parameter
  float shape_lfo = q31_to_f32(params->shape_lfo);
  float shape = s_state.shape + shape_lfo;
  // Clamp shape to 0.0 - 1.0
  if (shape < 0.f)
    shape = 0.f;
  if (shape > 1.f)
    shape = 1.f;

  float pw_val = s_state.shiftshape;

  // PWM
  float pw = 0.5f;
  if (pw_val <= 0.5f) {
    pw = 0.5f + (pw_val * 0.8f);
  } else {
    float pwm_lfo = sinf(s_state.vib_phi * 3.14159f); // Half speed effective
    pw = 0.5f + ((pw_val - 0.5f) * 0.8f * pwm_lfo);
  }

  // Mix Weights
  float mix_pulse = 0.f;
  float mix_saw = 0.f;
  float mix_tri = 0.f;

  if (shape < 0.25f) {
    // 0.0 - 0.25: Pulse (1.0) -> Saw (1.0)
    float t = shape / 0.25f;
    mix_pulse = 1.f - t;
    mix_saw = t;
  } else if (shape < 0.5f) {
    // 0.25 - 0.5: Saw (1.0) -> Combo (0.6 + 0.6)
    // Attenuate Saw slightly as Pulse comes in to keep volume consistent
    float t = (shape - 0.25f) / 0.25f;
    mix_saw = 1.f - (0.4f * t); // 1.0 -> 0.6
    mix_pulse = 0.6f * t;       // 0.0 -> 0.6
  } else if (shape < 0.75f) {
    // 0.5 - 0.75: Combo (0.6+0.6) -> Triangle (1.2)
    // Triangle needs boost to match RMS of Saw/Pulse
    float t = (shape - 0.5f) / 0.25f;
    mix_saw = 0.6f * (1.f - t);
    mix_pulse = 0.6f * (1.f - t);
    mix_tri = 1.2f * t;
  } else {
    // 0.75 - 1.0: Triangle (1.2) -> Combo (0.6+0.6)
    float t = (shape - 0.75f) / 0.25f;
    mix_tri = 1.2f * (1.f - t);
    mix_saw = 0.6f * t;
    mix_pulse = 0.6f * t;
  }

  float combo_phase_offset = 0.25f;

  // Mix Balance
  float vol_a = 1.f;
  float vol_b = 1.f;
  if (s_state.p_mix < 0.5f) {
    vol_b = s_state.p_mix * 2.f;
  } else {
    vol_a = 2.f - (s_state.p_mix * 2.f);
  }

  // SVF Removed per user request

  // --- 3. Audio Loop ---

  q31_t *__restrict y = (q31_t *)yn;

  // LPF Coefficient
  // Simple 1-pole: y += alpha * (x - y)
  // alpha ~ 0.5 for ~8kHz cutoff at 48k?
  // fc = alpha * fs / (2*pi) -> alpha = 2*pi*fc/fs
  // For 12kHz: 6.28 * 12000 / 48000 = 1.57 (unstable/wrong for simple 1-pole)
  // Let's just use a fixed gentle smoothing constant.
  // 0.5 is safe and effective for de-fizzing.
  const float lpf_alpha = 0.5f;

  for (uint32_t i = 0; i < frames; i++) {

    // OSC A
    float sig_a = 0.f;
    if (mix_saw > 0.f)
      sig_a += osc_sawf(s_state.phi_a) * mix_saw;
    if (mix_pulse > 0.f) {
      float p_val = osc_sawf(s_state.phi_a + combo_phase_offset) -
                    osc_sawf(s_state.phi_a + combo_phase_offset + pw);
      // Pulse is (Saw - Saw), range -2..2 approx, so *0.5 to normalize
      // We use mix_pulse weight directly now
      sig_a += p_val * 0.5f * mix_pulse;
    }
    if (mix_tri > 0.f) {
      sig_a += osc_parf(s_state.phi_a) * mix_tri;
    }

    // OSC B
    float sig_b = 0.f;
    if (mix_saw > 0.f)
      sig_b += osc_sawf(s_state.phi_b) * mix_saw;
    if (mix_pulse > 0.f) {
      float p_val = osc_sawf(s_state.phi_b + combo_phase_offset) -
                    osc_sawf(s_state.phi_b + combo_phase_offset + pw);
      sig_b += p_val * 0.5f * mix_pulse;
    }
    if (mix_tri > 0.f) {
      sig_b += osc_parf(s_state.phi_b) * mix_tri;
    }

    // Sum
    float sig = (sig_a * vol_a) + (sig_b * vol_b);

    // Overdrive
    // Reduced max gain to 3.0 to reduce harsh aliasing
    float drive_gain = 1.0f + (s_state.p_drive * 2.0f);
    sig *= drive_gain;

    // Soft clip
    // osc_softclipf takes (c, x). c is "softness".
    // We use it as the saturator.
    sig = osc_softclipf(0.1f, sig);

    // Output LPF (One-pole)
    s_state.lpf_state += lpf_alpha * (sig - s_state.lpf_state);
    sig = s_state.lpf_state;

    // Output
    // Compensate volume slightly if drive is high, but let it get louder (it's
    // overdrive!) Maybe just a fixed headroom scaling
    y[i] = f32_to_q31(sig * 0.6f); // Adjusted headroom

    // Advance Phases
    s_state.phi_a += w0_a;
    s_state.phi_a -= (uint32_t)s_state.phi_a;
    s_state.phi_b += w0_b;
    s_state.phi_b -= (uint32_t)s_state.phi_b;
  }
}

void OSC_NOTEON(const user_osc_param_t *const params) {
  // "Organic" reset
  // Don't hard reset to 0, but maybe randomize slightly or keep running?
  // Spec says "Reset phases in a musically pleasing way... optionally
  // randomize" Let's randomize start phase slightly to simulate free-running
  // oscillators caught at random times but close enough to feel "triggered" if
  // needed. Actually, OB-Xa oscillators are free running. But digital needs to
  // feel consistent. Let's just NOT reset them (free running behavior) which is
  // most "analog". UNLESS sync is active (not implemented yet). So we do
  // nothing here for free-running emulation!
  (void)params;
}

void OSC_PARAM(uint16_t index, uint16_t value) {
  // Shape and ShiftShape are always 10-bit (0-1023)
  // Custom params (0-5) are 0-100 as defined in manifest

  switch (index) {
  case k_user_osc_param_shape:
    s_state.shape = param_val_to_f32(value);
    break;
  case k_user_osc_param_shiftshape:
    s_state.shiftshape = param_val_to_f32(value);
    break;
  case k_param_detune:
    // 0-100 -> 0.0-1.0
    {
      float val_f = value * 0.01f;
      s_state.p_detune = -24.f + (val_f * 48.f);
    }
    break;
  case k_param_slop:
    s_state.p_slop = value * 0.01f;
    break;
  case k_param_drift:
    s_state.p_drift = value * 0.01f;
    break;
  case k_param_mix:
    s_state.p_mix = value * 0.01f;
    break;
  case k_param_vibrato:
    s_state.p_vibrato = value * 0.01f;
    break;
  case k_param_drive:
    s_state.p_drive = value * 0.01f;
    break;

  default:
    break;
  }
}
