# QuadFM - 4-Operator FM Synthesizer

QuadFM is a powerful 4-operator Frequency Modulation synthesizer engine. It allows you to create complex, evolving, and metallic timbres by modulating the frequency of oscillators with other oscillators.

## Signal Flow & Algorithms

QuadFM features 4 Operators (Oscillators). **Operator 1** is always the main carrier (the one you hear), while Operators 2, 3, and 4 are modulators (they change the sound of the carrier).

The **Algorithm** parameter changes how these operators are connected:

| Knob Value | Algorithm | Structure | Description |
| :--- | :--- | :--- | :--- |
| **0** | **Stack** | `4 -> 3 -> 2 -> 1` | All operators in series. Creates very complex, rich harmonics. Great for leads and distortion. |
| **1** | **2 Stacks** | `4 -> 3` & `2 -> 1` | Two separate FM pairs modulating Op 1. Good for combining two distinct timbres. |
| **2** | **Branch** | `(4 + 3) -> 2 -> 1` | Ops 4 and 3 both modulate Op 2, which modulates Op 1. |
| **3** | **Parallel** | `4 -> 3` + `2 -> 1` | **Op 1 and Op 3 are both carriers.** You hear a mix of two separate FM sounds. |
| **4** | **Fan** | `(4 + 3 + 2) -> 1` | All three modulators directly hit Op 1. Good for noisy or bell-like textures. |

*Note: In all algorithms, **Operator 4** has self-feedback.*

## Parameters

| Parameter | Knob | Description |
| :--- | :--- | :--- |
| **Algorithm** | Shape | Selects the FM algorithm (0-4). |
| **Mod Depth** | Shift-Shape | Controls the output level of all **Modulators**. Uses a **squared curve** for fine control at low levels. Turn it up for metallic/bright sounds. |
| **Ratio Op2** | Param 1 | Sets the frequency ratio of Operator 2 (0-100).<br>• **0**: Default (2.0)<br>• **Value / 4 = Ratio**<br>• **4**: 1.0<br>• **6**: 1.5<br>• **8**: 2.0<br>• **100**: 25.0 |
| **Ratio Op3** | Param 2 | Sets the frequency ratio of Operator 3 (0-100).<br>• **0**: Default (3.0)<br>• **Value / 4 = Ratio** |
| **Ratio Op4** | Param 3 | Sets the frequency ratio of Operator 4 (0-100).<br>• **0**: Default (4.0)<br>• **Value / 4 = Ratio** |
| **Feedback** | Param 4 | Controls the feedback of Operator 4. Uses a **squared curve** and is capped at 80% to prevent white noise/cutouts. |
| **Release** | Param 5 | Controls the release time of the amplitude envelope. |
| **Detune** | Param 6 | Controls the detuning spread between operators for a thicker, chorus-like sound. |

## Default Settings
When you load the oscillator with all knobs at zero:
*   **Algorithm**: 0 (Stack)
*   **Ratios**: Op1=1, Op2=2, Op3=3, Op4=4 (Harmonic Series)
*   **Result**: A rich, complex tone immediately usable without tweaking.

## Sound Design Tips

1.  **Classic FM Bass**: Use **Algorithm 0**. Set **Ratio Op2** to 1 or 2. Keep **Mod Depth** low/medium. Add a bit of **Feedback**.
2.  **Bell Tones**: Use **Algorithm 4**. Set **Ratio Op2** to 2, **Ratio Op3** to 3, **Ratio Op4** to 7. High **Mod Depth** with a short **Release**.
3.  **Electric Piano**: Use **Algorithm 1**. Set **Ratio Op2** to 1 and **Ratio Op4** to 14 (for the "tine" sound).
4.  **Chords**: Use **Algorithm 3 (Parallel)**. Since Op 1 and Op 3 are carriers, setting them to different ratios (e.g., 1 and 1.5) creates a perfect fifth interval.
