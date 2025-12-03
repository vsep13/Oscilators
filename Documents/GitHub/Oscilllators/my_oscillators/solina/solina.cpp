#include "solina.hpp"
#include "utils/float_math.h"

// Helper for simple LPF (one-pole)
static inline float simple_lpf(float in, float state, float cutoff) {
  return state + (in - state) * cutoff;
}

// Hermite Interpolation for smoother delay read
// y0: sample at idx
// y1: sample at idx+1
// ym1: sample at idx-1
// y2: sample at idx+2
static inline float hermite_interp(float x, float ym1, float y0, float y1,
                                   float y2) {
  float c0 = y1 - ym1;
  float c1 = 3.f * (y0 - y1) - ym1 + y2;
  float c2 = 2.f * (y1 - y0) + c0;
  float c3 = y0;
  // 4-point, 3rd-order Hermite (Catmull-Rom)
  // This form is optimized:
  // y(x) = 0.5 * ( (2*y0) + (y1-ym1)*x + (2*ym1 - 5*y0 + 4*y1 - y2)*x^2 + (3*y0
  // - 3*y1 + y2 - ym1)*x^3 ) Let's use the standard Catmull-Rom form: a = 2*y0
  // b = y1 - ym1
  // c = 2*ym1 - 5*y0 + 4*y1 - y2
  // d = -ym1 + 3*y0 - 3*y1 + y2
  // res = 0.5 * (a + (b * x) + (c * x*x) + (d * x*x*x))

  float a = 2.f * y0;
  float b = y1 - ym1;
  float c = 2.f * ym1 - 5.f * y0 + 4.f * y1 - y2;
  float d = -ym1 + 3.f * y0 - 3.f * y1 + y2;

  return 0.5f * (a + (b * x) + (c * x * x) + (d * x * x * x));
}

static inline float read_delay_hermite(const float *buffer, float index,
                                       int len) {
  int idx_i = (int)index;
  float idx_f = index - (float)idx_i;

  // We need 4 points: idx-1, idx, idx+1, idx+2
  int idx0 = idx_i & (len - 1);
  int idx_m1 = (idx0 - 1) & (len - 1);
  int idx1 = (idx0 + 1) & (len - 1);
  int idx2 = (idx0 + 2) & (len - 1);

  return hermite_interp(idx_f, buffer[idx_m1], buffer[idx0], buffer[idx1],
                        buffer[idx2]);
}

// Triangle wave LFO [0, 1] -> [-1, 1] with soft shaping
static inline float lfo_tri_soft(float phase) {
  float x = phase - 0.25f;
  if (x < 0.f)
    x += 1.f;

  float tri;
  if (x < 0.5f) {
    tri = 1.f - 4.f * x;
  } else {
    tri = -1.f + 4.f * (x - 0.5f);
  }

  // Soften the triangle: y = x * (1 - 0.1 * x^2)?
  // Or simple cubic: y = 1.5*x - 0.5*x^3 (for sine-like)
  // Let's just use the raw triangle but the Hermite interpolation will smooth
  // the pitch changes naturally. Actually, user asked for "Organic LFOs". Let's
  // apply a slight sine shaping to the triangle. tri is -1 to 1. sine
  // approximation: x * (1.5 - 0.5 * x*x)
  return tri * (1.5f - 0.5f * tri * tri);
}

void Solina::Cycle(const user_osc_param_t *const params, int32_t *yn,
                   const uint32_t frames) {

  // Base pitch
  const float note =
      (float)(params->pitch >> 8) + (float)(params->pitch & 0xFF) / 256.f;
  const float freq = osc_notehzf(note);
  const float w0 = freq / sample_rate_;

  // Process block
  float *__restrict y = (float *)yn;
  const float *y_e = y + frames;

  // Local copies
  float p = phase;

  // Chorus locals
  int ch_w_idx = chorus.write_idx;
  float ch_lp_s = chorus.lfo_phase_slow;
  float ch_lp_f = chorus.lfo_phase_fast;
  const float ch_li_s = k_lfo_slow_rate / sample_rate_;
  const float ch_li_f = k_lfo_fast_rate / sample_rate_;
  const float ens_mix = shift_shape_val;

  // Phaser locals
  float ph_lp = phaser.lfo_phase;
  float ph_li = phaser.lfo_inc;
  float ph_mix = phaser_mix;

  // Voicing Logic (Viola Core)
  // Shape Knob controls Formant (Cutoff)
  // Range: 500Hz to 3000Hz
  // 500/48000 = 0.01
  // 3000/48000 = 0.0625
  const float f_viola = 0.01f + shape_val * 0.0525f;
  const float q_res = 1.2f;

  // Output LPF state (Fixed smoothing)
  static float out_lpf_state = 0.f;
  const float out_lpf_cutoff = 0.2f;

  // Set SVF coefficients once per block
  svf.SetCoeffs(f_viola, q_res);

  // BBD Chorus Locals
  int bbd_w_idx = bbd.write_idx;
  float bbd_lp = bbd.lfo_phase;
  float bbd_li = bbd.lfo_inc;

  for (; y != y_e;) {
    // --- Pitch Vibrato ---
    // Modulate w0 directly
    // vib_depth 0..1
    // Max vibrato depth +/- 1 semitone?
    // 1 semitone is approx 6% freq change.
    // Let's use osc_sinf for LFO.
    // We need a vibrato LFO phase. Re-use chorus fast LFO phase?
    // Or add a dedicated one? Let's re-use ch_lp_f (6Hz) for now as it's
    // "Vibrato Speed".

    float vib_lfo = osc_sinf(ch_lp_f);
    float w0_mod = w0 * (1.f + vib_lfo * vib_depth * 0.03f); // +/- 3% pitch

    // --- Sawtooth Generation ---
    p += w0_mod;
    p -= (uint32_t)p;
    float osc_sig = osc_bl_sawf(p, 0);

    // --- Voicing (Single SVF) ---
    // Process(in) returns Bandpass (Viola)
    float dry_sig = svf.Process(osc_sig);

    // Reduce gain to prevent clipping
    dry_sig *= 0.5f;

    // (Envelope removed)

    // --- Triple Chorus (Ensemble) ---
    ch_lp_s += ch_li_s;
    if (ch_lp_s >= 1.f)
      ch_lp_s -= 1.f;
    ch_lp_f += ch_li_f;
    if (ch_lp_f >= 1.f)
      ch_lp_f -= 1.f;

    // Soft Triangle LFOs
    float tri_1 = lfo_tri_soft(ch_lp_s);

    float ph2 = ch_lp_s + 0.3333f;
    if (ph2 >= 1.f)
      ph2 -= 1.f;
    float tri_2 = lfo_tri_soft(ph2);

    float tri_3 = -(tri_1 + tri_2);

    // Ensemble Vibrato (Pitch wobble in delay) - REMOVED (Moved to Oscillator
    // Pitch)
    float vib = 0.f;

    const float base_delay = 576.f;
    const float mod_depth_s = 80.f;
    const float mod_depth_f = 0.f; // Disabled in delay line

    float d1 = base_delay + tri_1 * mod_depth_s + vib * mod_depth_f;
    float d2 = base_delay + tri_2 * mod_depth_s + vib * mod_depth_f;
    float d3 = base_delay + tri_3 * mod_depth_s + vib * mod_depth_f;

    // Write
    chorus.delay_buffer[0][ch_w_idx] = dry_sig;
    chorus.delay_buffer[1][ch_w_idx] = dry_sig;
    chorus.delay_buffer[2][ch_w_idx] = dry_sig;

    // Read (Hermite)
    float r1 = read_delay_hermite(
        chorus.delay_buffer[0],
        (float)ch_w_idx - d1 + (float)Chorus::k_delay_len, Chorus::k_delay_len);
    float r2 = read_delay_hermite(
        chorus.delay_buffer[1],
        (float)ch_w_idx - d2 + (float)Chorus::k_delay_len, Chorus::k_delay_len);
    float r3 = read_delay_hermite(
        chorus.delay_buffer[2],
        (float)ch_w_idx - d3 + (float)Chorus::k_delay_len, Chorus::k_delay_len);

    ch_w_idx = (ch_w_idx + 1) & (Chorus::k_delay_len - 1);

    float wet_chorus = (r1 + r2 + r3) * 0.33f;
    float mixed_sig = dry_sig * (1.f - ens_mix) + wet_chorus * ens_mix;

    // --- BBD Chorus ---
    // Simple mono chorus: Dry + Modulated Delay
    bbd_lp += bbd_li;
    if (bbd_lp >= 1.f)
      bbd_lp -= 1.f;

    float bbd_tri = lfo_tri_soft(bbd_lp);
    // Depth controls delay modulation amount
    // Max depth 5ms? 5ms * 48k = 240 samples
    float bbd_mod = bbd_tri * chorus_depth * 240.f;
    float bbd_base = 480.f; // 10ms
    float bbd_d = bbd_base + bbd_mod;

    bbd.delay_buffer[bbd_w_idx] = mixed_sig;

    float bbd_r = read_delay_hermite(bbd.delay_buffer,
                                     (float)bbd_w_idx - bbd_d +
                                         (float)BBDChorus::k_delay_len,
                                     BBDChorus::k_delay_len);

    bbd_w_idx = (bbd_w_idx + 1) & (BBDChorus::k_delay_len - 1);

    // Mix 50/50 if depth > 0? Or just add it?
    // Let's do a standard Mix: Dry + Wet.
    // If Chorus Depth is 0, we just want Dry.
    // But usually Chorus has a Rate and Depth.
    // Let's assume 50% mix is standard for Chorus.
    // But we don't want volume drop.
    // Let's Crossfade Dry -> (Dry+Wet)/2 based on Depth?
    // Or just always mix (Dry + Wet) * 0.5?
    // If Depth is 0, it's a static delay (Comb filter).
    // Let's make it: Signal -> [Ensemble] -> [BBD Chorus] -> [Phaser]
    // If Chorus Depth is 0, we bypass it?
    // Let's use a "Chorus Mix" of 0.5 if Depth > 0.01.

    float bbd_out = mixed_sig;
    if (chorus_depth > 0.01f) {
      bbd_out = (mixed_sig + bbd_r) * 0.7f;
    }

    // --- Phaser ---
    ph_lp += ph_li;
    if (ph_lp >= 1.f)
      ph_lp -= 1.f;

    float ph_mod = (ph_lp < 0.5f) ? (ph_lp * 2.f) : (2.f - ph_lp * 2.f);
    float ap_c = 0.1f + ph_mod * 0.7f;

    float ph_sig = bbd_out;
    for (int i = 0; i < 6; ++i) {
      float input = ph_sig;
      float out = -ap_c * input + phaser.allpass_buffer[i];
      phaser.allpass_buffer[i] = input + ap_c * out;
      ph_sig = out;
    }

    float final_sig = bbd_out * (1.f - ph_mix) + ph_sig * ph_mix;

    // Output LPF
    out_lpf_state = simple_lpf(final_sig, out_lpf_state, out_lpf_cutoff);

    *(y++) = osc_softclipf(0.05f, out_lpf_state);
  }

  // Save state
  phase = p;

  chorus.write_idx = ch_w_idx;
  chorus.lfo_phase_slow = ch_lp_s;
  chorus.lfo_phase_fast = ch_lp_f;

  bbd.write_idx = bbd_w_idx;
  bbd.lfo_phase = bbd_lp;

  phaser.lfo_phase = ph_lp;
}

void Solina::OnParam(uint16_t index, uint16_t value) {
  switch (index) {
  case k_user_osc_param_id1: // Vibrato Depth
    vib_depth = (float)value / 100.f;
    break;

  case k_user_osc_param_id2: // Chorus Rate
  {
    float rate = 0.1f + ((float)value / 100.f) * 4.9f; // 0.1 - 5Hz
    bbd.lfo_inc = rate / sample_rate_;
  } break;

  case k_user_osc_param_id3: // Chorus Depth
    chorus_depth = (float)value / 100.f;
    break;

  case k_user_osc_param_id4: // Phaser Mix
    phaser_mix = (float)value / 100.f;
    break;

  case k_user_osc_param_id5: // Phaser Speed
  {
    float rate = 0.1f + ((float)value / 100.f) * 4.9f;
    phaser.lfo_inc = rate / sample_rate_;
  } break;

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

// (NoteOn/Off removed)

// Hook functions
static Solina s_solina;

extern "C" {

void OSC_INIT(uint32_t platform, uint32_t api) { s_solina.Init(); }

void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_solina.Cycle(params, yn, frames);
}

void OSC_NOTEON(const user_osc_param_t *const params) { (void)params; }

void OSC_NOTEOFF(const user_osc_param_t *const params) { (void)params; }

void OSC_PARAM(uint16_t index, uint16_t value) {
  s_solina.OnParam(index, value);
}

} // extern "C"
