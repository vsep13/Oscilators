# Model D - Minimoog Emulation

Model D is a virtual analog oscillator designed to emulate the thick, warm sound of the legendary Minimoog Model D. It features a 3-oscillator stack, analog drift, and a sub-oscillator.

## Signal Flow

*   **Oscillator 1**: The root oscillator (tuned to the note you play).
*   **Oscillator 2 & 3**: Detunable oscillators that create the "chorus" effect.
*   **Sub Oscillator**: A square wave one octave below the root.

## Parameters

| Parameter | Knob | Description |
| :--- | :--- | :--- |
| **Mix** | Shape | Controls the oscillator mix.<br>• **0% (Left)**: Only Oscillator 1 (Clean).<br>• **100% (Right)**: All 3 Oscillators (Thick/Unison). |
| **Detune** | Shift-Shape | Controls the detune amount for Osc 2 and 3.<br>• **0%**: Perfect tuning.<br>• **100%**: Heavy detune (honky-tonk/swarm). |
| **Waveform** | Param 1 | Selects the waveform for all 3 oscillators:<br>• **0**: Sawtooth (Classic Lead/Bass)<br>• **1**: Triangle (Flute/Mellow)<br>• **2**: Pulse (Square/Hollow)<br>• **3**: Sharktooth (Hybrid Saw/Tri) |
| **Sub Level** | Param 2 | Controls the volume of the Sub-Oscillator (Square wave -1 octave). |
| **Drift** | Param 3 | Controls the amount of analog pitch drift/instability. |

## Sound Design Tips

1.  **Classic Mini Lead**:
    *   **Waveform**: Sawtooth (0)
    *   **Mix**: 100% (Full 3-Osc)
    *   **Detune**: 15-20% (Just enough for thickness)
    *   **Drift**: 10%

2.  **Fat Bass**:
    *   **Waveform**: Sawtooth (0) or Pulse (2)
    *   **Mix**: 50%
    *   **Sub Level**: 50-75%
    *   **Filter**: Close the cutoff on the Minilogue XD filter.

3.  **Creamy Triangle**:
    *   **Waveform**: Triangle (1)
    *   **Mix**: 100%
    *   **Detune**: 30%
    *   **Drift**: 20%
    *   Great for flute-like or mellow lead sounds.
