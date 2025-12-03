# GenLoss MKII ModFX

A Chase Bliss Generation Loss MKII emulation for the Korg Minilogue XD.

## Controls

- **TIME Knob**: Controls the "Rate" of the tape degradation.
    - **0%**: Slow, organic "Wow" (pitch drifting).
    - **100%**: Fast, chaotic "Flutter" (tape crinkle/noise).
- **DEPTH Knob**: Controls the "Amount" of degradation.
    - **0%**: Clean tape sound.
    - **100%**: Heavy saturation, frequent dropouts, and pitch instability.

## Features

- **Stereo Tape Emulation**: (Currently Mono-summed for CPU efficiency in v1).
- **Saturation**: Analog-style soft clipping driven by Depth.
- **Failure Artifacts**: Random audio dropouts mimicking tape splices/damage.
- **EQ Models**: (Internal placeholder) CPR-3300 frequency response.

## Installation

1. Build the project using `make`.
2. Load `genloss.mnlgxdunit` onto your Minilogue XD using the Korg Sound Librarian.
3. Select "GenLoss MKII" in the ModFX slot.
