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
    height: "56px"
  plug:
    size: "13px x 10px"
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

RT-TOIL is drawn the way Starve is: a 90s OVA cassette cover. Here the red obi down the left edge is not a label but the instrument's one big control. All of it is the Random button, set in vertical Archivo Expanded with "PRESS R" at its head, and closed at the foot by caution chevrons that switch between dark and light and crawl while the mouse is over them. Beside it the cover's spec panel becomes one page: the catalogue number (`RT 0427`) in display type, a wave strip showing what comes out, a rack of blocks wired with cables, the MODULATION shelf over the rack, a shelf of global controls under it, and a take deck along the foot with a red top rule while it records or plays.

Everything is on that one page; there are no tabs. Each block is a panel with a mono title bar that is also its switch and its drag handle, knobs on a fixed grid, a stack of outlined switches where it has them, and a foot with its dice, lock, reset and fold. Audio and modulation are both cables, and both run the same way, so the patch can be read at a glance. The same drawing exists twice: dark on ink, light on bone paper, chosen with the chevrons. Both keep square corners, hairlines, outlined mono controls and a faint print grain over the flat areas.

The world rejects the plugin default of skeuomorphic metal, glowing LEDs, rounded cards and gradient knobs. Depth is tone and rules, never shadow. The poster attitude belongs to the frame; the controls stay quiet so the sound and the wave carry the colour.

**Key Characteristics:**
- A full-height red obi (92px) that is the Random button, with chevrons at its foot for the theme.
- A rack of block panes with an IN and OUT jack each, scrolling sideways when it's full, ending in an outlined **+** tile.
- Modulation drawn as cyan cables from each LFO or envelope to a plug beside every knob it moves.
- Controls that belong together sit on one named shelf: MODULATION, RANDOM, MORPH, OUTPUT (INPUT, in the head, is a hairline frame).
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
| MODULATION | 120 | A shelf: source tiles at the left, the picked source's settings at the right, the outlets on its bottom edge |
| Rack | 56 + 248 | The cable duct over the block panes; under it, in the 34px of air before the next shelf, the chain map |
| RANDOM · MORPH · OUTPUT | 106, then 8 of air over the deck | One shelf in three parts, 8px apart; each knob, button and segment centred on it |
| Deck | 64 | Rec, clock, take wave, play, drag, folder |

The rack sits between two **shelves**: MODULATION above it and RANDOM, MORPH and OUTPUT below. A shelf is raised, with no box: its name is set upright in mono at its left, reading up like the obi's, in a 28px column, and the edge that faces the rack is a strong line. MODULATION's bottom edge is also the duct's top wall. INPUT, in the 56px head, stays a hairline frame with its name set into its top rule. RANDOM and OUTPUT are as wide as their controls; MORPH takes the rest, with its Time knob at its right end. The settings page uses shelves too, with their names across the top.

### Chain map
When the chain is wider than the rack there is no scrollbar: under the rack, a 4px strip shows the whole chain as a segment per block in its colour, with a 1.5px bone bracket round the part in view. Drag the bracket, or click a block's segment to bring it into view. The mouse wheel over the rack scrolls it too.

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

Square corners on everything: panes, buttons, segments, menus, the wave, jacks, plugs. Icons are drawn as geometry in one weight (lines about a tenth of their size), never glyphs. Cables are straight runs, never curves, and every cable cuts its corners at 45 degrees (4px each way, less where a leg is short); a branch leaves its run at 45 degrees too.

## Components

### Buttons
Outlined squares. **Outline buttons** carry a mono label; **icon buttons** a drawn icon. Hover fills with bone and inverts the text; a button that is switched on stays filled. Live buttons (Rec, Capture) fill red while live. Disabled drops to 40%.

### Segments
A run of outlined cells for one choice out of a few (Live/Sample, the five morphs). The chosen cell is filled bone with ink text.

### Dial
A knob with its name below, which turns into the value while it is touched. A moving knob shows the span it covers as an arc and a red tick where it is now. Double-click returns it to its starting value. Right-click for its sources and **New LFO** / **New envelope**.

### Block Pane (signature)
A title bar (24px, raised) with the block colour's square marker, the name and **×**; click to switch the block on or off, drag to move it. Then the knob grid (each knob 2px below the top of its cell, leaving a channel for the cables that turn in), the switch stack in the cell after the knobs, and a 24px raised foot, like the title bar, with the dice and the lock at the left (Random's), and duplicate, reset and **–** (fold) at the right (the block's), 2px apart so five fit a one-column block. Switched off, everything but the title drops to 45%. Folded, it is a 28px strip: the open-out arrows at the foot, the marker and the name reading downwards; the strip is still the handle to drag it.

### Obi and the Roll
Under the mouse, the obi shows no box: the chevrons at its foot crawl, and PRESS R sits on an ink tag in red. Held down, the obi turns ink with red letters. A roll (a click or R) plays for 650ms while the controls keep working: RANDOM spins like a slot reel and its letters land one by one from R to M, each settling with a small bounce; the catalogue number's digits roll like an odometer and land left to right; a red playhead sweeps the wave strip; and the cables draw themselves in from their outlets and jacks, the plugs fading in last. Another roll restarts it.

### Cable Band
A 56px duct over the rack, in three floors: modulation tracks along the top 20px, sound tracks in the next 16px, and a 12px row along the bottom, over the jacks, that nothing runs along. The rack starts with an **IN** node (the dry input) and ends with **OUT** (the mix), each labelled underneath. Every block has one **IN** jack on its left and an **OUT** jack on its right, level with its title bar, outlined in its colour. The plain chain is a short line in the strong line colour from each OUT to the next IN. Every other cable goes up from its jack into a sound track of its own, along, and down onto the IN it feeds, in the colour of the sound it carries (bone for the dry input); outputs nothing else takes run on to OUT. Each cable keeps one track for its whole run, shared only with cables from the same jack or whose runs don't overlap, short runs nesting under long ones. All of a block's inputs land on its one IN jack, side by side and never crossing: a Switch or Mix block's second sound (dry by default), and a Feedback block's return, drawn dashed. Where a cable's way down passes another jack's run, the way down breaks. A cable to a block scrolled out of view ends at the rack's edge in an arrowhead.

Drag from a jack to a jack to patch. While a cable is in the hand, every jack it could go to gets a dashed cyan outline, solid under the mouse, and over one the cable is drawn where it would run, with the rest dimmed. What it becomes depends on where it comes from: on a Switch or Mix block, a cable from an earlier block is its second sound; on a Feedback block, one from a later block or OUT is its return; anywhere else it is the input. Right-click an IN for a menu of all its inputs. Pull a cable's IN end off to unplug; double-click a cable, or select it and press Delete, to remove it. Hovering a jack lights every cable into or out of it and dims the rest.

### Modulation Cables and Plugs
Each LFO and envelope has a cyan **outlet**, an 8px jack on MODULATION's bottom edge under its tile, with a dot while it has cables. Its cable drops from there into a track of its own along the top of the duct, runs to the gap beside each block it moves (the left gap for the left half of the knobs, the right gap for the right-hand column), comes down it, turns in along the channel above the knob's row and drops onto a **plug**: a 13 × 10 cyan tag beside the knob, on the side it came from, with the source's short name (L1 to L8 for LFOs, E for an envelope, E1, E2 when there are several). In a gap, cables turning left come first, shallow rows nearest their block, then those turning right, deep rows furthest from theirs, so no turn-in crosses another cable's way down. The tracks are put in the order that gives the fewest crossings. Where a way down passes another cable's run, it breaks. No cable crosses a knob, a label or a title. Drag a plug up or down for depth (Shift for fine), double-click it to remove. Drag an outlet, or a tile's grip, onto a knob: every knob that would take it gets a dashed cyan ring, solid under the mouse, and over one the cable is drawn where it would run. Hovering a tile, an outlet or a plug lights that source's cable and dims the rest. An envelope has an **IN** socket beside its outlet; when it follows a block, a cable in that block's colour runs from the block's OUT jack up to it. Drag the IN onto any OUT, the dry input, or a block itself, and the cable is drawn there before you let go; click it for a menu, double-click it to follow the input again.

### Mover Chip
Only under knobs no cable reaches: Mix, Transients, Morph Time, and the settings of an LFO or envelope. A drawn **+** when nothing moves it, otherwise the source's name over a thin bar for how far. Click for a menu of sources; drag up or down for depth.

### Add Tile
An outlined 64px column at the end of the rack: a **+** with "ADD" below it. The **+** in each gap between blocks opens the same menu and adds the block there. Neither shows while a block is dragged; the gap ones hide when the chain is full. The menu lists block names only, under mono headers: RHYTHM, PITCH AND TIME, DAMAGE, TONE, LEVEL AND SPACE, TWO SOUNDS.

### Modulation Strip
Source tiles (72px) at the left, one per LFO or envelope, then a 40px **+**. A tile shows its name and switch, a live view of its shape (or for an envelope, its level), and a grip to drag onto any knob. The picked tile's settings fill a pane at the right: the shape view, Rate / Smooth / Phase or Attack / Release / Threshold, Sync, dice, lock, duplicate and **×**. Duplicate adds a copy of the settings last and shows it.

### Settings Page
The gear (28px, in the head after reset) opens a page over everything between the head and the deck, and stays lit while it's open; click it again or press Esc to close it. There is no title bar and no **×**. The cables are hidden while it's open. The page is two shelves, 8px apart and 8px in from the head and the deck, raised with a strong top line like the main page's, but with the name across the top in mono, the way a block's title reads, not upright: RANDOM (ranges as "− 2 + TO − 5 +", Movement as a segment, Morph, Morph time and Cables as switches, Defaults at the right, and CAN USE, a 7 × 3 grid of block kinds in Add-menu order, each kind's colour square filled while Random may use it, hollow and faint while not), then TAKES (the path in Archivo, Change and Open at the right). Cables, on by default, lets Random wire the chain: branches, Feedback returns, a Switch or Mix block's second sound, and what each envelope follows (only a block before every block it moves, so nothing feeds back). Off, Random builds a plain chain and leaves envelopes' cables alone. Changes save at once; there is no OK.

### Menus
Raised ground, a strong hairline frame, Archivo 15pt items, the highlighted item inverted. Every menu opens with a mono section header naming what it holds.

## Do's and Don'ts

### Do:
- **Do** use the term a producer already knows: Gain, Resonator, Euclid, Transients, Threshold, Dry/Wet.
- **Do** keep tooltips to a name or a short phrase: "Randomise this block", "Lock from Random", "Output level".
- **Do** let a toggle's tooltip say what a click will do now ("Lock Cuts from Random", "Unlock Cuts").
- **Do** put controls that work together on one named shelf, and nothing else on it.
- **Do** size a block by the grid rule; a block with two knobs is one column.
- **Do** call them **blocks** everywhere the user can see, and **LFOs** and **envelopes** for what moves them.
- **Do** keep motion to two things: the chevrons crawl while the obi or the chevrons are under the mouse, and a roll animates. Everything else changes at once.

### Don't:
- **Don't** write a sentence in the window. No help text, no empty-state instructions.
- **Don't** round a corner, add a shadow, or use a gradient.
- **Don't** use a block colour on anything that isn't that block's sound.
- **Don't** use red for anything static, or cyan for anything but modulation and focus.
- **Don't** let a cable cross a knob, a label or a title.
- **Don't** use unicode glyphs as icons; draw them.
- **Don't** say "module" in the interface; that's the code's word.
