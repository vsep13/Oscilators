#include "hollow.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Hollow s_hollow;

void Hollow::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  time_param = 0.5f;
  depth_param = 0.5f;
  mix_param = 0.5f;

  comb1_pos = 0;
  comb2_pos = 0;
  comb3_pos = 0;
  comb4_pos = 0;
  ap1_pos = 0;
  ap2_pos = 0;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Hollow::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  float feedback = time_param * 0.95f;
  float ap_gain = 0.5f;

  // Offsets in buffer
  float *comb1_buf = delay_ram;
  float *comb2_buf = delay_ram + kComb1Len;
  float *comb3_buf = delay_ram + kComb1Len + kComb2Len;
  float *comb4_buf = delay_ram + kComb1Len + kComb2Len + kComb3Len;
  float *ap1_buf = delay_ram + kComb1Len + kComb2Len + kComb3Len + kComb4Len;
  float *ap2_buf =
      delay_ram + kComb1Len + kComb2Len + kComb3Len + kComb4Len + kAP1Len;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Parallel Combs
    float c1 = comb1_buf[comb1_pos];
    float c2 = comb2_buf[comb2_pos];
    float c3 = comb3_buf[comb3_pos];
    float c4 = comb4_buf[comb4_pos];

    comb1_buf[comb1_pos] = in_mono + c1 * feedback;
    comb2_buf[comb2_pos] = in_mono + c2 * feedback;
    comb3_buf[comb3_pos] = in_mono + c3 * feedback;
    comb4_buf[comb4_pos] = in_mono + c4 * feedback;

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
    float ap1_out = -ap1_in + ap1_delayed * (1.0f - ap_gain); // Simplified AP?
    // Standard AP: out = -g*in + delayed; buffer = in + g*delayed
    // Or: out = delayed - g*in; buffer = in + g*delayed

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

    float wet = ap2_val * 0.2f; // Scale down

    *x = in_L * (1.0f - mix_param) + wet * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet * mix_param;

    x += 2;
  }
}

void Hollow::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_revfx_param_time: // Time
    time_param = val_f;
    break;
  case k_user_revfx_param_depth: // Depth
    depth_param = val_f;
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
  s_hollow.Init(platform, api);
}
void REVFX_PROCESS(float *xn, uint32_t frames) { s_hollow.Process(xn, frames); }
void REVFX_PARAM(uint8_t index, int32_t value) {
  s_hollow.OnParam(index, value);
}
}
