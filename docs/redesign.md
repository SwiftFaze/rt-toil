# RT-TOIL redesign brief (2026-12-18)

Status: **confirmed by Rob 2026-12-18.** Being built on `feat/redesign` in six chunks.

## 1. Job and audience

A producer in Live rolls Random over a sound, hears something, and wants to see and change
*why* it sounds like that without switching pages or reading help text. Surface mode:
Operate. They know producer vocabulary, so names do the work and tooltips cover the rest.

## 2. What's wrong now (from Rob)

1. Copy explains too much: "Moves nothing yet. Choose it from the + under any knob", the
   deck hint, empty-state sentences, descriptions in the Add menu.
2. Blocks and LFOs are on two pages (BLOCKS / LFOS segment).
3. Patching is fiddly. The 18px cable band has tiny jacks, you click a jack for a menu, and
   the only way to unplug is through that menu.
4. Controls float without saying what they belong to. The globals row reads RANGE · MORPH
   [5 segments] · TIME · KEEP HITS · MIX · OUTPUT, so TIME looks global but is Morph time.
   Range belongs to Random, and OTT sits in a pinned column that looks like a block but
   isn't one.
5. Block widths have no rule. VCA (1 knob + Mute) gets a full 2-column pane; the rule is
   only "more than six cells → three columns".
6. Button sizes in blocks are inconsistent. STRETCH and SYNC are content-sized, PING-PONG
   is full-cell, and dice and lock sit in a 36px foot.

## 3. Decided (question round, 2026-12-18)

| Topic | Decision |
|---|---|
| Look | **Keep the Obi Rack world**: obi, ink/bone, square corners, block colours, the three type voices. Structure, interaction and copy are rebuilt inside it. |
| Modulation | **Drag to assign.** Grab a source's handle, drop it on any knob. The knob gets a depth ring; drag the ring for the amount. Hovering a source lights every knob it moves. No modulation wires. |
| Patching | **IN/OUT jacks on every block.** Drag OUT→IN to patch. Pull a cable end off to unplug, or select a cable and press Delete. |
| Names | **Rename the unclear ones**, keep the clear ones (list in §7, for veto). |

## 4. The one page

The BLOCKS/LFOS segment goes. Everything that shapes the sound is visible at once.
Proposed canvas **1280 × 800** (was 1180 × 732). Host scaling stays 2/3 to 2x, and at 1x
it still fits next to Live on a 1080p screen.

```
┌────┬──────────────────────────────────────────────────────────────────────────────┐
│    │ RT-TOIL  RT 0427  ◀ ▶ ★ ≡ ⟲          ┌INPUT──────────────────────────────┐  │ head 56
│ P  │                                      │ LIVE│SAMPLE  ▶  CAPTURE  LOAD     │  │
│ R  │                                      └───────────────────────────────────┘  │
│ E  │ ▁▃▇▅▂▁▆█▃▁▂▅▇▃▁ output wave, block-coloured, lanes, roll ticks ▁▃▇▅▂▁▆█▃ │ wave 80
│ S  │      ╭──────────── branch cables arc in a 20px band ─────────────╮          │
│ S  │ IN ●─┤■ CUTS     ×├─●─┤■ DELAY            ×├─●─┤■ VCA ×├─● ... ●─ OUT    │ rack ~310
│    │      │ ◯len ◯stut │   │ ◯time ◯fb   ◯taps │   │ ◯vol  │                   │
│ R  │      │ ◯sil ◯jump │   │ ◯spr  ◯diff ◯wob  │   │[MUTE] │                   │
│ A  │      │ ◯pit [SYNC]│   │ ◯tone ◯d/w [SYNC] │   │       │                   │
│ N  │      │ ⚄ 🔒 ⟲ ▭   │   │ ⚄ 🔒 ⟲ ▭  [P-PONG]│   │⚄🔒⟲▭ │  [+ ADD BLOCK]    │
│ D  │ ┌MODULATION───────────────────────────────────────────────────────────────┐│
│ O  │ │[■LFO 1][■LFO 2][■LFO 3][■ENV 1][ + ]        │ LFO 1  ∿ △ ⊿ ◺ ⊓ ⌐ ~    ││ mod 120
│ M  │ │ ∿∿∿∿   ⊓⊓⊓   ~~~~   ▁▃▇   ADD              │ ◯RATE ◯SMOOTH ◯PHASE SYNC││
│    │ │  ⊕      ⊕     ⊕      ⊕                      │ ⚄ 🔒 ×                   ││
│    │ └─────────────────────────────────────────────────────────────────────────┘│
│    │ ┌RANDOM──────────┐ ┌MORPH─────────────────────────┐ ┌OUTPUT─────────────────┐│ globals 72
│ ▚▚ │ │ chain🔒 REROLL │ │ CUT│FADE│SLIDE│SHRED│MELT ◯TIME│ │◯TRANS OTT◯ ◯MIX ◯OUT ││
│ ▚▚ │ └────────────────┘ └──────────────────────────────┘ └───────────────────────┘│
│ ▚▚ │ REC  00:00  [ take wave ............................ ] ▶  DRAG TAKE  📁     │ deck 76
└────┴──────────────────────────────────────────────────────────────────────────────┘
```

Vertical budget at 800: head 56, wave 80, cable band 20, blocks 284, scrollbar 6, mod row
120, globals 72, deck 76, gaps about 86.

## 5. Grouping (fixes item 4)

**The Frame Rule (new, goes in DESIGN.md).** Nothing global floats. Every control outside a
block or a source sits in a labelled frame: a hairline box with a mono header set into its
top rule. What a control acts on is the frame it's in.

- **INPUT** (head, right): Live/Sample, play sample, Capture, Load.
- **RANDOM**: REROLL and the chain lock (Range is gone, see §10).
- **MORPH**: the five modes and Time. TIME can't be read as global any more.
- **OUTPUT**: Transients (was Keep hits), Mix, Output. OTT becomes a block (§10.6), which
  settles the TODO item "OTT isn't in the block list but is always on screen".
- **MODULATION**: the source strip and the editor for the selected source.

## 6. Blocks

### Layout rules (new DESIGN.md section)

- **Cell:** 100 × 76. One dial (36px) with its label under it and its mod chip under
  that. Every knob is one cell. All of a block's switches share one cell, stacked.
- **Columns** = ceil(cells ÷ 3). Rows: at most 3. So 1–3 cells → 1 column, 4–6 → 2,
  7–9 → 3. A block never has an empty column.
- **Width** = 8 + columns × 100 + 8 → 116 / 216 / 316. **Height** is the same for every
  block: title 24 + 3 rows × 76 + foot 24 + 8 = 284, so the rack is one clean row.
- **Order in the grid:** knobs in their defined order, filling down columns; Dry/Wet always
  in the last knob cell; the switch cell last.
- **Minimised:** a 28px strip with the name set vertically, the marker and both jacks. The
  cables stay connected.

What this gives today's blocks (knobs + switch cell):

| Columns | Blocks |
|---|---|
| 1 | VCA (2), Spectral (3) |
| 2 | Databend (4), Slow (5), Feedback (5), Grains (5), Metal (5), Sieve (5), Split (5), Rewind (5), Spiral (5), Cuts (6), Laser (6), Dive (6), Ring (6) |
| 3 | Roll (7), Code (7), Distortion (8), Delay (9) |

### Chrome and button sizes (fixes item 6)

- **Title bar 24px:** power square (the block-colour marker: filled is on, hollow is
  off; 10px drawn, 20px hit), the name (also the drag handle), and **×** (20px).
  Clicking the name no longer toggles the block, because that was a hidden action.
- **Foot 24px:** four 20 × 20 icon buttons, 2px apart: dice, lock, **reset** (new, from
  the TODO), **minimise** (new, from the TODO). This fits a 1-column block.
- **Switches:** always the full cell width minus 8 (92px), 22px tall, 4px apart, at most
  3 per cell, label in mono 10pt. Never sized to their text.
- **Head and deck buttons:** 28px (was 32). Segments 28px in the head and frames.
- **Jacks:** 12px drawn, 24px hit.

## 7. Patching (fixes item 3)

- Every block has an **IN jack on its left edge** and an **OUT jack on its right edge**,
  level with the title bar. The rack starts with an **IN** node (dry input) and ends with
  an **OUT** node (the mix). The 20px gap between blocks holds the default link, a short
  straight hairline from each OUT to the next IN.
- **Connect:** drag from any OUT to any later IN, or from an IN back to an earlier OUT.
  While dragging, valid jacks turn cyan and the cable follows the mouse.
- **Disconnect:** grab a cable by its IN end and drop it anywhere that isn't a jack. An IN
  always has exactly one source, so a pulled cable snaps back to the block before; that's
  the only "empty" state. Or click a cable (it thickens and its ends highlight) and press
  Delete. Double-click does the same.
- **Fan-out:** an OUT can feed any number of INs. OUTs that feed nothing run to OUT, drawn
  in their block colour.
- **Feedback** gets a third jack, **RTN**, on its top edge. Drag any block's OUT (even a
  later one) to it; drawn dashed, as now.
- Branch cables arc through the 20px band above the rack. Cables stay drawn while a block
  is dragged (keeps the work in progress on `feat/cables-while-dragging`).
- Jacks get tooltips ("Cuts in", "Delay out"). No right-click menu needed, though one can
  stay as a shortcut.

## 8. Modulation on the same page (fixes item 2)

- **Strip:** up to 8 source tiles (about 92 × 100): power square + name (LFO 1, ENV 1), a
  live mini view of the shape or envelope, and a **⊕ drag handle**. A **+** tile adds an
  LFO or envelope.
- **Assign:** drag ⊕ onto any knob: block knobs, globals, or another source's settings.
  Valid knobs show a cyan ring while you drag. On drop the knob gets a depth arc (as
  now) and the chip under it names the source; drag the chip up or down for the amount.
- **See targets:** hover or select a tile and every knob it moves gets a ring. This
  replaces the "Moves" list (TODO item).
- **Remove:** right-click a knob, then "Remove LFO 1"; or drag its chip off the knob.
- **Editor:** clicking a tile opens its settings in the panel at the strip's right: the
  shape as 7 drawn icon segments, Rate / Smooth / Phase (or Attack / Release / Threshold),
  Sync, dice, lock, ×.
- The **+** under every unmoved knob goes. Right-click a knob for "Modulate with ▸ LFO 1 …
  / New LFO / New envelope".

## 9. Wording (item 1)

**Rules (replace DESIGN.md's empty-state and note rules):**
- No how-to sentences in the window. An empty place shows only a mono label beside its
  **+** ("ADD BLOCK", "ADD LFO"). The deck with no take says "NO TAKE".
- Tooltips: a name or a short verb phrase, no more than about 6 words ("Randomise this
  block", "Lock from Random", "Reset to default"). No tutorials.
- Add menu: block names under the group headers, with no descriptions.
- Producer terms over invented ones. Never reuse "block" as a knob name.
- The **Note** type style (13pt helper sentences) is retired.

**Block names** (ids unchanged, so saves load):

| Now | Proposed | Why |
|---|---|---|
| Code | **Euclid** | It's a euclidean gate |
| Spiral | **Shifter** | Frequency shifter in a feedback loop |
| Sieve | **Partials** | Keeps the loudest partials |
| Metal | **Resonator** | String / drum / plate resonator |
| Slow | **Tape** | Tape slowdown and stretch |
| Split | **Stereo** | Random stereo moves per step |
| VCA | **Gain** | Volume and mute; becomes a cut-only gain stage (TODO: boost is its own block) |
| Ring | **Ring Mod** | Only if Ring stays (TODO: Laser and Ring may go) |
| Mouth | n/a | Being removed (TODO) |
| Cuts, Databend, Grains, Spectral, Distortion, Delay, Feedback, Roll, Laser, Dive, Rewind | unchanged | Already clear, or characterful and clear enough |

**Control names:**

| Where | Now | Proposed |
|---|---|---|
| Databend | Block | **Size** (clashes with "block") |
| Databend | Type | **Mode** |
| Code/Euclid | Step | **Rate** (it's 1/8 … 1/64; "Step" next to "Steps" reads as a typo) |
| Mouth | Talk | n/a (block removed) |
| Sieve/Partials | Keep | **Count** |
| Laser | Zap | **Stages** (allpass stage count) |
| Dive | Sense | **Sens** (hit sensitivity) |
| Split/Stereo | Hollow | **Flip** (chance of a phase-flipped side) |
| Envelope | Gate | **Threshold** |
| Global | Keep hits | **Transients** |
| Global | Time (by Morph) | **Time**, now inside the MORPH frame |
| Global | Range | removed; **REROLL** button in the RANDOM frame (§10) |
| Head | BLOCKS / LFOS | removed |
| Deck | "Press Rec, then keep hitting Random" | removed; "NO TAKE" |
| LFO pane | "MOVES NOTHING YET / Choose it from the + under any knob" | removed |

## 10. Decisions (second round, 2026-12-18)

1. **Range is removed; REROLL replaces it.** REROLL rolls new settings on the same chain
   (a one-shot Random with the chain held). The RANDOM frame holds REROLL and the chain
   lock. Range stops being a host parameter, so automation drawn on it in old projects is
   dropped; old saves load with Range ignored.
2. **Envelope input.** Every envelope tile gets an **IN jack** on its top edge. By default
   it follows the plugin's input (dry), with no cable drawn. Drag any block's OUT down to it
   and the envelope follows that block's sound instead. Pulled off, it goes back to the dry
   input. The cable runs down from the block's OUT jack to the tile, in that block's colour.
   Saved with the project; older saves follow the input as before.
3. **Canvas 1280 × 800**, approved.
4. **Renames in §9**, all approved.
5. **Laser and Ring:** still open, but that's a TODO decision, separate from this brief.
   Ring → Ring Mod applies if Ring stays.
7. **Modulation cables** (2026-12-18, settled after three passes): every cable reaches its
   knob and takes the same way as the audio cables. Each source has a lane: out of the
   bottom of its tile into the tray under the MODULATION strip, left to the margin beside
   the RANDOM bar, up it, and right along the top of the band over the blocks, above the
   audio cables. It comes down in the gap left of each block it moves, between that gap's
   jacks, turns in above its knob's row and drops into a **plug** beside the knob. No
   cable crosses a knob, label or title. Lanes nest at every corner, and where a cable
   passes under an audio cable or another lane it breaks. Drag the plug up or down for
   depth (Shift for fine), double-click it to remove. The source name under block knobs
   is gone. Always visible; hovering a tile brightens its cables. An envelope following a
   block gets a cable the same way back, from that block's OUT jack to the IN socket on
   the bottom of its tile. Mix, Keep hits, Time and LFO settings keep the name under the
   knob and have no cable.
8. **Bottom frames** (2026-12-18): RANDOM, MORPH and OUTPUT share the rack's edges and the
   same gap between them; MORPH takes the width the other two leave, Time at its right.
6. **OTT is a normal block** (third round, 2026-12-18): add it anywhere, any number, move,
   bypass and patch it, and Random may include it. Its knob is Amount (one column). The
   host parameters "OTT" and "OTT On" are removed, so drawn automation on them stops
   working. Old saves with OTT on load with an OTT block appended (when the chain has
   room). OUTPUT becomes Transients, Mix, Output. Built in chunk 5 with REROLL, as one
   save-format upgrade.

## 11. Out of scope

DSP and sound changes (Metal regression, VCA cap and the boost block, removing Mouth) stay
with the TODO work. The look (palette, type, obi, chevrons, wave) is unchanged except
where §5–§9 say so.

## 12. Coordination with the TODO agent

The redesign rewrites `BlockPane`, `CableBand`, `LfoPane` and the `Editor` layout. These
TODO items are covered here, so they shouldn't also be built on the old UI: per-block reset,
minimise, OTT placement, the Moves list, Range/reroll, more patch points (the envelope input). The DSP items can go
ahead in parallel. Keep `moveModule` in `Patch.h` from `feat/cables-while-dragging`; the new
rack will use it.
