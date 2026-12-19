# Product

<!-- impeccable:product-schema 1 -->

## Platform

native desktop: a VST3 audio effect for Windows, built with JUCE 8 (C++17). The UI is drawn
in JUCE components on a fixed canvas the host window scales; it is not a web surface.

## Users

Rob, a producer making glitch music in Ableton Live 12, and producers like him. They know
the vocabulary of synths and effects (LFO, envelope, dry/wet, sync, ring mod, formant,
euclidean, transient, threshold) and don't need it explained. They use it in two
situations: on a track, rolling Random over a small idea and recording the takes they like
to drag back into Live as samples; and on a master, where Mix gets automated.

## Product Purpose

A glitch machine built around one big Random button. Each press rolls a new sound: a chain
of effect blocks with their settings, plus LFOs and envelopes moving them. You keep
hitting Random, record what comes out, and keep the good parts. Success is finding usable
samples fast, then being able to see and change why a sound happens without hunting.

## Positioning

Random comes first, and the patch stays legible: every roll is a real modular patch (up to
eight blocks of twenty kinds, patch cables, up to eight LFOs and envelopes) you can read
and edit by hand, with a catalogue number per sound (`RT 0427`), takes recorded in the
plugin and dragged straight onto a track.

## Operating Context

Inside Ableton Live on Windows, at a desk, often for long sessions, in a dark room or not
(dark and light themes). Mouse first, with keyboard shortcuts (R Random, arrows back and
forward, F favourite). Takes are 24-bit WAVs in `R:\MUSIC\SAMPLES\RT-TOIL`. Installed VST3s
live in `R:\MUSIC\PLUGINS\vst3`; Live must be closed or the plugin unloaded to replace it.

## Capabilities and Constraints

- Chain of up to 8 blocks, any kind, repeats allowed, reorderable. Twenty kinds (see
  README). Each block has 1 to 8 knobs and up to 3 switches. OTT is always last.
- Patch cables: each block takes its sound from the previous block, the dry input or any
  earlier block. Unused outputs mix at OUT. Feedback blocks have a return from any block.
- Up to 8 modulation sources (LFO or envelope). Any knob, including global ones and the
  sources' own settings, can be moved by one source with an amount.
- Random rolls chain and settings; per-block dice and lock; a chain lock; Range sets how
  far a roll goes; Morph (Cut, Fade, Slide, Shred, Melt) and Morph time set how one sound
  becomes the next.
- Only global controls are host parameters (Mix, Random, Range, Morph, Morph time, Keep
  hits, OTT, OTT On, Output). Block knobs are saved with the project. Saved ids for blocks
  and knobs never change, so display names can.
- Fixed 1180 x 732 canvas, scaled by the host between 2/3 and 2x, aspect locked.

## Brand Commitments

The name RT-TOIL, the catalogue number format `RT 0000`, the red RANDOM obi down the left
edge with "PRESS R", and the "Obi Rack" visual world recorded in DESIGN.md (kept through
the 2026-12 redesign by Rob's choice).

## Product Principles

1. Random is the instrument; everything else explains or edits a roll.
2. One page. Nothing that shapes the sound hides behind a tab.
3. Producer vocabulary. Names, not explanations; tooltips for the rest.
4. A control's job is visible from where it sits: what it acts on is the thing it is
   grouped with.
5. Patching and modulation are direct: drag to connect, drag off to disconnect.
