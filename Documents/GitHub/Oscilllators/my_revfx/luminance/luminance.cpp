#include "luminance.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Luminance s_luminance;

void Luminance::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  time_param = 0.5f;
  shimmer_param = 0.5f;
  mix_param = 0.5f;

  comb1_pos = 0;
  comb2_pos = 0;
  comb3_pos = 0;
  comb4_pos = 0;
  ap1_pos = 0;
  ap2_pos = 0;

  ps_phase = 0.0f;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Luminance::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  float feedback = time_param * 0.95f;
  float ap_gain = 0.5f;
  float shimmer = shimmer_param;

  // Offsets in buffer
  float *comb1_buf = delay_ram;
  float *comb2_buf = delay_ram + kComb1Len;
  float *comb3_buf = delay_ram + kComb1Len + kComb2Len;
  float *comb4_buf = delay_ram + kComb1Len + kComb2Len + kComb3Len;
  float *ap1_buf = delay_ram + kComb1Len + kComb2Len + kComb3Len + kComb4Len;
  float *ap2_buf =
      delay_ram + kComb1Len + kComb2Len + kComb3Len + kComb4Len + kAP1Len;
  float *ps_buf = delay_ram + kComb1Len + kComb2Len + kComb3Len + kComb4Len +
                  kAP1Len + kAP2Len;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Pitch Shifter (+1 Octave)
    // Read from ps_buf (which contains previous reverb output)
    ps_phase += 1.0f / (float)kPSLen;
    if (ps_phase >= 1.0f)
      ps_phase -= 1.0f;

    float p1 = ps_phase;
    float p2 = ps_phase + 0.5f;
    if (p2 >= 1.0f)
      p2 -= 1.0f;

    float d1 = p1 * (float)kPSLen;
    float d2 = p2 * (float)kPSLen;

    // Window (Triangle)
    float w1 = 1.0f - 2.0f * fabsf(p1 - 0.5f);
    float w2 = 1.0f - 2.0f * fabsf(p2 - 0.5f);

    // Read from PS buffer (circularly)
    auto read_ps = [&](float delay) -> float {
      float r_idx = (float)write_pos - delay;
      // Since ps_buf is linear in memory but we treat it as circular for the
      // pitch shifter... Actually, let's just use the main write_pos and wrap
      // around kPSLen? No, we need to write to ps_buf linearly and wrap. Let's
      // use a separate write pos for PS? Or just use the global write_pos
      // modulo kPSLen? Yes, let's treat ps_buf as a circular buffer of size
      // kPSLen.
      int wp = write_pos % kPSLen;
      float rip = (float)wp - delay;
      if (rip < 0)
        rip += kPSLen;
      int i = (int)rip;
      float frac = rip - i;
      int i2 = (i + 1) % kPSLen;
      return ps_buf[i] * (1.0f - frac) + ps_buf[i2] * frac;
    };

    float ps_out = read_ps(d1) * w1 + read_ps(d2) * w2;

    // Mix Input + Shimmer
    float reverb_in = in_mono + ps_out * shimmer;

    // Parallel Combs
    float c1 = comb1_buf[comb1_pos];
    float c2 = comb2_buf[comb2_pos];
    float c3 = comb3_buf[comb3_pos];
    float c4 = comb4_buf[comb4_pos];

    comb1_buf[comb1_pos] = reverb_in + c1 * feedback;
    comb2_buf[comb2_pos] = reverb_in + c2 * feedback;
    comb3_buf[comb3_pos] = reverb_in + c3 * feedback;
    comb4_buf[comb4_pos] = reverb_in + c4 * feedback;

    comb1_pos++;
    if (comb1_pos >= kComb1Len)
      comb1_pos = 0;
    comb2_pos++;
    if (comb2_pos >= kComb2Len)
      comb2_pos = 0;
    comb3_pos++;
    if (comb3_pos >= kComb3Len)
      comb3_pos = 0;
    comb4_pos++;
    if (comb4_pos >= kComb4Len)
      comb4_pos = 0;

    float sum = c1 + c2 + c3 + c4;

    // Series All-Pass 1
    float ap1_in = sum;
    float ap1_delayed = ap1_buf[ap1_pos];
    float ap1_buf_in = ap1_in + ap1_delayed * ap_gain;
    ap1_buf[ap1_pos] = ap1_buf_in;
    float ap1_val = ap1_delayed - ap1_in * ap_gain;
    ap1_pos++;
    if (ap1_pos >= kAP1Len)
      ap1_pos = 0;

    // Series All-Pass 2
    float ap2_in = ap1_val;
    float ap2_delayed = ap2_buf[ap2_pos];
    float ap2_buf_in = ap2_in + ap2_delayed * ap_gain;
    ap2_buf[ap2_pos] = ap2_buf_in;
    float ap2_val = ap2_delayed - ap2_in * ap_gain;
    ap2_pos++;
    if (ap2_pos >= kAP2Len)
      ap2_pos = 0;

    float wet = ap2_val * 0.2f;

    // Write Reverb Out to PS Buffer
    int wp = write_pos % kPSLen;
    ps_buf[wp] = wet; // Use wet signal for feedback shimmer

    *x = in_L * (1.0f - mix_param) + wet * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet * mix_param;

    x += 2;
    write_pos++; // Global counter, but we only use it for PS modulo
  }
}

void Luminance::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_revfx_param_time: // Time
    time_param = val_f;
    break;
  case k_user_revfx_param_depth: // Shimmer
    shimmer_param = val_f;
    break;
  case k_user_revfx_param_shift_depth: // Mix
    mix_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void REVFX_INIT(uint32_t platform, uint32_t api) {
  s_luminance.Init(platform, api);
}
void REVFX_PROCESS(float *xn, uint32_t frames) {
  s_luminance.Process(xn, frames);
}
void REVFX_PARAM(uint8_t index, int32_t value) {
  s_luminance.OnParam(index, value);
}
}
