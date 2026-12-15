# RT-TOIL to-do

Everything asked for so far, in the order it will be built. Updated 2026-12-15.

## 1. Later (next)

- [ ] Final design pass (/impeccable) over the cable band and the eleven new blocks; check
      the IN label beside the first jack, and screenshots of every new block.
- [ ] Tune Random so more rolls with the new blocks are worth hearing (386 of 400, was 397).

## 2. Waiting on Rob

- [ ] Try it in Live and say which sounds are weak (RT numbers, or star them).
- [ ] Check whether dragging takes into Live works, and clips from Live into the window.
- [ ] Try the new blocks, especially Delay on tonal stretches and Slow, and say what's off.
- [ ] Distortion has no User mode with its own Period, Depth, Damp and Lin knobs. Ripple
      stands in for it, with Character as its shape. Say if the four knobs are wanted.

## Done

- [x] Patch cables: each block takes its sound from the block before, the dry input or any
      earlier block (click its jack, or drag jack to jack). Unused outputs mix at OUT.
- [x] Feedback block, which sends the end of the chain, or any block, back in.
- [x] Ten new blocks: Roll, Laser, Mouth, Sieve, Dive, Split, Code, Rewind, Spiral, Ring.
- [x] Every knob can be moved: also Range, Keep hits, OTT, and each LFO's and envelope's own
      settings by another source.
- [x] A new instance starts empty: no blocks, no LFOs. Reset empties it too.
- [x] UI and wording pass: DESIGN.md written; "block" everywhere; menus with headers (the
      Add menu grouped by Time, Damage, Texture and Level); the takes folder menu shows the
      folder and offers Open in Explorer and Change folder; tooltips say what a click will do
      now; empty pages say how to fill them; New LFO and New envelope from under any knob.

- [x] The chain: up to 8 blocks, any kind, repeats allowed, added with **+**, taken out with
      **×**, dragged to reorder, scrolling past five. Random builds chains of 2 to 5, with a
      chain lock. Changing the chain while playing restarts it behind a short crossfade.
- [x] Up to 8 LFOs and envelopes, added with **+** and taken out with **×**.
- [x] Only the global controls are parameters in Live. Block knobs are saved with the
      project. Older projects and favourites load as the five blocks, in their order.
- [x] New blocks: VCA, Distortion, Delay and Slow.
- [x] The output leveller holds still in gaps and after hits, so echoes and slowed tails
      ring on.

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
- [x] Code on GitHub: https://github.com/SwiftFaze/rt-toil (`main`).
