#include "time.hpp"
#include "utils/float_math.h"

static Time s_time;
static float s_delay_ram[MAX_DELAY_RAM] __sdram;

void Time::Init(uint32_t platform, uint32_t api) {
  time_param = 0.5f;
  depth_param = 0.5f;
  mix = 0.5f;
  delay_ram = s_delay_ram;
  write_pos = 0;
  spawn_timer = 0.f;

  for (int i = 0; i < kNumGrains; i++) {
    grains[i].active = false;
  }

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++) {
    s_delay_ram[i] = 0.f;
  }
}

static inline float random_f() { return (float)fx_rand() / 4294967296.0f; }

void Time::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  float delay_time_samples =
      480.0f + time_param * (MAX_DELAY_RAM / 2 - 480);    // 10ms to Max
  float grain_size_base = 480.0f + depth_param * 4800.0f; // 10ms to 100ms
  float density_period = grain_size_base * 0.5f;          // Overlap

  for (; x != x_e;) {
    float in_L = *x;
    float in_R = *(x + 1);

    // Write to buffer (Stereo interleaved? No, let's do Mono buffer for
    // simplicity or Stereo?) I allocated 192000 floats. If I want stereo delay,
    // I need 2 buffers or interleaved. Let's do interleaved. But MAX_DELAY_RAM
    // is total floats. So 96000 stereo frames.

    s_delay_ram[write_pos] = in_L;
    s_delay_ram[write_pos + 1] = in_R;

    uint32_t current_write_pos = write_pos;

    write_pos += 2;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;

    // Spawn Grains
    spawn_timer += 1.0f;
    if (spawn_timer >= density_period) {
      spawn_timer = 0.f;
      for (int i = 0; i < kNumGrains; i++) {
        if (!grains[i].active) {
          grains[i].active = true;
          // Start position: current write pos - delay time
          float read_start = (float)current_write_pos -
                             delay_time_samples * 2.0f; // *2 for stereo
          if (read_start < 0)
            read_start += MAX_DELAY_RAM;

          grains[i].start = read_start;
          grains[i].pos = 0.f;                     // Relative pos
          grains[i].size = grain_size_base * 2.0f; // Stereo samples
          grains[i].speed = 1.0f;                  // Normal speed for now
          grains[i].amp = 1.0f;
          break;
        }
      }
    }

    // Process Grains
    float wet_L = 0.f;
    float wet_R = 0.f;
    int active_count = 0;

    for (int i = 0; i < kNumGrains; i++) {
      if (grains[i].active) {
        active_count++;

        float r_idx = grains[i].start + grains[i].pos;
        if (r_idx >= MAX_DELAY_RAM)
          r_idx -= MAX_DELAY_RAM;

        int idx_i = (int)r_idx;
        // Ensure alignment to even (stereo pair)
        idx_i &= ~1;

        float g_L = s_delay_ram[idx_i];
        float g_R = s_delay_ram[idx_i + 1];

        // Window
        float progress = grains[i].pos / grains[i].size;
        float env = 0.f;
        // Hanning window approximation
        // 0.5 - 0.5 * cos(2pi * p)
        // Or simple triangle
        if (progress < 0.5f)
          env = progress * 2.0f;
        else
          env = 2.0f - progress * 2.0f;

        wet_L += g_L * env;
        wet_R += g_R * env;

        grains[i].pos += 2.0f * grains[i].speed; // +2 for stereo
        if (grains[i].pos >= grains[i].size) {
          grains[i].active = false;
        }
      }
    }

    // Normalize
    if (active_count > 0) {
      float norm = 1.0f / sqrtf((float)active_count);
      wet_L *= norm;
      wet_R *= norm;
    }

    *x = in_L * (1.0f - mix) + wet_L * mix;
    x++;
    *x = in_R * (1.0f - mix) + wet_R * mix;
    x++;
  }
}

void Time::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value / 1023.0f;

  switch (index) {
  case k_user_delfx_param_time:
    time_param = val_f;
    break;
  case k_user_delfx_param_depth:
    depth_param = val_f;
    break;
  case k_user_delfx_param_shift_depth:
    mix = val_f;
    break;
  default:
    break;
  }
}

extern "C" {
void DELFX_INIT(uint32_t platform, uint32_t api) { s_time.Init(platform, api); }
void DELFX_PROCESS(float *xn, uint32_t frames) { s_time.Process(xn, frames); }
void DELFX_PARAM(uint8_t index, int32_t value) { s_time.OnParam(index, value); }
}
