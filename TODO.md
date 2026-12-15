# RT-TOIL to-do

Everything asked for so far, as of 2026-12-15.

## Done in this round, to try in Live

- [x] **LFO page.** `LFOs` at the top, or `L`. Four LFOs plus Level. Each LFO has a shape
      (sine, triangle, saw up, saw down, square, random steps, drift), Rate, Smooth and
      Phase, with Sync to the beat. Level has Attack and Release. Random rolls them too,
      and each has its own dice and lock. The chip under a knob picks LFO 1–4 or Level.
- [x] **Cuts Speed was backwards.** Now called Length: left is short, right is long.
      Databend Block flipped the same way. Old saves load as they sounded.
- [x] **See the effects in the wave at the top.** It shows what comes out, coloured by the
      block changing it most. It has a thin lane per block and a tick with the RT number
      at each new sound. Each block's title square is its colour.
- [x] **Moving a block was far too sensitive.** It now follows the mouse.
- [x] **Remove Thin out** from Spectral.
- [x] **OTT too bass-heavy.** The lowest band gets much less boost.
- [x] **Pitches only on 0, 3, 5, 7, 12**, and the same above the octave out to ±24. No
      decimals in the readouts. Covers Cuts Pitch, Grains Pitch, Spectral Shift and the
      grain spray intervals.
- [x] **Dark/light chevrons** crawl smoothly on hover instead of flipping.
- [x] **OTT on/off switch** works when clicked, and updates as soon as Amount hits 0.
- [x] Found while testing: Databend's codec could replay old audio when switching to it.

## Next: needs a few design answers first

- [ ] **Modular chain.** Add the modules you want, including several of the same kind.
      To decide: the most modules at once, how Live automates their knobs, how Random
      picks modules, and the layout.
- [ ] **Distortion module.** A hard clipper up to trashy, along the lines of AS Damage:
      - Algorithmic engine: several modes (smooth, JFET-style, power/exponential curves,
        foldover, quantiser) with Drive, Character, Feedback and Bias.
      - Waveshaper engine: preset shapes and a user shape built from function parameters.
      - Guide: `C:\Users\Rob\Downloads\AS_Damage_1_1.pdf`
- [ ] **Multi-tap delay module**, for tonal stretches, along the lines of AS D-Delay:
      - Taps, each with its own delay time.
      - Deviation: ways of spreading the tap times.
      - Modulation: an LFO and jitter on the tap times.
      - Diffusion: a feedback delay network, for reverb-like smearing.
      - Ping-pong.
      - Ranges from filter and flanger through chorus and resonator to reverb and
        granular.
      - Guide: `C:\Users\Rob\Downloads\AS D-Delay User Guide.pdf`
- [ ] **Slow down.** Drop the tempo, tape-style, for that stretched, dark feel.

## Still open from before

- [ ] Try RT-TOIL in Live and say which sounds are weak (RT numbers, or star them).
- [ ] Check whether dragging takes into Live works, and clips from Live into the window.
- [ ] Commit the new version on `feat/rt-toil`. Only the old Skitter backup is committed
      so far.
