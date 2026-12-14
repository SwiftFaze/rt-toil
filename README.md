# Skitter

A glitch effect for hyperglitch, breakcore and found-sound work. VST3 for Windows, plus a standalone app.

Skitter records whatever passes through it and mangles that recording in time with the song. You paint
effects onto a step grid and shape each step. Chaos, Evolve and Feedback take it further from there.

## Effects

| Effect    | X               | Y                      | What it does |
|-----------|-----------------|------------------------|--------------|
| Stutter   | Division        | Pitch ramp             | Loops the start of the step. At high divisions the loop becomes a tone. |
| Reverse   | Speed           | Chunks                 | Plays what just happened backwards. |
| Tape      | Time            | Stop / spin up         | Slows to a halt, or spins up from standstill. |
| Shuffle   | Reach           | Slices                 | Jumps to slices from up to 16 steps ago. More slices also means stranger playback speeds. |
| Grains    | Density         | Spray                  | Granular cloud. Spray widens position, pitch and pan together. |
| Freeze    | Shift           | Thin out               | Sustains one spectral frame. Thinning it gives starved-codec tones. |
| Crush     | Rate            | Bits                   | Sample rate and bit depth reduction. |
| Buffer FM | Freq            | Depth                  | Wobbles the playback head at audio rate, for metallic and vocal basses. |
| Resonate  | Note            | Ring                   | Tuned comb filter. Turns drums into plucked metal. |
| Databend  | Damage          | Block rate             | Flips, shifts and swaps bits of the audio data, with CD-style skips and dropouts. |
| Gate      | Open            | Pulses                 | Rhythmic silence. |
| Hold      |                 |                        | Keeps the previous step's effect running instead of restarting it. |

## Using it

- **Paint:** click an effect, then click or drag along the top row. Click again or right-click to clear.
- **Shape:** drag in the X, Y and Chance lanes. Double-click resets a step. The line under the grid shows real values.
- **Chaos** swaps steps for random effects. **Evolve** decides whether the dice change on each loop.
- **Seed** makes it repeatable: the same seed at the same song position gives the same result, so a
  bounce matches what you heard.
- **Feedback** records the glitched output back into the buffer, so later steps glitch the glitches.
- **Smooth** at 0 ms leaves every click in.

### Playing effects from MIDI in Ableton Live

1. Put Skitter on an audio or instrument track.
2. Add a MIDI track. Set *MIDI To* to the Skitter track, and the box below it to *Skitter*.
3. Play C1 (Stutter) up to A#1 (Gate). Notes override the grid while held. Velocity sets X and the
   MIDI Y knob sets Y.

### Automation in Ableton Live

Skitter has more than 64 parameters, so Live shows none of them on the device at first. Click *Configure* on the
device and move a control in Skitter's window to add it.

## Building

Needs Visual Studio 2022 Build Tools with the C++ workload, CMake 3.22 or later, and git. The first configure downloads JUCE.

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The plugin is written to `build/Skitter_artefacts/Release/VST3/Skitter.vst3`. Copy that folder into
your DAW's VST3 folder (the Windows default is `C:\Program Files\Common Files\VST3`), then rescan plugins.

To check the built plugin the way a host sees it, and render every preset over a synthesised break:

```powershell
.\build\skitter_hostcheck_artefacts\Release\skitter_hostcheck.exe .\build\Skitter_artefacts\Release\VST3\Skitter.vst3 renders
```

## Layout

- `src/dsp`: the engine. Plain C++ with no JUCE. `GlitchEngine` sequences, `GlitchVoice` makes the sound.
- `src/dsp/FxMapping.h`: what X and Y mean for each effect, shared by the engine and the display.
- `src/plugin`: parameters, presets and the editor.
- `tests`: engine tests.
- `tools/HostCheck.cpp`: the host check above.

## Licence note

Skitter uses JUCE 8, which is available under the AGPLv3 or the commercial
[JUCE 8 licence](https://juce.com/legal/juce-8-licence/). Music made with Skitter is not affected.
To distribute the plugin itself, either publish its source under the AGPLv3 or
use a JUCE licence tier that fits your revenue.
