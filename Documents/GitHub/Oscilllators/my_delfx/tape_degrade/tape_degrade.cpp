#include "tape_degrade.hpp"

static TapeDegradeState s_state;

// SDRAM Buffer
// Note: DELFX usually shares SDRAM with other effects, but we can request a
// chunk. The SDK provides `k_user_delfx_param_time` etc. We need to define the
// buffer in SDRAM section.
__attribute__((
    section(".sdram"))) static float s_delay_ram_buf[MAX_DELAY_SAMPLES];

void DELFX_INIT(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;

  // Initialize Delay Line
  s_state.s_delay_ram.setMemory(s_delay_ram_buf, MAX_DELAY_SAMPLES);
  s_state.delay_buffer = s_delay_ram_buf;
  s_state.s_delay_ram.clear();

  // Initialize State
  s_state.wow_phase = 0.f;
  s_state.flutter_phase = 0.f;
  s_state.rng_state = 0xCAFEBABE;
  s_state.p_time = 0.5f;
  s_state.p_depth = 0.0f;
  s_state.lpf.z1 = 0.f;
}

void DELFX_PROCESS(float *xn, uint32_t frames) {
  float *in = xn;
  float *out = xn; // In-place processing for DELFX?
  // Wait, DELFX_PROCESS signature is `void DELFX_PROCESS(float *xn, uint32_t
  // frames)` It's usually stereo interleaved input/output in place. Yes, xn is
  // input and output.

  // LFO Rates (Prime numbers to avoid sync)
  float lfo1_rate = 0.0002f;  // ~0.5Hz
  float lfo2_rate = 0.00033f; // ~0.8Hz

  // Parameters

  // Knob A (Time) -> Bandpass Center Frequency
  // 0% -> Low Mids (Dark/Muddy)
  // 100% -> High Mids (Telephone/Radio)
  // We maintain a fixed bandwidth by offsetting LPF and HPF cutoffs.

  float knob_val = s_state.p_time;

  // LPF Cutoff (Top of the band)
  // Range: 0.1 (Closed) to 0.9 (Open)
  float lpf_coeff = 0.2f + (knob_val * 0.7f);

  // HPF Cutoff (Bottom of the band)
  // Range: 0.01 (Open) to 0.7 (Closed)
  // Follows the LPF but stays below it to create a passband.
  float hpf_coeff = 0.01f + (knob_val * 0.6f);

  // Knob B (Depth) -> Macro (Vibrato + Drive + Noise)
  float mod_depth = s_state.p_depth * 40.f;      // Vibrato depth
  float drive = 1.0f + (s_state.p_depth * 4.0f); // Saturation drive
  float noise_level = s_state.p_depth * 0.005f;  // Noise level

  // Gain Compensation
  // As Drive increases (1x -> 5x), we attenuate output (1x -> 0.25x)
  // This maintains roughly unity gain so volume doesn't jump.
  float gain_comp = 1.0f / (1.0f + (s_state.p_depth * 3.0f));

  // Fixed Delay Time (10ms) for Vibrato/Chorus effect
  float delay_samples_base = 480.f;

  for (uint32_t i = 0; i < frames; i++) {
    // Stereo Input
    float in_l = *in++;
    float in_r = *in++;

    float mono_in = (in_l + in_r) * 0.5f;

    // 1. Calculate Read Position (Dual LFOs + Drift)
    s_state.wow_phase += lfo1_rate;
    if (s_state.wow_phase > 1.f)
      s_state.wow_phase -= 1.f;
    float tri1 = (s_state.wow_phase < 0.5f) ? (s_state.wow_phase * 4.f - 1.f)
                                            : (3.f - s_state.wow_phase * 4.f);

    s_state.flutter_phase += lfo2_rate;
    if (s_state.flutter_phase > 1.f)
      s_state.flutter_phase -= 1.f;
    float tri2 = (s_state.flutter_phase < 0.5f)
                     ? (s_state.flutter_phase * 4.f - 1.f)
                     : (3.f - s_state.flutter_phase * 4.f);

    static float drift = 0.f;
    if (osc_white(s_state.rng_state) > 0.99f) {
      drift += (osc_white(s_state.rng_state) - 0.5f) * 0.01f;
    }
    if (drift > 1.f)
      drift = 1.f;
    if (drift < -1.f)
      drift = -1.f;

    float total_mod = (tri1 * 0.6f) + (tri2 * 0.3f) + (drift * 0.1f);

    static float smoothed_mod = 0.f;
    smoothed_mod += 0.0005f * (total_mod - smoothed_mod);

    // Modulate delay time for Vibrato
    float current_delay = delay_samples_base + (smoothed_mod * mod_depth);
    if (current_delay < 10.f)
      current_delay = 10.f;

    // 2. Write Input to Delay (No Feedback)
    // We saturate BEFORE the delay to act like recording to tape
    float saturated_in = softclip(mono_in * drive);
    s_state.s_delay_ram.write(saturated_in);

    // 3. Read from Delay
    float delayed_sig = s_state.s_delay_ram.read(current_delay);

    // 4. Post-Process: Bandpass Filter
    // LPF (One-Pole)
    s_state.lpf.process(delayed_sig, lpf_coeff);

    // HPF (One-Pole subtractive)
    // y_hpf = input - y_lpf
    // We use a separate OnePole state for the HPF part
    float hpf_in = delayed_sig;
    s_state.hpf.process(
        hpf_in,
        hpf_coeff); // hpf_in becomes the low-passed signal of the HPF branch
    delayed_sig = delayed_sig - hpf_in; // Subtract lows to get highs

    // Add Noise
    float noise = (osc_white(s_state.rng_state) - 0.5f) * noise_level;
    float out_sig = delayed_sig + noise;

    // Apply Gain Compensation
    out_sig *= gain_comp;

    // 5. Output
    float out_l = out_sig;
    float out_r = out_sig;

    *out++ = out_l;
    *out++ = out_r;
  }
}

void DELFX_PARAM(uint8_t index, int32_t value) {
  const float valf = q31_to_f32(value);
  switch (index) {
  case k_user_delfx_param_time:
    s_state.p_time = valf;
    break;
  case k_user_delfx_param_depth:
    s_state.p_depth = valf;
    break;
  default:
    break;
  }
}
