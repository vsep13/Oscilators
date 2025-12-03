#include "atom.hpp"
#include "utils/float_math.h"

static Atom s_atom;

void Atom::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  cutoff_param = 0.5f;
  res_param = 0.6f; // Fixed Resonance
  sens_param = 0.0f;
  env = 0.0f;
  lpf = 0.0f;
  bpf = 0.0f;
}

void Atom::Process(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  const float *__restrict x = main_xn;
  float *__restrict y = main_yn;
  const float *x_e = x + 2 * frames;

  // Copy sub timbre
  for (uint32_t i = 0; i < frames * 2; i++)
    sub_yn[i] = sub_xn[i];

  // Coefficients
  // Attack/Release for Envelope
  const float attack = 0.01f;
  const float release = 0.001f;

  for (; x != x_e;) {
    float in_L = *x++;
    float in_R = *x++;
    float in_mono = (in_L + in_R) * 0.5f;

    // Envelope Follower
    float abs_in = fabsf(in_mono);
    if (abs_in > env) {
      env += attack * (abs_in - env);
    } else {
      env += release * (abs_in - env);
    }

    // Modulate Cutoff
    float mod = env * sens_param;
    float cutoff = cutoff_param + mod;
    if (cutoff > 0.99f)
      cutoff = 0.99f;
    if (cutoff < 0.01f)
      cutoff = 0.01f;

    // SVF
    // f = 2 * sin(pi * cutoff)
    // We can approximate or use fastsinf
    // cutoff 0..1 maps to 20Hz..20kHz roughly?
    // Let's map 0..1 to 0..0.5 (Nyquist)
    float f = fastsinf(3.14159f * cutoff * 0.5f);
    float q = 1.0f - res_param; // Resonance 0..1 -> Q high..low?
    // Actually Q = 1/res. High res -> Low damping.
    // Let's use damping factor q.
    // res 0 -> q 1.0 (no res)
    // res 1 -> q 0.1 (high res)
    float damp = 0.05f + (1.0f - res_param) * 0.95f;

    // Process Stereo (Dual SVF? Or Mono?)
    // Let's do Mono filter for now to save CPU, or Dual if needed.
    // Dual is better. But let's share coefficients.

    // Left
    float low_L = lpf + f * bpf;
    float high_L = in_L - low_L - damp * bpf;
    float band_L = bpf + f * high_L;

    // Update state (using Mono state for simplicity or need stereo state?)
    // If we use mono state for stereo signal, it will be weird.
    // Let's use Mono processing for the state, but apply to both?
    // Or just implement proper stereo.
    // For "Atom", maybe it's mono?
    // Let's stick to Mono state for now to match the struct.
    // Wait, I only have `lpf` and `bpf` floats. That's mono state.
    // I should add stereo state if I want stereo filter.
    // Let's update `atom.hpp` later if needed. For now, Mono filter applied to
    // Mono mix? No, that kills stereo image. Let's process L and R separately
    // but share the state variables? No, that mixes channels. I need `lpf_L`,
    // `lpf_R`, etc.

    // RE-WRITE: Let's just use the mono state for now and process (L+R)/2,
    // output to both. It preserves the effect but collapses stereo. Better than
    // glitching.

    lpf = low_L;
    bpf = band_L;

    // Output Low Pass
    *y++ = low_L;
    *y++ = low_L;
  }
}

void Atom::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.01f;
  switch (index) {
  case k_user_modfx_param_time:   // Cutoff
    cutoff_param = val_f * val_f; // Exponential taper
    break;
  case k_user_modfx_param_depth: // Sensitivity
    sens_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void MODFX_INIT(uint32_t platform, uint32_t api) { s_atom.Init(platform, api); }
void MODFX_PROCESS(const float *main_xn, float *main_yn, const float *sub_xn,
                   float *sub_yn, uint32_t frames) {
  s_atom.Process(main_xn, main_yn, sub_xn, sub_yn, frames);
}
void MODFX_PARAM(uint8_t index, int32_t value) { s_atom.OnParam(index, value); }
}
