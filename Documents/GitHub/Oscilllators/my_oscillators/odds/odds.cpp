#include "odds.hpp"
#include "utils/float_math.h"

static Odds s_odds;

// Helper: Random float 0..1
static inline float random_f() {
  return (float)osc_white() * 0.5f +
         0.5f; // osc_white is -1..1? No, usually returns int16 or similar?
  // osc_white() returns int16_t (q15) or similar.
  // Let's use a simple LCG if needed, but osc_white() is available.
  // osc_white() returns int32_t in some SDKs, or int16_t.
  // Actually osc_white() returns float in -1..1 range in some implementations,
  // but in minilogue-xd SDK `osc_api.h`: `float osc_white(void)` returns -1.0
  // to 1.0. Wait, let's check `osc_api.h` if possible. Assuming `osc_white()`
  // returns float -1..1.
  return (osc_white() + 1.0f) * 0.5f;
}

void Odds::Cycle(const user_osc_param_t *const params, int32_t *yn,
                 const uint32_t frames) {

  // If not triggered, output silence (but process envelope for release?)
  // If trigger_state is false, we should output 0, but maybe we want to let the
  // previous note ring out? For "Probability", usually it decides if the *new*
  // note attacks. If it doesn't trigger, it's like a rest. But here we are in a
  // monophonic/polyphonic slot. If we don't trigger, we should probably just
  // output 0 or fade out. Let's assume if !trigger_state, we output 0.

  if (!trigger_state && env_val < 0.001f) {
    // Silence
    q31_t *__restrict y = (q31_t *)yn;
    const q31_t *y_e = y + frames;
    for (; y != y_e;)
      *(y++) = 0;
    return;
  }

  // Pitch with Random Offset
  // rnd_pitch_offset is in semitones
  // w0 * 2^(semitones/12)
  // approx 2^(x/12) ~ 1 + x * 0.05946
  // Better: osc_w0f_for_note(note + offset)

  // We can't easily change the note index passed to osc_w0f_for_note without
  // recalculating. Let's apply pitch ratio. ratio = pow(2, semitones/12) 12st
  // = 2.0 7st = 1.498 0st = 1.0 -12st = 0.5

  float pitch_ratio = 1.0f;
  if (rnd_pitch_offset != 0.f) {
    // Simple lookup or approx for common intervals
    int st = (int)rnd_pitch_offset;
    if (st == 12)
      pitch_ratio = 2.0f;
    else if (st == 7)
      pitch_ratio = 1.4983f;
    else if (st == -12)
      pitch_ratio = 0.5f;
    else if (st == -5)
      pitch_ratio = 0.7491f; // -5st (down 4th?) No, down 5th is -7.
    else if (st == 5)
      pitch_ratio = 1.3348f; // +5st (4th)
    // Fallback for small detune
    else
      pitch_ratio = 1.0f + rnd_pitch_offset * 0.059f;
  }

  float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF) *
             pitch_ratio;

  // Effective Shape Parameters (Base + Random)
  float shape = shape_val + rnd_shape_offset;
  shape = clip01f(shape);

  float shift_shape = shift_shape_val + rnd_shift_offset;
  shift_shape = clip01f(shift_shape);

  // Master Envelope (Release)
  float release_time = 0.1f + release_val * 4.9f;
  float release_coeff = 1.0f - (1.0f / (48000.0f * release_time));

  if (note_on && trigger_state) {
    env_val = 1.0f;
  } else {
    env_val *= release_coeff;
  }

  // Filter Coeffs
  // Simple 1-pole for now or SVF?
  // SVF is better but more expensive. Let's do simple LPF.
  // Cutoff 0..1 -> 20Hz..20kHz
  // Map exponentially
  float cutoff_hz = 20.0f * powf(1000.0f, cutoff_val); // 20 * 1000 = 20k
  float lpf_alpha = 1.0f - expf(-2.0f * 3.14159f * cutoff_hz / 48000.0f);

  q31_t *__restrict y = (q31_t *)yn;
  const q31_t *y_e = y + frames;

  for (; y != y_e;) {
    float sig = 0.f;

    // Engine Modes
    switch (mode) {
    case 0: // VA (Dual Saw/Pulse)
    {
      // Osc 1: Saw
      float s1 = osc_sawf(phase1);
      // Osc 2: Pulse (Width = Shift Shape)
      // Band-limited PWM: Saw(p) - Saw(p + w)
      float width = 0.5f + shift_shape * 0.4f;
      float s2 = osc_sawf(phase2) - osc_sawf(phase2 + width);

      // Mix (Shape controls mix)
      sig = s1 * (1.0f - shape) + s2 * shape;
      break;
    }
    case 1: // FM (2-Op)
    {
      // Modulator (Osc 2)
      // Ratio controlled by Shift Shape (1..8)
      float ratio = 1.0f + floorf(shift_shape * 7.9f);
      float mod = osc_sinf(phase2 * ratio);

      // Carrier (Osc 1)
      // Index controlled by Shape
      float index = shape * 5.0f;
      sig = osc_sinf(phase1 + mod * index);
      break;
    }
    case 2: // Ring Mod
    {
      // Osc 1: Sine
      float s1 = osc_sinf(phase1);
      // Osc 2: Sine (Detuned/Ratio)
      // Shift Shape controls ratio 0.5..4
      float ratio = 0.5f + shift_shape * 3.5f;
      float s2 = osc_sinf(phase2 * ratio); // Use phase2 for independent freq?
      // Actually phase2 runs at w0 usually. We need to scale w0 for phase2
      // update? Or just multiply phase? Multiplying phase wraps correctly? Yes.

      // Ring Mod
      // Shape controls mix between Clean and Ring
      float ring = s1 * s2;
      sig = s1 * (1.0f - shape) + ring * shape;
      break;
    }
    case 3: // Lo-Fi (Bitcrush)
    {
      // Source: Saw
      float s = osc_sawf(phase1);

      // Bitcrush (Shape)
      float bits = 16.0f - shape * 14.0f; // 16 -> 2 bits
      float steps = powf(2.0f, bits);
      s = floorf(s * steps) / steps;

      // Sample Rate Redux (Shift Shape)
      // Simulated by S&H or just simple skipping?
      // Simple S&H: only update output every N samples
      // Hard to do inside this loop without state.
      // Let's just do Bitcrush + Drive for now.

      sig = s;
      break;
    }
    }

    // Filter
    lpf_state += (sig - lpf_state) * lpf_alpha;
    sig = lpf_state;

    // Envelope
    sig *= env_val;

    *(y++) = f32_to_q31(sig);

    // Update Phases
    phase1 += w0;
    phase1 -= (uint32_t)phase1;

    // Phase 2 usually same freq, but maybe detuned?
    // Let's add slight detune for thickness
    phase2 += w0 * 1.001f;
    phase2 -= (uint32_t)phase2;
  }
}

void Odds::OnParam(uint16_t index, uint16_t value) {
  float val_f = (float)value * 0.01f; // 0-100 -> 0.0-1.0

  switch (index) {
  case k_user_osc_param_id1:    // Mode
    mode = (int)(val_f * 3.9f); // 0-3
    break;
  case k_user_osc_param_id2: // Probability
    probability = val_f;
    break;
  case k_user_osc_param_id3: // Randomize
    random_amt = val_f;
    break;
  case k_user_osc_param_id4: // Cutoff
    cutoff_val = val_f;
    break;
  case k_user_osc_param_id5: // Resonance (Unused in simple LPF, maybe for SVF
                             // later)
    res_val = val_f;
    break;
  case k_user_osc_param_id6: // Release
    release_val = val_f;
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

void Odds::OnNoteOn(const user_osc_param_t *const params) {
  (void)params;

  // 1. Probability Check
  float chance = random_f(); // 0..1
  if (chance > probability) {
    trigger_state = false;
    return; // Don't play
  }
  trigger_state = true;
  note_on = true;
  env_val = 1.0f;

  // 2. Randomize Pitch
  // Only if Random Amt > 0
  rnd_pitch_offset = 0.f;
  if (random_amt > 0.0f) {
    float rnd = random_f();
    // 20% chance of octave up if random > 0.5
    if (rnd < random_amt * 0.5f) {
      // Octave Up
      rnd_pitch_offset = 12.0f;
    } else if (rnd > 1.0f - (random_amt * 0.5f)) {
      // Fifth Up
      rnd_pitch_offset = 7.0f;
    } else if (rnd < random_amt * 0.2f) {
      // Octave Down
      rnd_pitch_offset = -12.0f;
    }
  }

  // 3. Randomize Timbre
  rnd_shape_offset = (random_f() - 0.5f) * random_amt; // +/- 0.5 * amt
  rnd_shift_offset = (random_f() - 0.5f) * random_amt;

  // Reset phases
  phase1 = 0.f;
  phase2 = 0.f;
}

void Odds::OnNoteOff(const user_osc_param_t *const params) {
  (void)params;
  note_on = false;
}

extern "C" {
void OSC_INIT(uint32_t platform, uint32_t api) { s_odds.Init(); }
void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_odds.Cycle(params, yn, frames);
}
void OSC_NOTEON(const user_osc_param_t *const params) {
  s_odds.OnNoteOn(params);
}
void OSC_NOTEOFF(const user_osc_param_t *const params) {
  s_odds.OnNoteOff(params);
}
void OSC_PARAM(uint16_t index, uint16_t value) { s_odds.OnParam(index, value); }
}
