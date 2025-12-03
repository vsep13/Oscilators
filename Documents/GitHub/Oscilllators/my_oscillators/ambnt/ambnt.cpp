#include "ambnt.hpp"
#include "utils/float_math.h"

static Ambnt s_ambnt;

void Ambnt::Cycle(const user_osc_param_t *const params, int32_t *yn,
                  const uint32_t frames) {

  // Pitch
  float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF);

  // Drift LFO (Slow, random-ish)
  // Rate: ~0.1Hz to 0.5Hz
  float drift_rate = 0.00001f + (space_val * 0.00005f);
  float drift_val = osc_sinf(drift_phase);
  // Depth: +/- 10 cents
  float drift_depth = 0.005f;
  float drift_mod = 1.0f + (drift_val * drift_depth);

  w0 *= drift_mod;

  // Shape (Mood): 0=Lush, 1=Horror
  // Ratio morphs from 1.0 (Unison) to 1.414 (Tritone)
  float ratio = 1.0f + shape_val * 0.4142f;
  float w0_2 = w0 * ratio;

  // Detune
  // +/- 2% frequency max
  float detune_factor = 1.0f + (detune_val * 0.02f);
  w0_2 *= detune_factor;

  // FM Index (Controlled by Shape + Shift Shape)
  // More horror = more FM
  // Shift Shape adds texture/noise via FM
  float fm_index = shape_val * 2.0f + shift_shape_val * 5.0f;

  // Envelope for Space (Release)
  // Release time: 0.1s to 5s
  float release_time = 0.1f + space_val * 4.9f;
  float release_coeff = 1.0f - (1.0f / (48000.0f * release_time));

  if (note_on) {
    env_val = 1.0f;
  } else {
    env_val *= release_coeff;
  }

  q31_t *__restrict y = (q31_t *)yn;
  const q31_t *y_e = y + frames;

  for (; y != y_e;) {
    // Osc 2 (Modulator)
    // Smooth morph Sine -> Saw based on Shape
    float mod_sine = osc_sinf(phase2);
    float mod_saw = osc_sawf(phase2);

    // Crossfade
    // 0.0 -> 1.0
    float morph = shape_val;
    float mod = mod_sine * (1.0f - morph) + mod_saw * morph;

    // Osc 1 (Carrier)
    // FM: phase + mod * index
    float carrier_phase = phase + mod * fm_index;
    carrier_phase -= (int)carrier_phase;

    float sig_sine = osc_sinf(carrier_phase);
    float sig_saw = osc_sawf(carrier_phase);

    float sig = sig_sine * (1.0f - morph) + sig_saw * morph;

    // Noise Texture (Shift Shape)
    if (shift_shape_val > 0.01f) {
      float noise =
          (float)osc_white() * shift_shape_val * 0.2f; // Max 20% noise
      sig += noise;
    }

    // Sub / Drone
    float sig_sub = osc_sinf(sub_phase);

    // Mix
    sig = sig * 0.6f + sig_sub * sub_mix * 0.4f;

    // Apply Envelope (Space)
    sig *= env_val;

    // Grit (Bitcrush / Drive)
    if (grit_val > 0.0f) {
      // Simple bitcrush: quantize amplitude
      float steps = 2.0f + (1.0f - grit_val) * 62.0f;
      sig = floorf(sig * steps) / steps;

      // Add some drive/clipping if grit is high
      if (grit_val > 0.5f) {
        float drive = 1.0f + (grit_val - 0.5f) * 4.0f;
        sig = osc_softclipf(0.5f, sig * drive);
      }
    }

    // Output
    *(y++) = f32_to_q31(sig);

    // Update Phases
    phase += w0;
    phase -= (uint32_t)phase;

    phase2 += w0_2;
    phase2 -= (uint32_t)phase2;

    sub_phase += w0 * 0.5f;
    sub_phase -= (uint32_t)sub_phase;

    drift_phase += drift_rate;
    drift_phase -= (uint32_t)drift_phase;
  }
}

void Ambnt::OnParam(uint16_t index, uint16_t value) {
  float val_f = (float)value * 0.01f; // 0-100 -> 0.0-1.0

  switch (index) {
  case k_user_osc_param_id1: // Detune
    detune_val = val_f;
    break;
  case k_user_osc_param_id2: // Sub Mix
    sub_mix = val_f;
    break;
  case k_user_osc_param_id3: // Space
    space_val = val_f;
    break;
  case k_user_osc_param_id4: // Grit
    grit_val = val_f;
    break;
  case k_user_osc_param_shape:
    shape_val = param_val_to_f32(value);
    break;
  case k_user_osc_param_shiftshape:
    shift_shape_val = param_val_to_f32(value);
    break;
  default:
    break;
  }
}

void Ambnt::OnNoteOn(const user_osc_param_t *const params) {
  (void)params;
  note_on = true;
  env_val = 1.0f;

  // Reset phases
  phase = 0.f;
  phase2 = 0.f;
  sub_phase = 0.f;
  // Don't reset drift_phase to keep it free-running/organic
}

void Ambnt::OnNoteOff(const user_osc_param_t *const params) {
  (void)params;
  note_on = false;
}

extern "C" {
void OSC_INIT(uint32_t platform, uint32_t api) { s_ambnt.Init(); }
void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_ambnt.Cycle(params, yn, frames);
}
void OSC_NOTEON(const user_osc_param_t *const params) {
  s_ambnt.OnNoteOn(params);
}
void OSC_NOTEOFF(const user_osc_param_t *const params) {
  s_ambnt.OnNoteOff(params);
}
void OSC_PARAM(uint16_t index, uint16_t value) {
  s_ambnt.OnParam(index, value);
}
}
