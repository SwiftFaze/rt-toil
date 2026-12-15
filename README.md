# RT-TOIL

A glitch machine for making samples. Feed it a small idea, keep hitting **Random**, record
the chaos, and drag the good parts back into Live. It also works on a master: automate
**Mix**.

VST3 audio effect for Windows, built with JUCE.

## Using it

**Sound in.** Put it on a track and it works on what Live plays. Or drop a WAV anywhere on
the window, or press **Capture** to record what's coming in and use that.

**Random.** The red strip down the left, or the `R` key. Every sound has a catalogue
number, such as `RT 0427`. Left and right arrows go back and forward, `F` keeps a
favourite, and the circular arrow resets to the starting sound (Back undoes it). **Range**
sets how far it goes: full gives a new sound, low gives variations on this one. Random
builds the chain too, two to five blocks, the same kind more than once now and then. Each
block has its own dice, and a lock that keeps Random away; a locked block keeps the chain as
it is. The lock under **+** keeps the chain and rolls only the settings.

**Blocks.** A new instance starts empty: no blocks and no LFOs, so the sound passes
through untouched until you add some or press Random. A chain holds up to eight, run left
to right. **+** at the end adds one, any kind,
as often as you like, and **×** takes one out. Click a title to switch a block on or off,
drag it to move it along the chain. Past five, the row scrolls.

| Block | What it does |
|---|---|
| Cuts | Stutters, jumps, reverses, pitches and mutes slices. Length sets how long they are. Sync puts them on the beat |
| Databend | Damages audio as if it were data: bits, codec, skips, tearing |
| Grains | Breaks it into a cloud of short snippets |
| Spectral | Freezes, smears and shifts the spectrum |
| Metal | Rings it through a string, a drum or a metal plate. Dry/Wet blends it with what went in |
| VCA | Volume, down to silent, and Mute. Put an LFO or envelope on Volume for gating and tremolo |
| Distortion | Drive into one of eleven shapes: Hard clip, Soft, Fold, JFET, Bright, Ease, Crush, Acid, Sines, Stairs, Ripple. Character changes the shape, Feedback and Bias make it uneven, Tone tilts it dark or bright, Punch brings the hits up or down. Always ends in a soft clip |
| Delay | Up to five taps with Spread between them, Feedback, Diffusion for a wash, Wobble for drift, Tone. Sync puts the time in notes, Ping-pong bounces it, Repitch bends the pitch when the time moves instead of crossfading |
| Slow | Slows down to a quarter speed and catches up every Length (a beat to four bars). Off is tape, lower in pitch; Stretch keeps the pitch. Ramp eases into it like a tape stop |
| OTT | Squashes the result. Always last. Click its title to switch it off and on; Amount stays where it is |

Every pitch lands on 0, 3, 5, 7 or 12 semitones, or the same above the octave, up to two
octaves either way.

**Watching it.** The wave at the top shows what comes out, coloured by the block changing it
most, with a thin lane for each place in the chain and a tick with the number wherever a new
sound began. The coloured square on each block's title is its colour.

**Movement.** Click the plus under a knob to have it moved by an LFO, or by an envelope,
which follows the loudness. **New LFO** and **New envelope** at the foot of that menu make
one on the spot. Drag up or down on it for how far. Mix and Morph time have one
too; Morph time is read as each new sound starts. **LFOs** at the top (or `L`) swaps the
blocks for the LFOs and envelopes: up to eight with **+**, and **×** takes one out,
stilling whatever it moved. Click a title to switch it off,
which leaves its knobs where they are set. Pick a shape by clicking it (sine, triangle, saws, square, sample & hold,
smooth random), and set Rate, Smooth and Phase. Sync locks the rate to the beat. The
Envelope has Attack, Release and Gate: below the gate it stays at zero. Each pane lists the
knobs it moves. Random rolls the LFOs too, unless they're locked, but leaves them switched on
or off as you set them, and each has its own dice.

**Morph.** How one sound becomes the next: Cut is instant, Fade overlaps, Slide glides the
knobs, Shred flips between the two faster and faster, Melt blends the spectrum.

**Keep hits** lets the original attacks through.

**Takes.** **Rec** records what comes out for as long as you like. Click the waveform to
play it, scroll to zoom, drag to select a piece. Drag the whole take or the piece onto a
track. Takes are 24-bit WAVs in `R:\MUSIC\SAMPLES\RT-TOIL`, or `Documents\RT-TOIL` when
that drive isn't there. The folder button changes it.

**Automating in Live.** Mix, Random, Range, Morph, Morph time, Keep hits, OTT, OTT On and
Output are parameters. The blocks' knobs aren't, since the chain can be anything; they are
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
ctest --test-dir build -C Release
```

The plugin ends up in `build/src/plugin/RtToil_artefacts/Release/VST3`. To check it the way
a DAW would load it, and to get demo audio and screenshots:

```
build/src/plugin/toil_hostcheck_artefacts/Release/toil_hostcheck <path to RT-TOIL.vst3> renders
```

## Design

`DESIGN.md` holds the look: colours, type, layout and the rules for using them.

## Where things are

- `src/dsp`: the sound. Plain C++ with no JUCE, so it can be tested on its own.
  `Roll.cpp` holds the recipes Random starts from.
- `src/plugin`: parameters, recording, samples and the window.
- `tests`: engine tests. `tools`: the host check.

## Licences

JUCE is used under the AGPLv3. Sharing the plugin with others means following that licence
or buying a JUCE one. Archivo and Martian Mono are under the SIL Open Font License, see
`assets/fonts`.
