#include "rerun.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Rerun s_rerun;

// Helper: Random float 0..1 (LCG)
static uint32_t s_rand_seed = 12345;
static inline float random_f() {
  s_rand_seed = s_rand_seed * 1664525 + 1013904223;
  return (float)s_rand_seed / 4294967296.0f;
}

void Rerun::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  time_param = 0.5f;
  depth_param = 0.5f;
  mix_param = 0.5f;

  repeating = false;
  loop_start = 0.0f;
  loop_len = 4800.0f; // 100ms default
  play_pos = 0.0f;
  timer = 0.0f;

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Rerun::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Grid: 100ms to 1s
  float grid_size = 4800.0f + time_param * 43200.0f;

  // Chance: 0 to 1
  float chance = depth_param;

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer (always record)
    delay_ram[write_pos] = in_mono;

    // Timer logic
    timer += 1.0f;
    if (timer >= grid_size) {
      timer = 0.0f;
      // Decide whether to repeat
      if (random_f() < chance) {
        repeating = true;
        // Capture last grid_size
        loop_len = grid_size;
        // Start position is current write_pos - loop_len
        loop_start = (float)write_pos - loop_len;
        if (loop_start < 0)
          loop_start += MAX_DELAY_RAM;
        play_pos = 0.0f;
      } else {
        repeating = false;
      }
    }

    float wet = 0.0f;

    if (repeating) {
      float r_idx = loop_start + play_pos;
      if (r_idx >= MAX_DELAY_RAM)
        r_idx -= MAX_DELAY_RAM;

      int idx = (int)r_idx;
      float frac = r_idx - idx;
      int idx2 = (idx + 1);
      if (idx2 >= MAX_DELAY_RAM)
        idx2 = 0;

      wet = delay_ram[idx] * (1.0f - frac) + delay_ram[idx2] * frac;

      play_pos += 1.0f;
      if (play_pos >= loop_len) {
        play_pos = 0.0f;
        // Maybe stop repeating after one loop? Or keep looping until next grid?
        // Let's keep looping until next grid decision (which happens every
        // grid_size) Since timer resets on grid_size, we are synced.
      }
    } else {
      // Not repeating, maybe just pass through or play delay?
      // Let's just be silent on wet channel when not repeating, so it acts as a
      // looper that engages occasionally. Or maybe play a simple delay? Let's
      // play simple delay to make it more useful as an effect.
      float r_idx = (float)write_pos - grid_size;
      if (r_idx < 0)
        r_idx += MAX_DELAY_RAM;
      int idx = (int)r_idx;
      wet = delay_ram[idx];
    }

    *x = in_L * (1.0f - mix_param) + wet * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet * mix_param;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Rerun::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Grid
    time_param = val_f;
    break;
  case k_user_delfx_param_depth: // Chance
    depth_param = val_f;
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
  s_rerun.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) { s_rerun.Process(xn, frames); }
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_rerun.OnParam(index, value);
}
}
