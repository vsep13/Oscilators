# OB-Xa User Oscillator

A Korg logue SDK user oscillator inspired by the classic Oberheim OB-Xa architecture. It features dual oscillators per voice, organic analog drift/slop, and the signature "Saw + Pulse" waveform combination.

## Features

- **Dual Oscillator Engine**: Two virtual oscillators (A & B) per voice.
- **Analog Slop & Drift**: Per-voice random detune and slow pitch drift for organic texture.
- **OB-Style Waveforms**: Authentic phase-offset mixing for Saw+Pulse sounds.
- **Stereo Spread Ready**: Works perfectly with the Minilogue XD's voice spread for massive unison stacks.

## Controls

### Main Panel
- **SHAPE**: Waveform Blend
    - **0%**: Pulse Only
    - **25%**: Saw Only
    - **50%**: Saw + Pulse (Classic OB Combo)
    - **75%**: Triangle Blend
    - **100%**: Triangle
- **SHIFT-SHAPE**: Pulse Width & PWM
    - **0-50%**: Manual Pulse Width (50% to Narrow)
    - **50-100%**: Introduces LFO modulation to Pulse Width (PWM)

### User Parameters
1. **Detune**: Detunes Oscillator B relative to A (+/- 50 cents). Key for the "fat" sound.
2. **Slop**: Controls the amount of static per-voice variance. Higher values = more "vintage" uncalibrated feel.
3. **Drift**: Amount of slow, random pitch wandering.
4. **Mix**: Balance between Osc A and Osc B. (Center = Equal).
5. **Vibrato**: Internal LFO for pitch modulation (independent of main synth LFO).
6. **Drive**: Overdrive control. 0% = Clean, 100% = Saturated (3x Gain). Replaces "Bright".

### Modulation
- **Onboard LFO**: The Minilogue XD's main LFO can target the **Shape** parameter to modulate the waveform mix (e.g. fading from Pulse to Saw to Triangle).

## Presets / Sound Design Tips

### Classic OB Brass
- **Shape**: 50% (Saw+Pulse)
- **Detune**: +10 cents
- **Slop**: 20%
- **Drive**: 40% (Slight saturation)
- **Envelope**: Medium attack, sustain, short release. Filter slightly closed.

### Warm Analog Pad
- **Shape**: 25% (Saw) or 75% (Tri blend)
- **Detune**: +15 cents
- **Drift**: 40%
- **Slop**: 50%
- **Drive**: 10% (Clean)
- **Shift-Shape**: 70% (Slow PWM)

### Unison Lead
- **Shape**: 50% or 100%
- **Detune**: +10 cents
- **Mix**: 50%
- **Synth Mode**: UNISON
- **Drive**: 80% (Aggressive)
