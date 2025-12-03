#include "cache.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Cache s_cache;

// Helper: Random float 0..1 (LCG)
static uint32_t s_rand_seed = 1;
static inline float random_f() {
  s_rand_seed = s_rand_seed * 1664525 + 1013904223;
  return (float)s_rand_seed / 4294967296.0f;
}

void Cache::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  len_param = 0.5f;
  prob_param = 0.0f;
  mix_param = 0.5f;

  looping = false;
  read_pos = 0.0f;
  loop_start = 0.0f;
  loop_end = 0.0f;
  loop_len_samples = 48000.0f * 0.5f; // Default 0.5s
  timer = 0.0f;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Cache::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Calculate Loop Length
  // 10ms to 1000ms
  float target_len = 480.0f + len_param * 47520.0f;
  loop_len_samples = target_len; // Update dynamically? Or only on trigger?
  // Let's update dynamically but only apply on next trigger to avoid pitch
  // shifts.

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_ram[write_pos] = in_mono;

    // Timer logic
    timer += 1.0f;
    if (timer >= loop_len_samples) {
      timer = 0.0f;
      // Check Probability
      if (random_f() < prob_param) {
        // Trigger Loop
        looping = true;
        loop_end = (float)write_pos;
        loop_start = loop_end - loop_len_samples;
        if (loop_start < 0)
          loop_start += MAX_DELAY_RAM;
        read_pos = loop_start;
      } else {
        // Stop Looping
        looping = false;
      }
    }

    float out_L = in_L;
    float out_R = in_R;

    if (looping) {
      // Read from loop
      int idx = (int)read_pos;
      if (idx >= MAX_DELAY_RAM)
        idx -= MAX_DELAY_RAM;

      float loop_val = delay_ram[idx];

      // Advance read pos
      read_pos += 1.0f;

      // Check loop wrap
      // Distance from start
      float dist = read_pos - loop_start;
      if (dist < 0)
        dist += MAX_DELAY_RAM;

      if (dist >= loop_len_samples) {
        read_pos = loop_start;
      }

      // Mix
      out_L = in_L * (1.0f - mix_param) + loop_val * mix_param;
      out_R = in_R * (1.0f - mix_param) + loop_val * mix_param;
    }

    *x = out_L;
    *(x + 1) = out_R;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Cache::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Loop Len
    len_param = val_f;
    break;
  case k_user_delfx_param_depth: // Prob
    prob_param = val_f;
    break;
  case k_user_delfx_param_shift_depth: // Mix
    mix_param = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void DELFX_INIT(uint32_t platform, uint32_t api) {
  s_cache.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) { s_cache.Process(xn, frames); }
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_cache.OnParam(index, value);
}
}
