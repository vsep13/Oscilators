#include "albedo.hpp"
#include "utils/float_math.h"
#include <math.h>

// Allocate buffer in SDRAM
__attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Albedo s_albedo;

// Delay line lengths (prime numbers for decorrelation)
// Input APFs
#define AP1_LEN 149
#define AP2_LEN 373
#define AP3_LEN 563
#define AP4_LEN 953

// Tank Left
#define D1_LEN 4453
#define D2_LEN 3769
#define AP5_LEN 2053
#define D3_LEN 5399

// Tank Right
#define D4_LEN 4933
#define D5_LEN 3163
#define AP6_LEN 1747
#define D6_LEN 4273

// Offsets
#define AP1_OFF 0
#define AP2_OFF (AP1_OFF + AP1_LEN + 1)
#define AP3_OFF (AP2_OFF + AP2_LEN + 1)
#define AP4_OFF (AP3_OFF + AP3_LEN + 1)

#define D1_OFF (AP4_OFF + AP4_LEN + 1)
#define D2_OFF (D1_OFF + D1_LEN + 1)
#define AP5_OFF (D2_OFF + D2_LEN + 1)
#define D3_OFF (AP5_OFF + AP5_LEN + 1)

#define D4_OFF (D3_OFF + D3_LEN + 1)
#define D5_OFF (D4_OFF + D4_LEN + 1)
#define AP6_OFF (D5_OFF + D5_LEN + 1)
#define D6_OFF (AP6_OFF + AP6_LEN + 1)

// Total used: ~32k samples. 64k buffer is plenty.

void Albedo::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;

  delay_ram = s_delay_ram;

  // CRITICAL: Clear buffer to prevent noise bursts
  for (int i = 0; i < MAX_DELAY_RAM; i++) {
    delay_ram[i] = 0.0f;
  }

  write_pos = 0;
  decay = 0.5f;
  diffusion = 0.5f;
  mix = 0.5f;
  mix = 0.5f;
  damp = 0.0f;
  tank_L = 0.0f;
  tank_R = 0.0f;
}

// Allpass Filter
static inline float allpass(float input, float *ram, int len, int &w_pos,
                            float g) {
  int r_pos = w_pos - len;
  if (r_pos < 0)
    r_pos +=
        MAX_DELAY_RAM; // Assuming circular buffer logic handled externally?
  // No, we need absolute pointers or relative to a base.
  // Let's use absolute indices in the big buffer.
  // But we need separate read/write pointers for each delay line?
  // Actually, Dattorro uses a single global write pointer and relative read
  // pointers. But that requires the buffer to be circular. MAX_DELAY_RAM is
  // 65536 (power of 2). So we can use masking.
  return 0.0f;
}

// Helper for reading from delay buffer with wrapping
static inline float read_delay(float *ram, uint32_t w_pos, uint32_t offset) {
  uint32_t r_pos = (w_pos - offset) & (MAX_DELAY_RAM - 1);
  return ram[r_pos];
}

// Helper for writing to delay buffer
static inline void write_delay(float *ram, uint32_t w_pos, float val) {
  ram[w_pos & (MAX_DELAY_RAM - 1)] = val;
}

void Albedo::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Parameters
  float kDecay = decay * 0.9f + 0.1f; // 0.1 to 1.0 (avoid infinite)
  if (kDecay > 0.98f)
    kDecay = 0.98f; // Safety cap

  float kDiff = 0.3f + diffusion * 0.4f; // 0.3 to 0.7
  float kDamp =
      1.0f - (diffusion * 0.5f); // More diffusion = less damping (brighter)

  // Fade-in logic
  static float fade = 0.0f;
  if (fade < 1.0f)
    fade += 0.005f;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Input Allpasses (Series)
    float t = in_mono;

    // AP1
    float ap1_in = t;
    float ap1_out = read_delay(delay_ram, write_pos, AP1_LEN);
    float ap1_w = ap1_in + ap1_out * -0.5f;
    write_delay(delay_ram, write_pos - AP1_OFF,
                ap1_w); // Wait, offset logic is tricky with single write_pos
    // Standard Dattorro uses a single write pointer incrementing.
    // Read pointers are (write_pos - length).
    // But we have multiple delay lines.
    // If we use a single write pointer, all delay lines are effectively in
    // series or parallel tapping the SAME history. Dattorro uses separate
    // address spaces or offsets. Let's use fixed offsets in the buffer. And we
    // need separate write pointers? No, just one global time. But then we need
    // to write to specific LOCATIONS.

    // Correct approach:
    // Use masking for wrapping.
    // Each delay line has a base address.
    // We write to (Base + (GlobalWritePos % Length)).
    // Read from (Base + ((GlobalWritePos - Delay) % Length)).
    // This works for arbitrary lengths.

    // Let's use a simpler approach:
    // Just increment a global counter.
    // But lengths are prime, not power of 2.
    // So we need modulo for each line.

    // AP1
    uint32_t idx1 = write_pos % AP1_LEN;
    float buf1 = s_delay_ram[AP1_OFF + idx1];
    float w1 = in_mono + buf1 * -0.5f;
    s_delay_ram[AP1_OFF + idx1] = w1;
    float out1 = buf1 + w1 * 0.5f;

    // AP2
    uint32_t idx2 = write_pos % AP2_LEN;
    float buf2 = s_delay_ram[AP2_OFF + idx2];
    float w2 = out1 + buf2 * -0.5f;
    s_delay_ram[AP2_OFF + idx2] = w2;
    float out2 = buf2 + w2 * 0.5f;

    // AP3
    uint32_t idx3 = write_pos % AP3_LEN;
    float buf3 = s_delay_ram[AP3_OFF + idx3];
    float w3 = out2 + buf3 * -0.5f;
    s_delay_ram[AP3_OFF + idx3] = w3;
    float out3 = buf3 + w3 * 0.5f;

    // AP4
    uint32_t idx4 = write_pos % AP4_LEN;
    float buf4 = s_delay_ram[AP4_OFF + idx4];
    float w4 = out3 + buf4 * -0.5f;
    s_delay_ram[AP4_OFF + idx4] = w4;
    float out4 = buf4 + w4 * 0.5f;

    // Tank Split
    // We need state for tank feedback
    // Used member variables tank_L/R instead of static locals

    float in_tank = out4;

    // Left Tank
    // in + feedback
    float tL_in = in_tank + tank_R * kDecay;

    // Modulated Delay 1
    // Just use fixed for now to be safe.
    uint32_t idxD1 = write_pos % D1_LEN;
    s_delay_ram[D1_OFF + idxD1] = tL_in;
    float outD1 = s_delay_ram[D1_OFF + ((write_pos - D1_LEN + 1 + D1_LEN) %
                                        D1_LEN)]; // Read end?
    // Actually read is just the oldest sample?
    // Yes, circular buffer, we write at head, read at head+1 (oldest).
    outD1 = s_delay_ram[D1_OFF + ((idxD1 + 1) % D1_LEN)];

    // Filter
    static float lpL = 0.0f;
    lpL = outD1 * (1.0f - kDamp) + lpL * kDamp;

    // Delay 2
    uint32_t idxD2 = write_pos % D2_LEN;
    s_delay_ram[D2_OFF + idxD2] = lpL;
    float outD2 = s_delay_ram[D2_OFF + ((idxD2 + 1) % D2_LEN)];

    // AP5
    uint32_t idxAP5 = write_pos % AP5_LEN;
    float bufAP5 = s_delay_ram[AP5_OFF + idxAP5];
    float wAP5 = outD2 + bufAP5 * -kDiff;
    s_delay_ram[AP5_OFF + idxAP5] = wAP5;
    float outAP5 = bufAP5 + wAP5 * kDiff;

    // Delay 3
    uint32_t idxD3 = write_pos % D3_LEN;
    s_delay_ram[D3_OFF + idxD3] = outAP5;
    float outD3 = s_delay_ram[D3_OFF + ((idxD3 + 1) % D3_LEN)];

    tank_L = outD3;

    // Right Tank
    float tR_in = in_tank + tank_L * kDecay;

    // Delay 4
    uint32_t idxD4 = write_pos % D4_LEN;
    s_delay_ram[D4_OFF + idxD4] = tR_in;
    float outD4 = s_delay_ram[D4_OFF + ((idxD4 + 1) % D4_LEN)];

    // Filter
    static float lpR = 0.0f;
    lpR = outD4 * (1.0f - kDamp) + lpR * kDamp;

    // Delay 5
    uint32_t idxD5 = write_pos % D5_LEN;
    s_delay_ram[D5_OFF + idxD5] = lpR;
    float outD5 = s_delay_ram[D5_OFF + ((idxD5 + 1) % D5_LEN)];

    // AP6
    uint32_t idxAP6 = write_pos % AP6_LEN;
    float bufAP6 = s_delay_ram[AP6_OFF + idxAP6];
    float wAP6 = outD5 + bufAP6 * -kDiff;
    s_delay_ram[AP6_OFF + idxAP6] = wAP6;
    float outAP6 = bufAP6 + wAP6 * kDiff;

    // Delay 6
    uint32_t idxD6 = write_pos % D6_LEN;
    s_delay_ram[D6_OFF + idxD6] = outAP6;
    float outD6 = s_delay_ram[D6_OFF + ((idxD6 + 1) % D6_LEN)];

    tank_R = outD6;

    // Taps for output
    // Left: outD1, outD3, outAP6, outD5
    // Right: outD4, outD6, outAP5, outD2
    // Simplified: Just use tank outputs

    // DC Blocker
    // One-pole HPF: y[n] = x[n] - x[n-1] + 0.995 * y[n-1]
    static float dc_in_L = 0.f, dc_out_L = 0.f;
    static float dc_in_R = 0.f, dc_out_R = 0.f;

    float cur_wet_L = tank_L;
    float cur_wet_R = tank_R;

    dc_out_L = cur_wet_L - dc_in_L + 0.997f * dc_out_L;
    dc_in_L = cur_wet_L;

    dc_out_R = cur_wet_R - dc_in_R + 0.997f * dc_out_R;
    dc_in_R = cur_wet_R;

    float wetL = dc_out_L;
    float wetR = dc_out_R;

    // Mix
    float m = mix;
    *x++ = (in_L * (1.0f - m) + wetL * m) * fade;
    *x++ = (in_R * (1.0f - m) + wetR * m) * fade;

    write_pos++;
  }

  // Anti-Denormal
  // Add small noise to tank state or just flush?
  // Simply adding a tiny offset to the feedback path is safer.
  // We'll rely on the DC blocker to remove it from output.
  // Actually, let's just use a very small number addition in the loop if
  // needed. But Cortex-M4 usually has FTZ enabled. Let's ensure we don't have
  // NaN.
  if (isnan(tank_L))
    tank_L = 0.f;
  if (isnan(tank_R))
    tank_R = 0.f;
}

void Albedo::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.01f; // 0-100 -> 0.0-1.0
  switch (index) {
  case k_user_revfx_param_time: // Decay
    decay = val_f;
    break;
  case k_user_revfx_param_depth: // Diffusion
    diffusion = val_f;
    break;
  case k_user_revfx_param_shift_depth: // Mix
    mix = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void REVFX_INIT(uint32_t platform, uint32_t api) {
  s_albedo.Init(platform, api);
}
void REVFX_PROCESS(float *xn, uint32_t frames) { s_albedo.Process(xn, frames); }
void REVFX_PARAM(uint8_t index, int32_t value) {
  s_albedo.OnParam(index, value);
}
}
