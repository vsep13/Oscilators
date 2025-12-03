#include "rhodes.hpp"
#include "utils/float_math.h"

// Wavetables (Pre-computed for stability)
// Soft: sin(x) + 0.1*sin(3x)
static const float wave_soft[k_wave_size] = {
    0.0000f,  0.0319f,  0.0637f,  0.0955f,  0.1270f,  0.1584f,  0.1895f,
    0.2203f,  0.2506f,  0.2806f,  0.3101f,  0.3391f,  0.3676f,  0.3954f,
    0.4227f,  0.4492f,  0.4751f,  0.5002f,  0.5246f,  0.5481f,  0.5709f,
    0.5929f,  0.6140f,  0.6342f,  0.6536f,  0.6722f,  0.6899f,  0.7067f,
    0.7226f,  0.7377f,  0.7519f,  0.7653f,  0.7778f,  0.7896f,  0.8005f,
    0.8107f,  0.8202f,  0.8289f,  0.8369f,  0.8443f,  0.8510f,  0.8571f,
    0.8626f,  0.8676f,  0.8721f,  0.8761f,  0.8797f,  0.8828f,  0.8856f,
    0.8880f,  0.8901f,  0.8919f,  0.8935f,  0.8948f,  0.8959f,  0.8969f,
    0.8976f,  0.8983f,  0.8988f,  0.8992f,  0.8995f,  0.8997f,  0.8999f,
    0.9000f,  0.9000f,  0.9000f,  0.8999f,  0.8997f,  0.8995f,  0.8992f,
    0.8988f,  0.8983f,  0.8976f,  0.8969f,  0.8959f,  0.8948f,  0.8935f,
    0.8919f,  0.8901f,  0.8880f,  0.8856f,  0.8828f,  0.8797f,  0.8761f,
    0.8721f,  0.8676f,  0.8626f,  0.8571f,  0.8510f,  0.8443f,  0.8369f,
    0.8289f,  0.8202f,  0.8107f,  0.8005f,  0.7896f,  0.7778f,  0.7653f,
    0.7519f,  0.7377f,  0.7226f,  0.7067f,  0.6899f,  0.6722f,  0.6536f,
    0.6342f,  0.6140f,  0.5929f,  0.5709f,  0.5481f,  0.5246f,  0.5002f,
    0.4751f,  0.4492f,  0.4227f,  0.3954f,  0.3676f,  0.3391f,  0.3101f,
    0.2806f,  0.2506f,  0.2203f,  0.1895f,  0.1584f,  0.1270f,  0.0955f,
    0.0637f,  0.0319f,  0.0000f,  -0.0319f, -0.0637f, -0.0955f, -0.1270f,
    -0.1584f, -0.1895f, -0.2203f, -0.2506f, -0.2806f, -0.3101f, -0.3391f,
    -0.3676f, -0.3954f, -0.4227f, -0.4492f, -0.4751f, -0.5002f, -0.5246f,
    -0.5481f, -0.5709f, -0.5929f, -0.6140f, -0.6342f, -0.6536f, -0.6722f,
    -0.6899f, -0.7067f, -0.7226f, -0.7377f, -0.7519f, -0.7653f, -0.7778f,
    -0.7896f, -0.8005f, -0.8107f, -0.8202f, -0.8289f, -0.8369f, -0.8443f,
    -0.8510f, -0.8571f, -0.8626f, -0.8676f, -0.8721f, -0.8761f, -0.8797f,
    -0.8828f, -0.8856f, -0.8880f, -0.8901f, -0.8919f, -0.8935f, -0.8948f,
    -0.8959f, -0.8969f, -0.8976f, -0.8983f, -0.8988f, -0.8992f, -0.8995f,
    -0.8997f, -0.8999f, -0.9000f, -0.9000f, -0.9000f, -0.8999f, -0.8997f,
    -0.8995f, -0.8992f, -0.8988f, -0.8983f, -0.8976f, -0.8969f, -0.8959f,
    -0.8948f, -0.8935f, -0.8919f, -0.8901f, -0.8880f, -0.8856f, -0.8828f,
    -0.8797f, -0.8761f, -0.8721f, -0.8676f, -0.8626f, -0.8571f, -0.8510f,
    -0.8443f, -0.8369f, -0.8289f, -0.8202f, -0.8107f, -0.8005f, -0.7896f,
    -0.7778f, -0.7653f, -0.7519f, -0.7377f, -0.7226f, -0.7067f, -0.6899f,
    -0.6722f, -0.6536f, -0.6342f, -0.6140f, -0.5929f, -0.5709f, -0.5481f,
    -0.5246f, -0.5002f, -0.4751f, -0.4492f, -0.4227f, -0.3954f, -0.3676f,
    -0.3391f, -0.3101f, -0.2806f, -0.2506f, -0.2203f, -0.1895f, -0.1584f,
    -0.1270f, -0.0955f, -0.0637f, -0.0319f};

// Hard: sin(x) + 0.5*sin(2x) + 0.3*sin(3x) + 0.2*sin(4x) + 0.1*sin(5x)
static const float wave_hard[k_wave_size] = {
    0.0000f,  0.1030f,  0.2054f,  0.3067f,  0.4063f,  0.5037f,  0.5984f,
    0.6899f,  0.7777f,  0.8614f,  0.9406f,  1.0150f,  1.0843f,  1.1482f,
    1.2065f,  1.2591f,  1.3058f,  1.3466f,  1.3815f,  1.4106f,  1.4339f,
    1.4516f,  1.4638f,  1.4707f,  1.4727f,  1.4699f,  1.4628f,  1.4517f,
    1.4369f,  1.4187f,  1.3977f,  1.3742f,  1.3485f,  1.3212f,  1.2925f,
    1.2628f,  1.2326f,  1.2021f,  1.1718f,  1.1418f,  1.1124f,  1.0840f,
    1.0567f,  1.0307f,  1.0062f,  0.9832f,  0.9619f,  0.9423f,  0.9244f,
    0.9082f,  0.8937f,  0.8808f,  0.8694f,  0.8595f,  0.8508f,  0.8433f,
    0.8368f,  0.8311f,  0.8261f,  0.8216f,  0.8173f,  0.8132f,  0.8090f,
    0.8047f,  0.8000f,  0.7948f,  0.7891f,  0.7826f,  0.7753f,  0.7671f,
    0.7580f,  0.7480f,  0.7370f,  0.7250f,  0.7120f,  0.6982f,  0.6834f,
    0.6679f,  0.6516f,  0.6347f,  0.6173f,  0.5994f,  0.5812f,  0.5628f,
    0.5443f,  0.5258f,  0.5074f,  0.4892f,  0.4714f,  0.4540f,  0.4370f,
    0.4207f,  0.4049f,  0.3898f,  0.3753f,  0.3616f,  0.3485f,  0.3362f,
    0.3245f,  0.3135f,  0.3030f,  0.2931f,  0.2837f,  0.2746f,  0.2660f,
    0.2575f,  0.2492f,  0.2411f,  0.2329f,  0.2246f,  0.2162f,  0.2076f,
    0.1987f,  0.1894f,  0.1798f,  0.1697f,  0.1591f,  0.1481f,  0.1366f,
    0.1246f,  0.1121f,  0.0992f,  0.0859f,  0.0722f,  0.0582f,  0.0439f,
    0.0294f,  0.0147f,  0.0000f,  -0.0147f, -0.0294f, -0.0439f, -0.0582f,
    -0.0722f, -0.0859f, -0.0992f, -0.1121f, -0.1246f, -0.1366f, -0.1481f,
    -0.1591f, -0.1697f, -0.1798f, -0.1894f, -0.1987f, -0.2076f, -0.2162f,
    -0.2246f, -0.2329f, -0.2411f, -0.2492f, -0.2575f, -0.2660f, -0.2746f,
    -0.2837f, -0.2931f, -0.3030f, -0.3135f, -0.3245f, -0.3362f, -0.3485f,
    -0.3616f, -0.3753f, -0.3898f, -0.4049f, -0.4207f, -0.4370f, -0.4540f,
    -0.4714f, -0.4892f, -0.5074f, -0.5258f, -0.5443f, -0.5628f, -0.5812f,
    -0.5994f, -0.6173f, -0.6347f, -0.6516f, -0.6679f, -0.6834f, -0.6982f,
    -0.7120f, -0.7250f, -0.7370f, -0.7480f, -0.7580f, -0.7671f, -0.7753f,
    -0.7826f, -0.7891f, -0.7948f, -0.8000f, -0.8047f, -0.8090f, -0.8132f,
    -0.8173f, -0.8216f, -0.8261f, -0.8311f, -0.8368f, -0.8433f, -0.8508f,
    -0.8595f, -0.8694f, -0.8808f, -0.8937f, -0.9082f, -0.9244f, -0.9423f,
    -0.9619f, -0.9832f, -1.0062f, -1.0307f, -1.0567f, -1.0840f, -1.1124f,
    -1.1418f, -1.1718f, -1.2021f, -1.2326f, -1.2628f, -1.2925f, -1.3212f,
    -1.3485f, -1.3742f, -1.3977f, -1.4187f, -1.4369f, -1.4517f, -1.4628f,
    -1.4699f, -1.4727f, -1.4707f, -1.4638f, -1.4516f, -1.4339f, -1.4106f,
    -1.3815f, -1.3466f, -1.3058f, -1.2591f, -1.2065f, -1.1482f, -1.0843f,
    -1.0150f, -0.9406f, -0.8614f, -0.7777f, -0.6899f, -0.5984f, -0.5037f,
    -0.4063f, -0.3067f, -0.2054f, -0.1030f};

// Simple soft saturation
// c must be in [0, 1/3]
static inline float soft_sat(float x, float drive) {
  // Drive 0..1 -> Gain 1..6
  float gain = 1.f + drive * 5.f;
  float xg = x * gain;
  // Soft clip with c=0.2 (Safe)
  return osc_softclipf(0.2f, xg) / gain;
}

void Rhodes::Cycle(const user_osc_param_t *const params, int32_t *yn,
                   const uint32_t frames) {
  // Handle Events
  float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF);
  float w0_tine = w0 * 14.0f; // Fixed ratio

  // Tremolo LFO
  float trem_rate = 0.5f + trem_speed * 9.5f;
  // Rotary LFO (formerly Tremolo)
  // float lfo_val = osc_sinf(trem_phase); // -1 to 1 range needed? osc_sinf is
  // -1..1? No, osc_sinf is standard sine. Actually osc_sinf(0..1) -> -1..1? No,
  // osc_sinf takes 0..1 phase and returns -1..1.

  // AM (Tremolo Component)
  // Depth 0..1
  // float trem = 1.f - trem_depth * (0.5f + 0.5f * lfo_val);

  // FM (Vibrato/Doppler Component)
  // Modulate pitch slightly based on depth
  // +/- 15 cents at max depth
  float vibrato_depth = 0.005f * trem_depth;
  // float w0_mod = w0 * (1.0f + vibrato_depth * lfo_val);
  // float w0_tine_mod = w0_tine * (1.0f + vibrato_depth * lfo_val);

  trem_inc = trem_rate / sample_rate_;

  q31_t *__restrict y = (q31_t *)yn;
  const q31_t *y_e = y + frames;

  // Envelope (Hardware EG is used for Amp)
  // Tine Level is controlled by Shift Shape AND internal decay
  float tine_base_level = pickup_pos * 0.5f; // Max 50% volume for Tine
  float morph = hammer_hardness;

  for (; y != y_e;) {
    // --- Sine Oscillator ---
    float sig_body = osc_sinf(phase);

    if (morph > 0.01f) {
      sig_body += morph * 0.5f * osc_sinf(phase * 2.0f);
    }

    // --- Tine Oscillator ---
    // Apply internal decay envelope
    tine_env *= tine_dec;
    float sig_tine = osc_sinf(tine_phase) * tine_env;

    // --- Sub Oscillator (-1 Octave) ---
    float sig_sub = osc_sinf(sub_phase);

    // Mix
    float sig = sig_body + (sig_tine * tine_base_level) + (sig_sub * sub_mix);

    // Drive (Tube Emulation)
    if (drive_val > 0.01f) {
      // 1. Pre-gain (Drive)
      // REDUCED GAIN: 25.0f -> 5.0f (V33)
      // This makes the knob range "Clean" to "Warm Crunch"
      float drive_gain = 1.0f + drive_val * 5.0f;
      float x = sig * drive_gain;

      // 2. Asymmetry (Add 2nd Harmonic)
      // Reduced offset to 0.10f for cleaner tone
      float dc_offset = 0.10f;
      x += dc_offset * x * x;

      // 3. Soft Clipping (Sigmoid)
      sig = x / (1.0f + fabsf(x));

      // 4. Makeup Gain (Auto Compensated)
      // Reduces gain as drive increases to maintain constant volume
      // Drive 0: 1.2x
      // Drive 1: 0.8x
      sig *= 1.2f / (1.0f + 0.5f * drive_val);

      // 5. Cabinet Simulator (LPF)
      // Cutoff ~3.5kHz to remove "thin" fizz
      // coeff ~= 2 * pi * 3500 / 48000 ~= 0.45
      lpf_val += (sig - lpf_val) * 0.45f;
      sig = lpf_val;
    } else {
      // Reset LPF when drive is off to avoid clicks
      lpf_val = sig;
    }

    // Rotary (AM + FM)
    // We already calculated 'trem' (AM) outside loop?
    // Wait, LFO needs to update per sample for smoothness?
    // For efficiency, updating per block (frames) is usually fine for LFOs
    // (control rate), but for FM (Vibrato) it might be safer to update per
    // sample or use interpolated w0. Given the block size is small (16-64
    // frames), block rate might be audible stepping. Let's do per-sample LFO
    // for high quality Rotary.

    float lfo_s = osc_sinf(trem_phase);
    float trem_s = 1.f - trem_depth * (0.5f + 0.5f * lfo_s);
    sig *= trem_s;

    // Output
    *(y++) = f32_to_q31(sig * 0.5f);

    // Update Phases with FM (Doppler)
    // Recalculate w0_mod per sample for FM
    float vib_s = 1.0f + vibrato_depth * lfo_s;

    phase += w0 * vib_s;
    phase -= (uint32_t)phase;

    tine_phase += w0_tine * vib_s;
    tine_phase -= (uint32_t)tine_phase;

    sub_phase += w0 * 0.5f * vib_s;
    sub_phase -= (uint32_t)sub_phase;

    trem_phase += trem_inc;
    trem_phase -= (uint32_t)trem_phase;
  }
}

void Rhodes::OnParam(uint16_t index, uint16_t value) {
  float val_f = (float)value * 0.01f; // Fix scaling: 0-100 -> 0.0-1.0

  switch (index) {
  case k_user_osc_param_id1: // Trem Depth
    trem_depth = val_f;
    break;
  case k_user_osc_param_id2: // Trem Speed
    trem_speed = val_f;
    break;
  case k_user_osc_param_id3: // Drive
    drive_val = val_f;
    break;
  case k_user_osc_param_id4: // Sub Mix
    sub_mix = val_f;
    break;
  case k_user_osc_param_shape:
    hammer_hardness = param_val_to_f32(value);
    break;
  case k_user_osc_param_shiftshape:
    pickup_pos = param_val_to_f32(value);
    break;
  default:
    break;
  }
}

void Rhodes::OnNoteOn() {
  phase = 0.f;
  tine_phase = 0.f;
  sub_phase = 0.f;
  trem_phase = 0.f;

  tine_env = 1.f; // Reset Tine Envelope
  lpf_val = 0.f;  // Reset Cab Sim
}

void Rhodes::OnNoteOff() {
  // Nothing to do, hardware envelope handles release
}

// Hooks
static Rhodes s_rhodes;

extern "C" {
void OSC_INIT(uint32_t platform, uint32_t api) { s_rhodes.Init(); }
void OSC_CYCLE(const user_osc_param_t *const params, int32_t *yn,
               const uint32_t frames) {
  s_rhodes.Cycle(params, yn, frames);
}
void OSC_NOTEON(const user_osc_param_t *const params) {
  (void)params;
  s_rhodes.OnNoteOn();
}
void OSC_NOTEOFF(const user_osc_param_t *const params) {
  (void)params;
  s_rhodes.OnNoteOff();
}
void OSC_PARAM(uint16_t index, uint16_t value) {
  s_rhodes.OnParam(index, value);
}
}
