---
name: RT-TOIL
description: A glitch machine drawn as a 90s OVA cassette cover. A red obi that is the Random button, a rack of blocks on hairline rules, a take deck along the foot; dark on ink, light on bone paper.
colors:
  ink: "#0c0c12"
  ink-raised: "#14141c"
  ink-sunk: "#08080c"
  ink-line: "#2a2a36"
  ink-line-strong: "#454556"
  bone: "#f0ece4"
  bone-dim: "#a3a2b3"
  bone-faint: "#85849a"
  obi-red: "#ff3b2f"
  scan-cyan: "#2fd2c4"
  paper: "#ebe8e0"
  paper-raised: "#f5f3ee"
  paper-sunk: "#dedad0"
  paper-line: "#cdc8bc"
  paper-line-strong: "#a39d90"
  ink-text: "#0c0c12"
  ink-dim: "#4c4b5a"
  ink-faint: "#5e5c6a"
  paper-red: "#ef3326"
  deep-cyan: "#0a6f67"
  obi-ink: "#0c0c12"
  block-cuts: "#ff5a3c"
  block-databend: "#ffc23d"
  block-grains: "#7ddc5a"
  block-spectral: "#4aa8ff"
  block-metal: "#c48bff"
  block-vca: "#b0b0b8"
  block-distortion: "#ff4f9a"
  block-delay: "#3fd6c6"
  block-slow: "#c08a5a"
  block-feedback: "#c8b4a0"
  block-roll: "#d7f25a"
  block-sieve: "#8cc8ff"
  block-dive: "#7b86ff"
  block-split: "#f0e6c8"
  block-code: "#52e3a4"
  block-rewind: "#ffb070"
  block-spiral: "#9ef0ff"
  block-ott: "#ff9a8a"
  block-boost: "#e4e4ec"
  block-switch: "#f06bff"
  block-mix: "#ffc8ec"
  paper-block-cuts: "#d9361c"
  paper-block-databend: "#b07800"
  paper-block-grains: "#2f8a1e"
  paper-block-spectral: "#1f62c4"
  paper-block-metal: "#7d42c9"
  paper-block-vca: "#6b6b73"
  paper-block-distortion: "#d1246f"
  paper-block-delay: "#0f8f82"
  paper-block-slow: "#8a5a2e"
  paper-block-feedback: "#7a6248"
  paper-block-roll: "#6a7f00"
  paper-block-sieve: "#2b6fae"
  paper-block-dive: "#3b45c4"
  paper-block-split: "#7a6a40"
  paper-block-code: "#11845a"
  paper-block-rewind: "#b0561a"
  paper-block-spiral: "#13788c"
  paper-block-ott: "#c0473a"
  paper-block-boost: "#3e3e48"
  paper-block-switch: "#a12bb8"
  paper-block-mix: "#b0407e"
typography:
  obi:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "58pt"
    fontWeight: 800
    lineHeight: 1
  catalogue:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "30pt"
    fontWeight: 800
    lineHeight: 1
  clock:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "22pt"
    fontWeight: 800
    lineHeight: 1
  wordmark:
    fontFamily: "Archivo Expanded ExtraBold"
    fontSize: "18pt"
    fontWeight: 800
    lineHeight: 1
  body:
    fontFamily: "Archivo Medium"
    fontSize: "15pt"
    fontWeight: 500
    lineHeight: 1.3
  note:
    fontFamily: "Archivo Medium"
    fontSize: "13pt"
    fontWeight: 500
    lineHeight: 1.3
  label:
    fontFamily: "Martian Mono Medium"
    fontSize: "11pt"
    fontWeight: 500
    lineHeight: 1
    letterSpacing: "0.06em"
  value:
    fontFamily: "Martian Mono Medium"
    fontSize: "11pt"
    fontWeight: 500
    lineHeight: 1
rounded:
  none: "0px"
spacing:
  hairline: "1px"
  gap: "8px"
  pad: "16px"
components:
  outline-button:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone}"
    rounded: "{rounded.none}"
    typography: "{typography.label}"
    height: "32px"
  outline-button-on:
    backgroundColor: "{colors.bone}"
    textColor: "{colors.ink}"
  outline-button-live:
    backgroundColor: "{colors.obi-red}"
    textColor: "{colors.obi-ink}"
  icon-button:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone}"
    rounded: "{rounded.none}"
    size: "32px"
  block-pane:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone}"
    rounded: "{rounded.none}"
    width: "170px"
    height: "322px"
  block-pane-wide:
    width: "255px"
  cable-band:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone-dim}"
    height: "18px"
  title-bar:
    backgroundColor: "{colors.ink-raised}"
    textColor: "{colors.bone}"
    typography: "{typography.label}"
    height: "28px"
  obi:
    backgroundColor: "{colors.obi-red}"
    textColor: "{colors.obi-ink}"
    typography: "{typography.obi}"
    width: "92px"
---

# Design System: RT-TOIL

## Overview

**Creative North Star: "The Obi Rack"**

RT-TOIL is drawn the way Starve is: a 90s OVA cassette cover. Here the red obi down the left edge is not a label but the instrument's one big control. All of it is the Random button, set in vertical Archivo Expanded with "PRESS R" at its head, and closed at the foot by caution chevrons that switch between dark and light and crawl while the mouse is over them. Beside it the cover's spec panel becomes a rack: the catalogue number (`RT 0427`) in display type, a wave strip showing what comes out, a row of blocks on hairline frames, the global controls, and a take deck along the foot with a red top rule while it records or plays.

Each block is a panel with a mono title bar that is also its switch and its drag handle, knobs in a two- or three-column grid, a stack of outlined switches where it has them, and a foot with its dice and lock. The same drawing exists twice: dark on ink, light on bone paper, chosen with the chevrons. Both keep square corners, hairlines, outlined mono controls and a faint print grain over the flat areas.

The world rejects the plugin default of skeuomorphic metal, glowing LEDs, rounded cards and gradient knobs. Depth is tone and rules, never shadow. The poster attitude belongs to the frame; the controls stay quiet so the sound and the wave carry the colour.

**Key Characteristics:**
- A full-height red obi (92px) that is the Random button, with chevrons at its foot for the theme.
- A rack of block panes on hairlines, scrolling sideways past five, ending in an outlined **+** tile.
- Every block kind has one colour, used only to show what it is doing: its title marker, its lane and its share of the wave.
- Three type voices with strict jobs: Archivo Expanded for display, Archivo for sentences, Martian Mono for labels, values and controls.
- Square corners everywhere, no shadows.
- Red means Random, recording or playing. Cyan means focus or a drop target.

## Colors

Ink and bone, one hot red, and nine block colours that only ever describe sound.

### Primary
- **Obi Red** (#ff3b2f dark, #ef3326 light): the obi, the chevron ground, a recording or playing state (the Rec and Capture buttons while live, the deck's top rule), and the live tick on a moving knob.

### Secondary
- **Scan Cyan** (#2fd2c4 dark, #0a6f67 light): a lifted block being dragged, and the wave strip while a sample is dropped on it.

### Tertiary
- **Block colours** (see frontmatter): one for each of the twenty-one kinds, from Cuts orange to Mix blush. Each has a darker paper twin for the light theme. Kinds that sit close in hue (Roll lime and Databend amber, Switch orchid and Metal violet, Boost white and VCA grey) differ in lightness so their markers still tell apart.

### Neutral
- **Ink / Paper** (#0c0c12 / #ebe8e0): the ground.
- **Raised** (#14141c / #f5f3ee): title bars, the deck, popup menus.
- **Sunk** (#08080c / #dedad0): the wave strip and the LFO views.
- **Line / Line Strong** (#2a2a36, #454556 / #cdc8bc, #a39d90): hairlines; strong for control outlines and the scrollbar.
- **Bone / Bone Dim / Bone Faint** (#f0ece4, #a3a2b3, #85849a): text tiers. Faint only for what should recede.

### Named Rules
**The Sound Colour Rule.** A block colour appears only where that block is: its title marker, its jack, the cables carrying its sound, its lane, the wave it is changing, its swatch in an LFO's list. Never on a button, a label or a background.

**The Red Means Now Rule.** Red is the obi, and anything happening right now: recording, playing, where a moving knob is this instant. A static control is never red.

## Typography

**Display:** Archivo Expanded ExtraBold, uppercase, for the obi, the wordmark, the catalogue number and the clock.
**Body:** Archivo Medium, mixed case, for sentences: empty states, menus, tooltips, the deck's hint.
**Label:** Martian Mono Medium, uppercase with 0.06em tracking, for every control label, block title and value.

### Hierarchy
- **Obi** (800, 58pt): "RANDOM", vertical.
- **Catalogue** (800, 30pt): the sound's number in the head.
- **Clock** (800, 22pt): take time on the deck.
- **Wordmark** (800, 18pt): "RT-TOIL".
- **Body** (500, 15pt): menus, tooltips, empty-state sentences.
- **Note** (500, 13pt): small helper sentences inside a pane.
- **Label** (500, 11pt, 0.06em): titles, knob names, buttons, segment names, values.

### Named Rules
**The Sentences Stay Mixed Rule.** Anything that is a sentence is set in Archivo, mixed case. Mono capitals are for names and values only.

## Layout

The window is a fixed 1180 × 732 canvas, scaled as a whole by the host window between two thirds and double size with its aspect ratio locked. From the left: the obi (92px), a 16px pad, then content 1056px wide. From the top: the head (68px), the wave strip (104px), the rack (an 18px cable band over 322px panes, plus a 6px scrollbar), the globals row (84px), and the deck (92px) along the foot.

Blocks are 170px wide with two knob columns, or 255px with three when a block has more than six cells. Panes sit 8px apart. A folded block is a 40px strip. Five narrow blocks and the **+** tile (64px) fit across; past that the rack scrolls. Reroll and Reorder stand stacked at the left of the globals row. LFO panes are 184px with three dials in a row.

## Elevation & Depth

Flat. There are no shadows. Depth comes from three tones (sunk, ground, raised), 1px hairlines, and a faint print grain tiled over the ground.

### Named Rules
**The Hairline Rule.** Separate with a 1px line in the line colour, outline controls in the strong line colour. A lifted block is the only thing that gets a 2px outline, in cyan.

## Shapes

Square corners on everything: panes, buttons, segments, menus, the wave. Icons are drawn as geometry in one weight (lines about a tenth of their size), never glyphs.

## Components

### Buttons
Outlined squares. **Outline buttons** carry a mono label; **icon buttons** a drawn icon. Hover fills with bone and inverts the text; a button that is switched on stays filled. Live buttons (Rec, Capture) fill red while live. Disabled drops to 40%.

### Segments
A run of outlined cells for one choice out of a few (Blocks/LFOs, Live/Sample, the five morphs). The chosen cell is filled bone with ink text.

### Dial
A knob with its name below, which turns into the value while it is touched. A moving knob shows the span it covers as an arc and a red tick where it is now. Double-click returns it to its starting value.

### Mover Chip
Under each knob: a drawn **+** when nothing moves it, otherwise the source's name over a thin bar for how far. Click for a menu of sources, with **New LFO** and **New envelope** at the foot; drag up or down for the amount.

### Block Pane (signature)
A title bar (28px, raised) with the block colour's square marker, the name, and **–** (fold) and **×** at the right; click to switch it, drag to move it. Then the knob grid, the switches stacked in the cell after the knobs, and a 36px foot with the dice and the reset at the left and the lock at the right. Switched off, everything but the title drops to 45%. Folded, it is a 40px strip: the open-out arrows at the top, the marker under them, and the name reading downwards; the strip is still the handle to drag it.

### Cable Band
An 18px strip over the rack. Each block has a square jack near the left of its top edge, outlined in its colour. The plain chain is a hairline in the strong line colour from IN through each jack to OUT; a block patched from elsewhere gets a cable arcing over the band in the colour of the sound it carries (bone for the dry input); a Feedback block's return is dashed. Switch and Mix have a second jack just right of the first, with a dot in it, for their other sound. While dragging a cable, the line and the jack it would land on turn cyan. While a block is dragged, the band shows the cables as dropping it there would leave them, its jack riding along with the pane in cyan. Click a jack for a menu headed with the block's name.

### Add Tile
An outlined 64px column at the end of the rack: a **+** that opens a menu grouped by what the blocks do (Rhythm, Pitch and time, Damage, Tone, Level and space, Two sounds), each name with a few words on what it does, "ADD" below it, and the chain lock in the foot.

### LFO Pane
The same frame as a block. The view draws two cycles of the shape scrolling past a red dot, or for an envelope the loudness going in with its gate line. A small outlined tag in the title bar, `→3`, counts the knobs it moves; click it for a menu naming each one in its block's colour. With nothing to move, the tag isn't there.

### Empty States
An empty rack or LFO page says what goes there and how to get it, beside the **+**: a mono title ("NO BLOCKS YET") and one or two Archivo sentences in the dim tier.

### Menus
Raised ground, a strong hairline frame, Archivo 15pt items, the highlighted item inverted. Every menu opens with a mono section header naming what it holds.

## Do's and Don'ts

### Do:
- **Do** name a control by what it does: "Add to favourites", "Change folder...", "Remove this block".
- **Do** let a toggle's tooltip say what a click will do now ("Lock this block...", "Unlock this block...").
- **Do** call them **blocks** everywhere the user can see, and **LFOs** and **envelopes** (Env 1, Env 2) for what moves them.
- **Do** give every empty place a sentence that says how to fill it.
- **Do** keep the chevron crawl the only decorative motion; everything else changes at once.

### Don't:
- **Don't** round a corner, add a shadow, or use a gradient.
- **Don't** use a block colour on anything that isn't that block's sound.
- **Don't** use red for anything static, or cyan for anything but focus and drop targets.
- **Don't** use unicode glyphs as icons; draw them.
- **Don't** set a sentence in mono capitals.
- **Don't** say "module" in the interface; that's the code's word.
