#include "droplet.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Droplet s_droplet;

// Helper: Random float 0..1 (LCG)
static uint32_t s_rand_seed = 1;
static inline float random_f() {
  s_rand_seed = s_rand_seed * 1664525 + 1013904223;
  return (float)s_rand_seed / 4294967296.0f;
}

void Droplet::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  rate_param = 0.5f;
  depth_param = 0.5f;
  mix_param = 0.5f;

  spawn_timer = 0.0f;

  for (int i = 0; i < kNumGrains; i++) {
    grains[i].active = false;
  }

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Droplet::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Rate: 1Hz to 20Hz
  float spawn_period = 48000.0f / (1.0f + rate_param * 19.0f);

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);
    float in_mono = (in_L + in_R) * 0.5f;

    // Write to buffer
    delay_ram[write_pos] = in_mono;

    // Spawn Grains
    spawn_timer += 1.0f;
    if (spawn_timer >= spawn_period) {
      spawn_timer = 0.0f;
      // Find inactive grain
      for (int i = 0; i < kNumGrains; i++) {
        if (!grains[i].active) {
          grains[i].active = true;
          // Random delay: 10ms to 1s
          grains[i].delay = 480.0f + random_f() * depth_param * 47520.0f;
          grains[i].pan = random_f();
          grains[i].amp = 1.0f;
          break;
        }
      }
    }

    // Process Grains
    float wet_L = 0.0f;
    float wet_R = 0.0f;

    for (int i = 0; i < kNumGrains; i++) {
      if (grains[i].active) {
        float r_idx = (float)write_pos - grains[i].delay;
        if (r_idx < 0)
          r_idx += MAX_DELAY_RAM;

        int idx = (int)r_idx;
        float frac = r_idx - idx;
        int idx2 = (idx + 1);
        if (idx2 >= MAX_DELAY_RAM)
          idx2 = 0;

        float val = delay_ram[idx] * (1.0f - frac) + delay_ram[idx2] * frac;
        val *= grains[i].amp;

        wet_L += val * (1.0f - grains[i].pan);
        wet_R += val * grains[i].pan;

        // Decay
        grains[i].amp *= 0.999f;
        if (grains[i].amp < 0.001f) {
          grains[i].active = false;
        }
      }
    }

    // Normalize?
    wet_L *= 0.5f;
    wet_R *= 0.5f;

    *x = in_L * (1.0f - mix_param) + wet_L * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet_R * mix_param;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Droplet::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Rate
    rate_param = val_f;
    break;
  case k_user_delfx_param_depth: // Depth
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
  s_droplet.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) {
  s_droplet.Process(xn, frames);
}
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_droplet.OnParam(index, value);
}
}
