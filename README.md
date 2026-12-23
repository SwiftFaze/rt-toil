# RT-TOIL

A glitch machine for making samples. Feed it a small idea, keep hitting **Random**, record
the chaos, and drag the good parts back into Live. It also works on a master: automate
**Mix**.

VST3 audio effect for Windows, macOS and Linux, built with JUCE.

**[Download the latest build](https://github.com/SwiftFaze/rt-toil/releases/latest)**: unzip
the one for your system into your VST3 folder.

## Using it

**Sound in.** Put it on a track and it works on what Live plays. Or drop a WAV anywhere on
the window, or press **Capture** to record what's coming in and use that.

**Random.** The red strip down the left, or the `R` key. Every sound has a catalogue
number, such as `RT 0427`. Left and right arrows go back and forward, `F` keeps a
favourite, and the circular arrow resets to the starting sound (Back undoes it). Random
always gives a new sound, and builds the chain too, two to five blocks, the same kind more
than once now and then. **Reroll** (`E`) keeps the blocks and their order and rolls only
their settings; **Reorder** (`O`) keeps the blocks and their settings and shuffles their
order. Each block has its own dice, a reset that puts its knobs back as on a new one, a
duplicate that puts a copy (knobs, switches and movement) straight after it, and a lock
that keeps Random away: a locked block stays as it is, in its place, and Random builds a
new chain around it. A locked LFO or envelope stays in its place the same way. The lock in
the RANDOM frame keeps the whole chain and rolls only the settings.

**Bypass.** Switched off or bypassed in the host, the window says BYPASSED, and switching
back on carries on with the same sound.

**Blocks.** A new instance starts empty: no blocks and no LFOs, so the sound passes
through untouched until you add some or press Random. When there are no LFOs yet, Random
brings an LFO and an envelope with it. A chain holds up to eight, run left
to right. **+** at the end adds one, any kind,
as often as you like, the small **+** between two blocks adds one there, and **×** takes
one out. Click a title to switch a block on or off,
drag it to move it along the chain, and **–** folds it down to a narrow strip (it still
plays; the arrows open it out again). When the chain is wider than the window, the rack
scrolls. Everything else stays on the same page.

| Block | What it does |
|---|---|
| Cuts | Stutters, jumps, reverses, pitches and mutes slices. Length sets how long they are. Sync puts them on the beat |
| Databend | Damages audio as if it were data: bits, codec, skips, tearing |
| Grains | Breaks it into a cloud of short snippets |
| Spectral | Freezes, smears and shifts the spectrum |
| Resonator | Rings it through a string, a drum or a metal plate. Dry/Wet blends it with what went in |
| Gain | Volume, from silent up to unity (0 dB), and Mute. Put an LFO or envelope on Volume for gating and tremolo |
| Distortion | Drive into one of eleven shapes: Hard clip, Soft, Fold, JFET, Bright, Ease, Crush, Acid, Sines, Stairs, Ripple. Character changes the shape, Feedback and Bias make it uneven, Tone tilts it dark or bright, Punch brings the hits up or down. Always ends in a soft clip |
| Delay | Up to five taps with Spread between them, Feedback, Diffusion for a wash, Wobble for drift, Tone. Sync puts the time in notes, Ping-pong bounces it, Repitch bends the pitch when the time moves instead of crossfading |
| Tape | Slows down to a quarter speed and catches up every Length (a beat to four bars). Off is tape, lower in pitch; Stretch keeps the pitch. Ramp eases into it like a tape stop |
| Feedback | Sends what comes out of the chain, or any block (pick it on its jack), back in after Time, through Tone and Drive. Sync puts Time in notes |
| Roll | Now and then a beat becomes a roll: its first slice repeats, faster and faster (Curve right) or slower, climbing or falling by Pitch each hit. Reverse plays the repeats backwards |
| Partials | Keeps only the loudest partials (Count, one to eighty), Flicker drops some at random, Noise scrambles their phase, Hold keeps the same ones for a while |
| Dive | Every hit (or every beat, with On beat) bends the pitch down or up by Depth over Time, then snaps back |
| Stereo | On every step, one of: swap sides, hard left or right, mono, one side flipped (Flip sets how often), one side late (Haas) |
| Euclid | A euclidean rhythm of Hits in Steps, at Rate, gates the sound, with a filter that jumps each step. Invert lets the gaps through instead |
| Rewind | Now and then the record is grabbed and spun back by Length, at Spin times the speed, then drops back in |
| Shifter | A frequency shifter in a feedback loop, so the sound climbs or falls forever. Spread shifts the sides apart |
| OTT | Squashes it, bringing quiet and loud closer. Random puts it last |
| Boost | Up to +24 dB, to drive whatever comes next |
| Switch | Flips between two sounds: its own input and a second one (the dry input unless patched). Rate sets the steps, Chance how often it flips, Fade how hard the edge is. On hits flips on hits instead of on the beat. Each bar starts on the first sound |
| Mix | Blends two sounds, its input and a second one, by Balance |

Every pitch lands on 0, 3, 5, 7 or 12 semitones, or the same above the octave, up to two
octaves either way.

**Patch cables.** Every block has an IN jack on its left and an OUT jack on its right. By
default each block takes its sound from the one before. Drag from any OUT to a later IN to
patch it from there, or from the dry **IN** at the start. Pull a cable's IN end off, or
double-click a cable, to unplug it. Switch and Mix have a second jack, **IN 2**, for their
other sound (the dry input until patched). Every block whose sound nothing else takes runs
on to **OUT**, where they are mixed, so a chain can split into branches. Feedback has a
**RTN** jack for what it sends back, drawn dashed.

**Watching it.** The wave at the top shows what comes out, coloured by the block changing it
most, with a thin lane for each place in the chain and a tick with the number wherever a new
sound began. The coloured square on each block's title is its colour.

**Modulation.** The MODULATION strip under the rack holds up to eight LFOs and envelopes:
**+** adds one, **×** takes it out. Drag a tile onto any knob to have it moved; a cyan
cable runs from the tile to a plug beside the knob, along the same way round as the audio
cables. Drag the plug up or down for depth (Shift for fine), double-click it to remove. A
knob's right-click menu does the same, with **New LFO** and **New envelope** at its foot.
Hover a tile to light up its cables. Click a tile to edit it on the right: shape (sine,
triangle, saws, square, sample & hold, smooth random), Rate, Smooth, Phase and Sync for an
LFO; Attack, Release and Threshold for an envelope, which stays at zero below the
threshold. An envelope follows the input, or any block: drag the socket under its tile onto
the block, and a cable runs back from that block's OUT. Mix, Transients, Morph Time and
the settings of an LFO or envelope have a chip under the knob instead of a cable, so one
LFO can move another's rate. Click a tile's title to switch it off, which leaves its knobs
where they are set. Duplicate, in the settings' title, adds a copy of its settings. Random rolls the LFOs too, unless they're locked, but leaves them
switched on or off as you set them, and each has its own dice.

**Settings.** The gear in the head opens them, over the rack; × or Esc closes them. They
are saved for every instance. **Random**: how many blocks it builds and how many LFOs and
envelopes it brings (each a range), how many knobs it moves, and whether it picks the
morph and the morph time too. **Blocks Random can use**: switch a kind off and Random
never brings it (you can still add it with +). **Takes**: where they're saved. The same
RT number with the same settings always gives the same sound.

**Morph.** How one sound becomes the next: Cut is instant, Fade overlaps, Slide glides the
knobs, Shred flips between the two faster and faster, Melt blends the spectrum. **Time**,
in the same frame, sets how long it takes; it is read as each new sound starts.

**Transients** lets the original attacks through.

**Takes.** **Rec** records what comes out for as long as you like. Click the waveform to
play it, scroll to zoom, drag to select a piece. Drag the whole take or the piece onto a
track. Takes are 24-bit WAVs in `R:\MUSIC\SAMPLES\RT-TOIL`, or `Documents\RT-TOIL` when
that drive isn't there. The folder button changes it.

**Automating in Live.** Mix, Random, Morph, Morph time, Transients and Output are
parameters. Projects saved when OTT was a fixed stage, with it switched on, open with an
OTT block at the end of the chain, set as it was. The blocks' knobs aren't, since the chain can be anything; they are
saved with the project.

**Automating Random.** Draw on the Random parameter, or send the plugin MIDI notes. Those
rolls depend on the place in the song, so every bounce comes out the same. They play on top
of your own settings until playback starts again. Touch a knob to keep one.

## Building

Needs Visual Studio 2022 Build Tools with C++, and CMake 3.22 or later. JUCE is downloaded
on the first run.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --parallel 4
```

The plugin ends up in `build/src/plugin/RtToil_artefacts/Release/VST3`. To check it the way
a DAW would load it, and to get demo audio and screenshots:

```
build/src/plugin/toil_hostcheck_artefacts/Release/toil_hostcheck <path to RT-TOIL.vst3> renders
```

Every merge to `main` builds and tests the plugin on Windows, macOS and Linux and publishes
the three zips as a GitHub release (`.github/workflows/build.yml`). Pull requests run the
same build without publishing. Merges that only touch Markdown files are skipped.

## Design

`DESIGN.md` holds the look: colours, type, layout, the block grid, button sizes, cables,
and the rules for using them. `docs/redesign.md` records why the page is laid out as it is.

## Where things are

- `src/dsp`: the sound. Plain C++ with no JUCE, so it can be tested on its own.
  `Roll.cpp` holds the recipes Random starts from.
- `src/plugin`: parameters, recording, samples and the window.
- `tests`: engine tests. `tools`: the host check.

## Licences

JUCE is used under the AGPLv3. Sharing the plugin with others means following that licence
or buying a JUCE one. Archivo and Martian Mono are under the SIL Open Font License, see
`assets/fonts`.
