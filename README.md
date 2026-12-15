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
favourite, and the circular arrow resets to the starting sound (Back undoes it). **Range** sets how far it goes: full gives a new sound, low gives variations on
this one. Each block has its own dice, and a lock that keeps Random away.

**Blocks.** Click a title to switch a block on or off, drag it to change the order.

| Block | What it does |
|---|---|
| Cuts | Stutters, jumps, reverses, pitches and mutes slices. Length sets how long they are. Sync puts them on the beat |
| Databend | Damages audio as if it were data: bits, codec, skips, tearing |
| Grains | Breaks it into a cloud of short snippets |
| Spectral | Freezes, smears and shifts the spectrum |
| Metal | Rings it through a string, a drum or a metal plate. Dry/Wet blends it with what went in |
| OTT | Squashes the result. Always last. Click its title to switch it off and on; Amount stays where it is |

Every pitch lands on 0, 3, 5, 7 or 12 semitones, or the same above the octave, up to two
octaves either way.

**Watching it.** The wave at the top shows what comes out, coloured by the block changing it
most, with a thin lane for each block and a tick with the number wherever a new sound began.
The coloured square on each block's title is its colour.

**Movement.** Click the plus under a knob to have it moved by one of four LFOs, or by the
Envelope, which follows the loudness. Drag up or down on it for how far. Mix and Morph time
have one too; Morph time is read as each new sound starts. **LFOs** at the top (or `L`)
swaps the blocks for the LFOs. Click an LFO's title to switch it off, which leaves its knobs
where they are set. Pick a shape by clicking it (sine, triangle, saws, square, sample & hold,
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

## Where things are

- `src/dsp`: the sound. Plain C++ with no JUCE, so it can be tested on its own.
  `Roll.cpp` holds the recipes Random starts from.
- `src/plugin`: parameters, recording, samples and the window.
- `tests`: engine tests. `tools`: the host check.

## Licences

JUCE is used under the AGPLv3. Sharing the plugin with others means following that licence
or buying a JUCE one. Archivo and Martian Mono are under the SIL Open Font License, see
`assets/fonts`.
