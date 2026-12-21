---
name: RT-TOIL
description: A glitch machine drawn as a 90s OVA cassette cover. A red obi that is the Random button, one page with a cabled rack of blocks, modulation patched in cyan, a take deck along the foot; dark on ink, light on bone paper.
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
  block-resonator: "#c48bff"
  block-gain: "#b0b0b8"
  block-distortion: "#ff4f9a"
  block-delay: "#3fd6c6"
  block-tape: "#c08a5a"
  block-feedback: "#c8b4a0"
  block-roll: "#d7f25a"
  block-partials: "#8cc8ff"
  block-dive: "#7b86ff"
  block-stereo: "#f0e6c8"
  block-euclid: "#52e3a4"
  block-rewind: "#ffb070"
  block-shifter: "#9ef0ff"
  block-ott: "#ff9a8a"
  block-boost: "#e4e4ec"
  block-switch: "#f06bff"
  block-mix: "#ffc8ec"
  paper-block-cuts: "#d9361c"
  paper-block-databend: "#b07800"
  paper-block-grains: "#2f8a1e"
  paper-block-spectral: "#1f62c4"
  paper-block-resonator: "#7d42c9"
  paper-block-gain: "#6b6b73"
  paper-block-distortion: "#d1246f"
  paper-block-delay: "#0f8f82"
  paper-block-tape: "#8a5a2e"
  paper-block-feedback: "#7a6248"
  paper-block-roll: "#6a7f00"
  paper-block-partials: "#2b6fae"
  paper-block-dive: "#3b45c4"
  paper-block-stereo: "#7a6a40"
  paper-block-euclid: "#11845a"
  paper-block-rewind: "#b0561a"
  paper-block-shifter: "#13788c"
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
    height: "28px"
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
    size: "28px"
  foot-icon-button:
    size: "20px"
  block-pane:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone}"
    rounded: "{rounded.none}"
    width: "116px"
    height: "248px"
  block-pane-two-columns:
    width: "216px"
  block-pane-three-columns:
    width: "316px"
  block-cell:
    width: "100px"
    height: "64px"
  block-switch:
    height: "22px"
  cable-band:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.bone-dim}"
    height: "36px"
  cable-tray:
    height: "20px"
  plug:
    size: "7px"
  title-bar:
    backgroundColor: "{colors.ink-raised}"
    textColor: "{colors.bone}"
    typography: "{typography.label}"
    height: "24px"
  obi:
    backgroundColor: "{colors.obi-red}"
    textColor: "{colors.obi-ink}"
    typography: "{typography.obi}"
    width: "92px"
---

# Design System: RT-TOIL

## Overview

**Creative North Star: "The Obi Rack"**

RT-TOIL is drawn the way Starve is: a 90s OVA cassette cover. Here the red obi down the left edge is not a label but the instrument's one big control. All of it is the Random button, set in vertical Archivo Expanded with "PRESS R" at its head, and closed at the foot by caution chevrons that switch between dark and light and crawl while the mouse is over them. Beside it the cover's spec panel becomes one page: the catalogue number (`RT 0427`) in display type, a wave strip showing what comes out, a rack of blocks wired with cables, the MODULATION strip, three framed groups of global controls, and a take deck along the foot with a red top rule while it records or plays.

Everything is on that one page; there are no tabs. Each block is a panel with a mono title bar that is also its switch and its drag handle, knobs on a fixed grid, a stack of outlined switches where it has them, and a foot with its dice, lock, reset and fold. Audio and modulation are both cables, and both run the same way, so the patch can be read at a glance. The same drawing exists twice: dark on ink, light on bone paper, chosen with the chevrons. Both keep square corners, hairlines, outlined mono controls and a faint print grain over the flat areas.

The world rejects the plugin default of skeuomorphic metal, glowing LEDs, rounded cards and gradient knobs. Depth is tone and rules, never shadow. The poster attitude belongs to the frame; the controls stay quiet so the sound and the wave carry the colour.

**Key Characteristics:**
- A full-height red obi (92px) that is the Random button, with chevrons at its foot for the theme.
- A rack of block panes with an IN and OUT jack each, scrolling sideways when it's full, ending in an outlined **+** tile.
- Modulation drawn as cyan cables from each LFO or envelope to a plug beside every knob it moves.
- Controls that belong together sit in one titled frame: INPUT, MODULATION, RANDOM, MORPH, OUTPUT.
- Every block kind has one colour, used only to show what it is doing: its title marker, its jacks, its cables, its lane and its share of the wave.
- Producer terms, mono labels, no sentences in the window. Tooltips name things.
- Square corners everywhere, no shadows.

## Colors

Ink and bone, one hot red, one cyan, and twenty-one block colours that only ever describe sound.

### Primary
- **Obi Red** (#ff3b2f dark, #ef3326 light): the obi, the chevron ground, a recording or playing state (the Rec and Capture buttons while live, the deck's top rule), and the live tick on a moving knob.

### Secondary
- **Scan Cyan** (#2fd2c4 dark, #0a6f67 light): modulation. The cables from LFOs and envelopes, their plugs, a knob's ring while a source is dragged over it. Also focus: a lifted block, a jack a cable would land on, the wave strip while a sample is dropped on it.

### Tertiary
- **Block colours** (see frontmatter): one for each of the twenty-one kinds, from Cuts orange to Mix blush. Each has a darker paper twin for the light theme. Kinds that sit close in hue (Roll lime and Databend amber, Switch orchid and Resonator violet, Boost white and Gain grey) differ in lightness so their markers still tell apart.

### Neutral
- **Ink / Paper** (#0c0c12 / #ebe8e0): the ground.
- **Raised** (#14141c / #f5f3ee): title bars, the deck, popup menus.
- **Sunk** (#08080c / #dedad0): the wave strip and the LFO views.
- **Line / Line Strong** (#2a2a36, #454556 / #cdc8bc, #a39d90): hairlines; strong for control outlines, the plain chain, the scrollbar and the cable tray.
- **Bone / Bone Dim / Bone Faint** (#f0ece4, #a3a2b3, #85849a): text tiers. Faint only for what should recede.

### Named Rules
**The Sound Colour Rule.** A block colour appears only where that block is: its title marker, its jacks, the cables carrying its sound, its lane, the wave it is changing, its swatch in an LFO's list. Never on a button, a label or a background.

**The Cyan Moves Rule.** Cyan is modulation and focus. A cable that moves a knob is cyan; a cable that carries sound is in that sound's block colour. Nothing static is cyan.

**The Red Means Now Rule.** Red is the obi, and anything happening right now: recording, playing, where a moving knob is this instant. A static control is never red.

## Typography

**Display:** Archivo Expanded ExtraBold, uppercase, for the obi, the wordmark, the catalogue number and the clock.
**Body:** Archivo Medium, mixed case, for menus and tooltips only.
**Label:** Martian Mono Medium, uppercase with 0.06em tracking, for every control label, block title, value, frame title and state ("NO TAKE", "LOADING").

### Hierarchy
- **Obi** (800, 58pt): "RANDOM", vertical.
- **Catalogue** (800, 30pt): the sound's number in the head.
- **Clock** (800, 22pt): take time on the deck.
- **Wordmark** (800, 18pt): "RT-TOIL".
- **Body** (500, 15pt): menus, tooltips.
- **Label** (500, 11pt, 0.06em): titles, knob names, buttons, segment names, values, states.

### Named Rules
**The No Sentences Rule.** The window holds names, values and states, never instructions. An empty place shows its **+** and nothing else; a waiting display shows a one- or two-word state in mono ("NO INPUT", "NO TAKE"). How-to lives in tooltips, and a tooltip is a name or a short phrase of about six words at most.

## Layout

The window is a fixed 1280 × 800 canvas, scaled as a whole by the host window with its aspect ratio locked. From the left: the obi (92px), a 16px pad, then content 1156px wide to a 16px pad. From the top:

| Band | Height | Holds |
|---|---|---|
| Head | 56 | Wordmark, catalogue number, back / forward / favourite / sounds / reset, the INPUT frame at the right |
| Wave strip | 100 | What comes out, a lane per block, a tick per new sound |
| Rack | 36 + 248, then a 6px scrollbar | The cable band over the block panes |
| MODULATION | 136 | Source tiles at the left, the picked source's settings at the right |
| Cable tray | 20 | Modulation lanes running under the strip to the left margin |
| RANDOM · MORPH · OUTPUT | 114 | Three frames, edge to edge, 8px apart |
| Deck | 64 | Rec, clock, take wave, play, drag, folder |

Frames are drawn like blocks: the ground, a hairline round it, and a raised 24px title bar with the name in mono, with no colour marker (block colours are for blocks). INPUT, in the 56px head, has no room for a bar, so its name is set into its top rule. Bands are 8px apart. RANDOM and OUTPUT are as wide as their controls; MORPH takes the rest, with its Time knob at its right end.

### Block grid
- A block's **cells** are its knobs plus one cell for its switch stack, if it has switches.
- **Columns** = cells ÷ 3, rounded up, between 1 and 3. **Rows**: at most 3. So 1–3 cells → 1 column, 4–6 → 2, 7–9 → 3. A block never has an empty column; a two-knob block is one column wide.
- **Width** = 8 + columns × 100 + 8 → 116 / 216 / 316. **Height** is 248 for every block: a 24px title bar, three 64px rows, an 8px edge and a 24px foot. Cells fill left to right, top to bottom.
- A **switch stack** fills one cell: up to three outlined switches, at most 22px tall each, centred in the cell.
- Folded, a block is a 28px strip.
- Blocks sit 32px apart. The gap holds the left block's OUT jack, the link and the next block's IN jack, and it is where modulation cables come down. At its foot, level with the blocks' foot buttons, a 20px **+** adds a block in that place.

### Button sizes
- **28px**: every button in the head, the INPUT and RANDOM frames and the deck (outline buttons as tall, as wide as their label needs).
- **22px**: block switches.
- **20px**: icon buttons in a block's foot and title bar (dice, lock, duplicate, reset, fold, ×), in an LFO's title bar, and the **+** in each gap.

## Elevation & Depth

Flat. There are no shadows. Depth comes from three tones (sunk, ground, raised), 1px hairlines, and a faint print grain tiled over the ground.

### Named Rules
**The Hairline Rule.** Separate with a 1px line in the line colour, outline controls in the strong line colour. A lifted block is the only thing that gets a 2px outline, in cyan.

## Shapes

Square corners on everything: panes, buttons, segments, menus, the wave, jacks, plugs. Icons are drawn as geometry in one weight (lines about a tenth of their size), never glyphs. Cables are straight runs with square corners, never curves, except the audio branches that arc over the band.

## Components

### Buttons
Outlined squares. **Outline buttons** carry a mono label; **icon buttons** a drawn icon. Hover fills with bone and inverts the text; a button that is switched on stays filled. Live buttons (Rec, Capture) fill red while live. Disabled drops to 40%.

### Segments
A run of outlined cells for one choice out of a few (Live/Sample, the five morphs). The chosen cell is filled bone with ink text.

### Dial
A knob with its name below, which turns into the value while it is touched. A moving knob shows the span it covers as an arc and a red tick where it is now. Double-click returns it to its starting value. Right-click for its sources and **New LFO** / **New envelope**.

### Block Pane (signature)
A title bar (24px, raised) with the block colour's square marker, the name and **×**; click to switch the block on or off, drag to move it. Then the knob grid, the switch stack in the cell after the knobs, and a 24px foot with the dice and the lock at the left (Random's), and duplicate, reset and **–** (fold) at the right (the block's), 2px apart so five fit a one-column block. Switched off, everything but the title drops to 45%. Folded, it is a 28px strip: the open-out arrows at the foot, the marker and the name reading downwards; the strip is still the handle to drag it.

### Cable Band
A 36px strip over the rack. Modulation lanes run along its top 18px, audio branches below them. The rack starts with an **IN** node (the dry input) and ends with **OUT** (the mix). Every block has an **IN** jack on its left and an **OUT** jack on its right, level with its title bar, outlined in its colour. The plain chain is a short hairline in the strong line colour from each OUT to the next IN. A block patched from elsewhere gets a cable arcing over the band in the colour of the sound it carries (bone for the dry input); outputs nothing else takes run on to OUT. Switch and Mix have a second jack, **IN 2**, on their top edge, dry by default; Feedback has **RTN**, drawn dashed. Drag OUT to IN to patch; pull a cable's IN end off to unplug; double-click a cable, or select it and press Delete, to remove it. While dragging, valid jacks and the line turn cyan.

### Modulation Cables and Plugs
Each LFO and envelope has its own lane. Its cyan cable leaves the bottom of its tile, runs left along the **cable tray** under the MODULATION strip, climbs the left margin, runs right along the top of the cable band above the audio cables, comes down in the gap left of each block it moves, turns in above the knob's row and drops into a 7px square **plug** beside the knob. Lanes nest at every corner so none cross; where a lane passes under an audio cable or another lane, it breaks. No cable crosses a knob, a label or a title. Drag a plug up or down for depth (Shift for fine), double-click it to remove. Hovering a tile brightens its cables and dims the rest. An envelope that follows a block gets a cable in that block's colour running the same way back, from the block's OUT jack to an IN socket under the envelope's tile.

### Mover Chip
Only under knobs no cable reaches: Mix, Transients, Morph Time, and the settings of an LFO or envelope. A drawn **+** when nothing moves it, otherwise the source's name over a thin bar for how far. Click for a menu of sources; drag up or down for depth.

### Add Tile
An outlined 64px column at the end of the rack: a **+** with "ADD" below it. The **+** in each gap between blocks opens the same menu and adds the block there. Neither shows while a block is dragged; the gap ones hide when the chain is full. The menu lists block names only, under mono headers: RHYTHM, PITCH AND TIME, DAMAGE, TONE, LEVEL AND SPACE, TWO SOUNDS.

### Modulation Strip
Source tiles (72px) at the left, one per LFO or envelope, then a 40px **+**. A tile shows its name and switch, a live view of its shape (or for an envelope, its level), and a grip to drag onto any knob. The picked tile's settings fill a pane at the right: the shape view, Rate / Smooth / Phase or Attack / Release / Threshold, Sync, dice, lock, duplicate and **×**. Duplicate adds a copy of the settings last and shows it.

### Settings Page
The gear (28px, in the head after reset) opens a page over everything between the head and the deck, drawn as one frame titled SETTINGS with **×** in its bar; Esc closes it too, and the cables are hidden while it's open. Inside, frames as everywhere else: RANDOM (ranges as "− 2 + TO − 5 +", Movement as a segment, Morph and Morph time as switches, Defaults), TAKES (the path in Archivo, Change, Open) and BLOCKS RANDOM CAN USE (a 7 × 3 grid in Add-menu order; each kind's colour square is filled while Random may use it, hollow and faint while not). Changes save at once; there is no OK.

### Menus
Raised ground, a strong hairline frame, Archivo 15pt items, the highlighted item inverted. Every menu opens with a mono section header naming what it holds.

## Do's and Don'ts

### Do:
- **Do** use the term a producer already knows: Gain, Resonator, Euclid, Transients, Threshold, Dry/Wet.
- **Do** keep tooltips to a name or a short phrase: "Randomise this block", "Lock from Random", "Output level".
- **Do** let a toggle's tooltip say what a click will do now ("Lock Cuts from Random", "Unlock Cuts").
- **Do** put controls that work together in one titled frame, and nothing else in it.
- **Do** size a block by the grid rule; a block with two knobs is one column.
- **Do** call them **blocks** everywhere the user can see, and **LFOs** and **envelopes** for what moves them.
- **Do** keep the chevron crawl the only decorative motion; everything else changes at once.

### Don't:
- **Don't** write a sentence in the window. No help text, no empty-state instructions.
- **Don't** round a corner, add a shadow, or use a gradient.
- **Don't** use a block colour on anything that isn't that block's sound.
- **Don't** use red for anything static, or cyan for anything but modulation and focus.
- **Don't** let a cable cross a knob, a label or a title.
- **Don't** use unicode glyphs as icons; draw them.
- **Don't** say "module" in the interface; that's the code's word.
