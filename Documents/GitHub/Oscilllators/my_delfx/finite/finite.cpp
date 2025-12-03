#include "finite.hpp"
#include "utils/float_math.h"

// Allocate buffer in SDRAM
static __attribute__((section(".sdram"))) float s_delay_ram[MAX_DELAY_RAM];

static Finite s_finite;

void Finite::Init(uint32_t platform, uint32_t api) {
  (void)platform;
  (void)api;
  delay_ram = s_delay_ram;
  write_pos = 0;

  pitch_param = 0.5f;
  fine_param = 0.5f;
  mix_param = 0.5f;

  spawn_timer = 0.0f;

  for (int i = 0; i < kNumGrains; i++) {
    grains[i].active = false;
  }

  // Clear buffer
  for (int i = 0; i < MAX_DELAY_RAM; i++)
    delay_ram[i] = 0.0f;
}

void Finite::Process(float *xn, uint32_t frames) {
  float *__restrict x = xn;
  const float *x_e = x + 2 * frames;

  // Pitch: -12 to +12 semitones
  float pitch = (pitch_param * 24.0f) - 12.0f;

  // Fine: -50 to +50 cents
  float fine = (fine_param * 100.0f) - 50.0f;

  float total_pitch = pitch + fine / 100.0f;
  float speed = fasterpow2f(total_pitch / 12.0f);

  float grain_size = 2400.0f; // 50ms
  float overlap = 0.5f;
  float spawn_period = grain_size * overlap;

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
          // Start reading from current write pos - grain size (buffer)
          // Actually, we want to read from the past.
          // Let's start reading from write_pos - grain_size.
          grains[i].start_pos = (float)write_pos - grain_size;
          if (grains[i].start_pos < 0)
            grains[i].start_pos += MAX_DELAY_RAM;

          grains[i].play_pos = 0.0f;
          grains[i].speed = speed;
          break;
        }
      }
    }

    // Process Grains
    float wet_L = 0.0f;
    float wet_R = 0.0f;

    for (int i = 0; i < kNumGrains; i++) {
      if (grains[i].active) {
        float r_idx = grains[i].start_pos + grains[i].play_pos;
        if (r_idx >= MAX_DELAY_RAM)
          r_idx -= MAX_DELAY_RAM;

        int idx = (int)r_idx;
        float frac = r_idx - idx;
        int idx2 = (idx + 1);
        if (idx2 >= MAX_DELAY_RAM)
          idx2 = 0;

        float val = delay_ram[idx] * (1.0f - frac) + delay_ram[idx2] * frac;

        // Window (Hanning)
        // 0.5 - 0.5 * cos(2pi * p)
        float p = grains[i].play_pos / grain_size;
        float window = 0.5f - 0.5f * fastercosf(2.0f * 3.14159f * p);

        val *= window;

        wet_L += val;
        wet_R += val;

        // Advance
        grains[i].play_pos += grains[i].speed;
        if (grains[i].play_pos >= grain_size) {
          grains[i].active = false;
        }
      }
    }

    // Normalize (overlap 2 grains -> max amp 1.0?)
    // Hanning window sums to 1.0 with 50% overlap.
    // So normalization is not strictly needed if overlap is perfect.

    *x = in_L * (1.0f - mix_param) + wet_L * mix_param;
    *(x + 1) = in_R * (1.0f - mix_param) + wet_R * mix_param;

    x += 2;

    write_pos++;
    if (write_pos >= MAX_DELAY_RAM)
      write_pos = 0;
  }
}

void Finite::OnParam(uint8_t index, int32_t value) {
  float val_f = (float)value * 0.0009775171f; // 1/1023

  switch (index) {
  case k_user_delfx_param_time: // Pitch
    pitch_param = val_f;
    break;
  case k_user_delfx_param_depth: // Fine
    fine_param = val_f;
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
  s_finite.Init(platform, api);
}
void DELFX_PROCESS(float *xn, uint32_t frames) { s_finite.Process(xn, frames); }
void DELFX_PARAM(uint8_t index, int32_t value) {
  s_finite.OnParam(index, value);
}
}
