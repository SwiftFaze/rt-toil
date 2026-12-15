# RT-TOIL to-do

Everything asked for so far, in the order it will be built. Updated 2026-12-15.

## 1. Modular chain (next)

- [ ] Up to 8 modules in a row. Five fit across and the row scrolls past that.
- [ ] **+** at the end adds any module, the same one as often as you like. **×** removes one.
      Drag to reorder.
- [ ] Random builds the chain too: 2 to 5 modules, repeats allowed. A chain lock keeps your
      modules and rolls only their settings. Each module keeps its own dice and lock.
- [ ] Only the global controls stay automatable in Live: Mix, Random, Range, Morph, Time,
      Keep hits, OTT and Output. Module knobs are saved with the project.
- [ ] **Add LFOs the same way:** **+** adds an LFO or Envelope (up to 8), **×** removes one.
      Knobs a removed LFO was moving go back to still. Random rolls only the ones there.

## 2. New modules

- [ ] **VCA.** Volume knob down to silent, plus a Mute switch. Put an LFO or Envelope on it for
      gating and tremolo.
- [ ] **Distortion**, along the lines of AS Damage (`C:\Users\Rob\Downloads\AS_Damage_1_1.pdf`):
    - Mode: Hard clip, Soft, Fold, JFET, Bright, Ease, Crush, about six waveshaper tables, and
      User (Period, Depth, Damp, Lin).
    - Knobs: Drive, Character, Feedback, Bias, Tone (dark to bright), Punch (transients).
    - A soft clipper and DC filter always on inside it.
- [ ] **Delay**, along the lines of AS D-Delay (`C:\Users\Rob\Downloads\AS D-Delay User Guide.pdf`),
      for tonal stretches:
    - Knobs: Time (ms or synced), Feedback, Taps 1–5, Spread (even or random), Diffusion
      (reverb-like), Wobble (moved by the LFOs, plus jitter), Tone (band-pass).
    - Switches: Sync, Ping-pong, Repitch. Repitch on bends pitch when the time changes; off
      crossfades, which sounds granular.
- [ ] **Slow**, for the stretched, dark slowed-down feel:
    - A Tape/Stretch switch: Tape is slower and lower in pitch, Stretch is slower at the same
      pitch and grainy.
    - Speed from 1× down to ¼×. It catches up every Length (1 beat to 4 bars) to stay in time.
    - A Ramp knob for tape-stop dips.

## 3. Later

- [ ] **Feedback module:** sends the output back into the chain.
- [ ] **Patch cables between blocks:** route any block's output to any other, instead of one
      fixed row.

## 4. Waiting on Rob

- [ ] Try it in Live and say which sounds are weak (RT numbers, or star them).
- [ ] Check whether dragging takes into Live works, and clips from Live into the window.

## Done

- [x] OTT's switch no longer moves its Amount. It's a parameter of its own, "OTT On".
- [x] Reset button (circular arrow) back to the starting sound. Back undoes it.
- [x] Dry/Wet on Metal.
- [x] LFO page: OTT, Range, Morph, Time and Keep hits hidden. Shapes called Sample & hold and
      Smooth random. Each LFO lists the knobs it moves. Each LFO and the Envelope switch on
      and off from their title; Random leaves the switch alone.
- [x] Level became the Envelope, with a Gate: below it the envelope falls to zero.
- [x] LFOs and the Envelope can move Mix and Morph time.

- [x] LFO page: four LFOs (shape, Rate, Smooth, Phase, Sync) plus Level, rolled by Random,
      each with its own dice and lock.
- [x] Cuts Speed became Length (left short, right long). Databend Block flipped to match.
      Old saves are converted.
- [x] The top wave shows what comes out, coloured by the block changing it, with a lane per
      block and a tick at each new sound.
- [x] Moving a block follows the mouse.
- [x] Thin out removed.
- [x] OTT lifts the sub far less.
- [x] Pitches snap to 0, 3, 5, 7 and 12 semitones, out to ±24, with no decimals.
- [x] The dark/light chevrons crawl on hover.
- [x] OTT's title is an on/off switch that updates straight away.
- [x] Databend's codec no longer replays old audio when switched to.
- [x] Code on GitHub: https://github.com/SwiftFaze/rt-toil (`feat/rt-toil`).
