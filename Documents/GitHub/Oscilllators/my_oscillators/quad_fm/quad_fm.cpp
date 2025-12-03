#include "quad_fm.hpp"
#include "utils/float_math.h"

static QuadFM s_quad_fm;

// Helper: Fast Sine
static inline float osc_sin(float x) { return osc_sinf(x); }

// Helper: Soft Clip
static inline float soft_clip(float x) {
  if (x > 1.0f)
    return 1.0f;
  if (x < -1.0f)
    return -1.0f;
  return x - (x * x * x) * 0.1666f; // Approx tanh-ish
}

float QuadFM::CalcOp(int idx, float mod) {
  Operator &op = ops[idx];

  float sig;
  if (op.feedback > 0.001f) {
    // Self-modulation (Feedback)
    // Average of last two samples for stability (simple lowpass)
    float fb_avg = (op.fb_state + op.fb_state2) * 0.5f;

    // Wrap phase to 0-1 range to be safe
    float phase_in = op.phase + fb_avg * op.feedback + mod;
    phase_in -= (int)phase_in;
    if (phase_in < 0.f)
      phase_in += 1.f;

    sig = osc_sin(phase_in);

    op.fb_state2 = op.fb_state;
    op.fb_state = sig;
  } else {
    float phase_in = op.phase + mod;
    phase_in -= (int)phase_in;
    if (phase_in < 0.f)
      phase_in += 1.f;

    sig = osc_sin(phase_in);

    // Keep feedback state updated even if feedback is 0, to avoid pop when
    // turning it up? Or just zero it.
    op.fb_state2 = op.fb_state;
    op.fb_state = sig;
  }

  return sig * op.level;
}

void QuadFM::Cycle(const user_osc_param_t *const params, int32_t *yn,
                   const uint32_t frames) {

  float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF);

  // Update Ratios and Phases
  // Apply detune spread if Shift Shape is up
  float detune_spread = tone_val * 0.01f; // +/- 1%

  float w[4];
  w[0] = w0 * ops[0].ratio;
  w[1] = w0 * ops[1].ratio * (1.0f + detune_spread);
  w[2] = w0 * ops[2].ratio * (1.0f - detune_spread);
  w[3] = w0 * ops[3].ratio * (1.0f + detune_spread * 2.0f);

  // Modulator Levels (controlled by Shape knob)
  // Op 1 is Carrier, usually Level 1.0 (scaled by envelope)
  // Ops 2,3,4 are Modulators, Level controlled by Shape
  float mod_level = mod_depth;

  // Apply envelope to modulators?
  // For "Node" style, maybe they are sustained?
  // Let's assume sustained for now, but scaled by mod_depth.
  // Operator Levels
  // Op 1 is always a carrier
  ops[0].level = 1.0f;

  // Default: Ops 2,3,4 are modulators
  ops[1].level = mod_level;
  ops[2].level = mod_level;
  ops[3].level = mod_level;

  // Override for algorithms with multiple carriers
  if (algorithm == 1) {        // 2 Stacks: 4->3, 2->1
    ops[2].level = 1.0f;       // Op 3 is a carrier
  } else if (algorithm == 4) { // 3 Carriers: 4->1, 3, 2
    ops[1].level = 1.0f;       // Op 2 is a carrier
    ops[2].level = 1.0f;       // Op 3 is a carrier
  }

  // Feedback (Op 4 usually)
  ops[3].feedback = feedback_val;

  // Master Envelope (Release)
  float release_time = 0.1f + release_val * 4.9f;
  float release_coeff = 1.0f - (1.0f / (48000.0f * release_time));

  if (note_on) {
    env_val = 1.0f;
  } else {
    env_val *= release_coeff;
  }

  q31_t *__restrict y = (q31_t *)yn;
  const q31_t *y_e = y + frames;

  for (; y != y_e;) {
    float o1, o2, o3, o4;

    // Calculate Operators based on Algorithm
    // 0: 4->3->2->1 (Series)
    // 1: 4->3, 2->1 (Parallel Pairs)
    // 2: (4+3)->2->1
    // 3: 4->(3+2+1) (Fan)
    // ...

    float carrier_mix = 0.f;

    switch (algorithm) {
    case 0: // Stack: 4->3->2->1
      o4 = CalcOp(3, 0.f);
      o3 = CalcOp(2, o4);
      o2 = CalcOp(1, o3);
      o1 = CalcOp(0, o2);
      carrier_mix = o1;
      break;

    case 1: // 2 Stacks: 4->3 + 2->1 (Parallel Carriers)
      o4 = CalcOp(3, 0.f);
      o3 = CalcOp(2, o4); // Carrier A
      o2 = CalcOp(1, 0.f);
      o1 = CalcOp(0, o2); // Carrier B
      carrier_mix = (o1 + o3) * 0.5f;
      break;

    case 2: // Branch: (4+3)->2->1
      o4 = CalcOp(3, 0.f);
      o3 = CalcOp(2, 0.f);
      o2 = CalcOp(1, o4 + o3);
      o1 = CalcOp(0, o2);
      carrier_mix = o1;
      break;

    case 3: // Fan: (4+3+2)->1
      o4 = CalcOp(3, 0.f);
      o3 = CalcOp(2, 0.f);
      o2 = CalcOp(1, 0.f);
      o1 = CalcOp(0, o4 + o3 + o2);
      carrier_mix = o1;
      break;

    case 4: // 3 Carriers: 4->1, 3, 2 (Parallel)
      o4 = CalcOp(3, 0.f);
      o1 = CalcOp(0, o4);  // Carrier A
      o3 = CalcOp(2, 0.f); // Carrier B
      o2 = CalcOp(1, 0.f); // Carrier C
      carrier_mix = (o1 + o3 + o2) * 0.33f;
      break;

    default: // Fallback
      o1 = CalcOp(0, 0.f);
      carrier_mix = o1;
      break;
    }

    float sig = carrier_mix;

    // Apply Master Envelope
    sig *= env_val;

    // Soft Clip to prevent digital overs
    sig = soft_clip(sig);

    *(y++) = f32_to_q31(sig);

    // Update Phases
    for (int i = 0; i < 4; i++) {
      ops[i].phase += w[i];
      ops[i].phase -= (uint32_t)ops[i].phase;
    }
  }
}

void QuadFM::OnParam(uint16_t index, uint16_t value) {
  switch (index) {
  case k_user_osc_param_id1: // Algorithm (0-4)
    algorithm = value;
    if (algorithm > 4)
      algorithm = 4;
    break;

  case k_user_osc_param_id2: // Ratio Op 2 (0-100)
    if (value == 0)
      ops[1].ratio = 2.0f; // Default
    else
      ops[1].ratio = (float)value * 0.25f; // 4->1.0, 6->1.5, etc.
    break;

  case k_user_osc_param_id3: // Ratio Op 3 (0-100)
    if (value == 0)
      ops[2].ratio = 3.0f; // Default
    else
      ops[2].ratio = (float)value * 0.25f;
    break;

  case k_user_osc_param_id4: // Ratio Op 4 (0-100)
    if (value == 0)
      ops[3].ratio = 4.0f; // Default
    else
      ops[3].ratio = (float)value * 0.25f;
    break;

  case k_user_osc_param_id5: // Feedback (0-100)
  {
    float val_f = (float)value * 0.01f;
    feedback_val = val_f * val_f * 0.95f; // Max 0.95
  } break;

  case k_user_osc_param_id6: // Release (0-100)
    release_val = (float)value * 0.01f;
    break;

  case k_user_osc_param_shape: // Mod Depth (0-1023)
    // Use squared scaling for finer control at low levels
    // Max depth 3.0 is usually enough for musical FM (3 * 2pi radians)
    {
      float p = param_val_to_f32(value);
      mod_depth = p * p * 3.0f;
    }
    break;

  case k_user_osc_param_shiftshape: // Tone (Detune) (0-1023)
    tone_val = param_val_to_f32(value);
    break;

  default:
    break;
  }
}

void QuadFM::OnNoteOn(const user_osc_param_t *const params) {
  (void)params;
  note_on = true;
  env_val = 1.0f;

  // Reset phases?
  // FM is phase sensitive, so resetting is usually good for consistent bass
  for (int i = 0; i < 4; i++) {
    ops[i].phase = 0.f;
    ops[i].fb_state = 0.f;
    ops[i].fb_state2 = 0.f;
  }
}

void QuadFM::OnNoteOff(const user_osc_param_t *const params) {
  (void)params;
  note_on = false;
}

extern "C" {
void OSC_INIT(uint32_t platform, uint32_t api) { s_quad_fm.Init(); }
void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_quad_fm.Cycle(params, yn, frames);
}
void OSC_NOTEON(const user_osc_param_t *const params) {
  s_quad_fm.OnNoteOn(params);
}
void OSC_NOTEOFF(const user_osc_param_t *const params) {
  s_quad_fm.OnNoteOff(params);
}
void OSC_PARAM(uint16_t index, uint16_t value) {
  s_quad_fm.OnParam(index, value);
}
}
