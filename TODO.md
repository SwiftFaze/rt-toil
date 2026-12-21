# RT-TOIL to-do

Everything asked for so far, in the order it will be built. Updated 2026-12-18.

## 1. Next

From Rob's first go with the redesign (2026-12-19):

- [x] A **+** between blocks, to add one at that place in the chain, not only at the end.
- [x] Drag to reorder: a block should move once the mouse is past the middle of its
      neighbour, not all the way past it. Dragging Delay past OTT now means taking the
      mouse beyond OTT's far edge; with a wide block that feels broken.
- [x] Duplicate: a button that copies a block (knobs, switches, its modulation) next to
      itself, and one that copies an LFO or envelope.

From Rob's second go (2026-12-21):

- [x] Lock tooltips say what they do: "Lock blocks from Random", "Lock Delay from Random".
- [x] Random always brought two LFOs or envelopes. It now rolls how many, one to four.
- [x] The Modulation, Output, Morph and Random frames have a title bar, like the blocks.
- [x] A settings page (gear in the head): takes folder, how many blocks and LFOs Random
      builds, how much it moves, whether it picks the morph and its time, and which block
      kinds it may use. Saved for every instance.
- [x] Scrolling the rack, the modulation cables going up the side no longer run over the
      blocks.
- [x] Bug: switching the plugin off in Live and on again reset the sound. It now carries on.
- [x] BYPASSED over the window while the host has it switched off.
- [x] A locked block stays in its place and Random builds a new chain around it, instead
      of keeping the whole chain.

## 2. Waiting on Rob

- [ ] Try it in Live and say which sounds are weak (RT numbers, or star them).
- [ ] Check whether dragging takes into Live works, and clips from Live into the window.
- [ ] Try the new blocks, especially Delay on tonal stretches and Slow, and say what's off.
- [ ] Distortion has no User mode with its own Period, Depth, Damp and Lin knobs. Ripple
      stands in for it, with Character as its shape. Say if the four knobs are wanted.
- [ ] Listen to Metal against the first build. Its DSP hasn't changed since then; what had
      is Random rolling its Dry/Wet as low as 55 %. Now it rolls 85 to 100 %. Say if it's
      still off.

## 3. Redesign (`feat/redesign`, brief in docs/redesign.md)

Done: one page at 1280×800, IN/OUT jacks per block, block grid and button sizes, frames
that group what belongs together, Reroll and Reorder, envelope input, modulation cables
on the audio cables' path into plugs beside the knobs, even RANDOM/MORPH/OUTPUT frames.

Left to build:

- [x] Chunk 6, wording. Blocks renamed (Euclid, Shifter, Partials, Resonator, Tape, Stereo,
      Gain), unclear knobs renamed (Transients, Threshold, Size, Mode, Count, Sens, Flip,
      Rate), help sentences and empty-page notes gone, tooltips cut to a few words, Add menu
      names only. Saved ids unchanged, so old projects load.
- [x] Chunk 6, docs. DESIGN.md rewritten for the one page; README updated.
- [ ] Mix, Transients, Morph time and the LFO settings still show the source name under the
      knob instead of a cable. Decide whether cables reach them too.

Waiting on Rob:

- [x] Tried in Live: "pretty good". Merged into main and installed (2026-12-19).

## Done

- [x] Metal: Random rolls its Dry/Wet 85 to 100 % again, not from 55 %.
- [x] Mouth, Laser and Ring taken out. Old saves load without them, every other cable kept.
- [x] VCA tops out at unity (0 dB); old saves keep their level. Boost block for up to +24 dB.
- [x] A reset button on each block puts its knobs, switches and movement back.
- [x] Blocks fold down to a 40px strip with **–**, and open out again.
- [x] OTT is a block: in the + menu, anywhere in the chain, removable, picked by Random and
      put last. Old projects with OTT on get an OTT block at the end, moved as it was.
- [x] LFOs and envelopes: the Moves list is a `→3` tag in the title that opens it as a menu,
      and isn't there when nothing is moved.
- [x] Range is gone; Random always makes a new sound. Reroll (`E`) keeps the blocks and order
      with new settings, Reorder (`O`) keeps the blocks and settings in a new order.
- [x] Switch block (flips between its input and a second one on beats or hits) and Mix
      block (blends two by Balance). Both have a second jack on the cable band.
- [x] Delay's wobble restarts each bar, so automated rolls bounce the same every time.

- [x] Cables stay on while a block is dragged, showing where they'll run once it lands.
- [x] Design pass on the cables and new blocks: jacks clear of the IN label, cables to
      OUT at full colour, dial labels never touch. DESIGN.md and README cover them.
- [x] Random tuned for the new blocks: 392 of 400 rolls worth hearing first time.
- [x] Random on a patch with no LFOs brings an LFO and an envelope, so the roll moves.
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
