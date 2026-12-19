---
name: Auto Audio
description: Quiet graphite, one lit line. Three VST3 plugin interfaces and their installer on one set of neutrals.
colors:
  well: "#090A0C"
  bg: "#0D0E10"
  surface: "#15171A"
  elevated: "#1B1E22"
  raised: "#24282D"
  raised-2: "#2D3238"
  line: "rgba(255,255,255,.07)"
  line-2: "rgba(255,255,255,.12)"
  line-3: "rgba(255,255,255,.20)"
  text: "#EDEEF0"
  text-2: "#A8ACB3"
  text-3: "#868C95"
  ink: "#0D0E10"
  mixer: "#63CFE0"
  master: "#A99CF7"
  compose: "#F2B45E"
  ok: "#62D0A0"
  warn: "#E9B866"
  warn-compose: "#F08D62"
  bad: "#EC6E6A"
  meter-lo: "#58C795"
  meter-mid: "#E6C468"
  meter-hi: "#EC6E6A"
typography:
  display: {fontFamily: '"Segoe UI Variable Display","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "22px", fontWeight: 600, lineHeight: 1.15, letterSpacing: "-0.02em"}
  headline: {fontFamily: '"Segoe UI Variable Display","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "18px", fontWeight: 600, lineHeight: 1.1, letterSpacing: "-0.015em"}
  title: {fontFamily: '"Segoe UI Variable Display","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "15px", fontWeight: 600}
  readout: {fontFamily: '"Segoe UI Variable Display","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "clamp(16px,2.4vh,21px)", fontWeight: 500, lineHeight: 1, letterSpacing: "-0.02em"}
  body: {fontFamily: '"Segoe UI Variable Text","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "12px", fontWeight: 400, lineHeight: 1.3}
  label: {fontFamily: '"Segoe UI Variable Text","Segoe UI Variable","Segoe UI",system-ui,-apple-system,sans-serif', fontSize: "10px", fontWeight: 600, letterSpacing: "0.07em"}
rounded: {r-1: "4px", r-2: "6px", r-3: "10px", r-4: "14px", r-pill: "999px"}
spacing: {s-1: "4px", s-2: "8px", s-3: "12px", s-4: "16px", s-5: "24px", s-6: "32px"}
components:
  button-primary: {backgroundColor: "{colors.mixer}", textColor: "{colors.ink}", rounded: "{rounded.r-2}", padding: "0 14px", height: "40px", width: "100%"}
  button-text: {backgroundColor: "{colors.surface}", textColor: "{colors.text-2}", rounded: "{rounded.r-2}", padding: "0 10px", height: "28px"}
  button-icon: {backgroundColor: "{colors.surface}", textColor: "{colors.text-2}", rounded: "{rounded.r-2}", size: "30px"}
  segmented: {backgroundColor: "{colors.well}", rounded: "8px", padding: "2px"}
  segmented-tab-active: {backgroundColor: "{colors.raised}", textColor: "{colors.text}", rounded: "{rounded.r-2}", height: "24px", padding: "0 11px"}
  dropdown-button: {backgroundColor: "{colors.surface}", textColor: "{colors.text}", rounded: "{rounded.r-2}", height: "30px", padding: "0 10px"}
  dropdown-list: {backgroundColor: "{colors.elevated}", textColor: "{colors.text-2}", rounded: "{rounded.r-3}", padding: "4px"}
  number-box: {backgroundColor: "{colors.well}", textColor: "{colors.text}", rounded: "{rounded.r-2}", height: "28px", padding: "0 8px"}
  switch-track: {backgroundColor: "{colors.raised}", rounded: "{rounded.r-pill}", width: "30px", height: "18px"}
  chip: {textColor: "{colors.text-2}", rounded: "{rounded.r-pill}", height: "20px", padding: "0 8px"}
  card: {backgroundColor: "{colors.surface}", rounded: "{rounded.r-3}"}
  well: {backgroundColor: "{colors.well}", rounded: "{rounded.r-2}"}
---

# Design System: Auto Audio

## Overview

**Creative North Star: "Quiet graphite, one lit line"**

Auto Audio is three plugin interfaces (Auto Mixer, Auto Master, Auto Compose) and a WPF installer drawn on one set of neutral charcoal surfaces. Each product shows the thing it works on as a single bright line inside a near-black well. The page around it is neutral, so colour is free to mean one of two things: which product this is, or what state something is in.

The pages are dense and hold still. Controls are small (30 px control height, 12 px body text), labels are 10 px uppercase, and numbers use tabular figures so a changing value does not shift its neighbours. The plugin pages are single HTML files with hand-written CSS, no framework and no web fonts.

This file records the system as built in `AutoAudio/UI/src/system/` (`tokens.css`, `controls.css`, `components.jsx`), the two page stylesheets (`UI/src/style.css`, `UI/src/compose/compose.css`; Compose's page is `Compose.jsx` with `parts.jsx`, `rack.jsx`, `wheel.jsx` and `panels.jsx`) and `AutoAudio/installer/Installer.cs`. Product 3.0.0. Absent from the code: a light theme, imagery, and any icon set of the project's own beyond the three product marks (other icons come from lucide-react).

**Key Characteristics:**
- Six neutral surface steps from #090A0C to #2D3238; white hairlines at 7, 12 and 20 % in place of solid border colours.
- One accent per product, set by a class on the page root; green, amber and red are kept for state.
- Everything drawn from audio stands in a well.
- One type family, seven sizes, tabular numerals.
- Motion lasts 120 to 200 ms, eases out and answers the hand; the layout does not move while audio plays.

## Colors

Neutral charcoal, three product accents, three state colours. Every value below is a custom property on `:root` in `tokens.css`.

### Primary (product accents)

A page sets `--accent` and `--accent-2` through its root class. With no class the Mixer pair applies.

| Root class | `--accent` | `--accent-2` | What the second accent draws |
|---|---|---|---|
| `.app.mixer` | `--mixer` #63CFE0 (aqua) | `--master` #A99CF7 | glow and fill of the EQ response, the dot of a chain chip that is acting |
| `.app.master` | `--master` #A99CF7 (violet) | `--mixer` #63CFE0 | the same |
| `.app.compose` | `--compose` #F2B45E (amber) | `--mixer` #63CFE0 | what steers: pressure, slide and pan lanes, the selection marquee, the voicing ring of the chord wheel and the dots of the notes a chord must hold, the instruments a part plays on, the mark where a dragged chord will stand |

Each accent has an `-rgb` twin (`--mixer-rgb:99,207,224`, `--master-rgb:169,156,247`, `--compose-rgb:242,180,94`) so tints are written `rgba(var(--accent-rgb),.12)`. The accent appears on: the primary button, focus rings (2 px, 2 px offset), the knob arc and pointer once moved, the switch when on, open or focused field borders, the selection highlight (32 % tint), the brand tile.

### State

| Token | Value | Meaning as built |
|---|---|---|
| `--ok` | #62D0A0 | Automatic or done: the "auto" hint under an untouched knob, the ok state pill and dot, active module chips, the loudness goal mark, the Processing side of the bypass toggle, a finished installer row |
| `--warn`, `--manual` | #E9B866 | Held by hand: a held knob with its release pill, held EQ nodes, locked items, a text button that is on. Also caution: a hot level, a warning readout, gain-reduction fills, the Original side of the bypass toggle |
| `--bad` | #EC6E6A | A module switched off (chip and tab dot), a failed installer row; in Compose a muted part or layer (its M button) and an instrument that could not be loaded |

`.app.compose` moves `--warn` to #F08D62, because that page's accent is itself amber. `--manual` is declared on `:root` as `var(--warn)`, so it does not follow that override and stays #E9B866.

**Meters turn, they do not step:** one fill for every level meter, the product's accent turning to `--warn` between `--warn-at` and `--hot-at` (by default -12 dB and -3 dB on a -60 to 0 dB scale; a limiter's hot point is its ceiling). Gain reduction is `--warn` throughout. The tokens `--meter-lo`, `--meter-mid` and `--meter-hi` remain for the installer's states and are not used by meters.

### Neutral

| Token | Value | Used for |
|---|---|---|
| `--well` | #090A0C | anything drawn from audio; number boxes; the segmented tab trough; meter tracks |
| `--bg` | #0D0E10 | page ground; the controller box of the workspace |
| `--surface` | #15171A | buttons, dropdown buttons, pills, the Compose chord panel, the lower end of the card gradient |
| `--elevated` | #1B1E22 | top of the card gradient, dropdown list, menus, module cards |
| `--raised` | #24282D | hover of a control, the active segmented tab, the switch track when off |
| `--raised-2` | #2D3238 | pressed control, slider and knob tracks, scrollbar thumb |
| `--line` / `--line-2` / `--line-3` | white at 7 % / 12 % / 20 % | card edges and inner dividers / control borders and wells / hover borders and knob ticks |
| `--text` / `--text-2` / `--text-3` | #EDEEF0 / #A8ACB3 / #868C95 | values and titles / body and control labels / uppercase labels, units, hints |
| `--ink` | #0D0E10 | text on an accent fill |

Fixed colours outside the tokens: the reference curve #8fb8f0; the EQ band colours in `editors.jsx` (#A8ACB3 for the two filters, #63CFE0, #F2B45E, #EE8DB9, #A99CF7, #62D0A0, #EBDD82); the knob cap gradient #343a41 to #1d2025; in Compose the pitch line `--pitch` #FFF1D6 and the piano keys (#d0d3d8 white, #17191c black). The parts of a Compose clip take the six band colours in the order amber, aqua, violet, pink, green, yellow (`HUES` in `compose/parts.jsx`, set as `--note-rgb` / `--part-rgb`); a selected note is its part's colour mixed 38 % towards white.

**The Two Meanings Rule.** A colour is a product accent or a state. Surfaces, borders and body text stay neutral.

## Typography

**Display Font:** Segoe UI Variable Display (falls back to Segoe UI Variable, Segoe UI, system-ui) as `--font-display`
**Body Font:** Segoe UI Variable Text (same fallbacks) as `--font`
**Mono Font:** absent. Numbers use the body face with `font-variant-numeric:tabular-nums`, set on `:root`; the `.num` class adds -0.01em tracking.

The size scale is seven steps: `--fs-1` 10, `--fs-2` 11, `--fs-3` 12, `--fs-4` 13, `--fs-5` 15, `--fs-6` 18, `--fs-7` 22 px. Root text is 12 px at line-height 1.3. Weights in use are 400, 500, 550 and 600; `b` and `strong` are 600, `em` and `i` are not italic, and `font-synthesis` is off.

### Hierarchy
- **Display** (600, 22 px, 1.15, -0.02em): the landing question and the two tool names on the Mixer landing page.
- **Headline** (600, 18 px, 1.1, -0.015em): the page `h1` (Auto Mixer, Auto Master) and the title of the automatic card.
- **Title** (600, 15 px): workspace dialog title, the Auto Compose name and position readout in its toolbar, the empty-roll heading.
- **Readout** (500, clamp 16 to 21 px by window height, -0.02em; the first cell 19 to 25 px): the numbers of the meter strip. These four roles are the only uses of the display face.
- **Body** (400, 12 px, 1.3): control text. Secondary text is 11 px; panel and popover headings are 13 px at 600.
- **Label** (600, 10 px, 0.07em, uppercase): card and deck headings. Readout labels are the same at 400; knob labels use 0.05em at 600, dropdown labels 0.06em at 400.
- **Graph text** (SVG): 10 px for axes and the hover box, 11 px for band labels. The piano key labels are 9 px, the one place below the 10 px step.

## Layout

Spacing is a six-step scale: 4, 8, 12, 16, 24, 32 px (`--s-1` to `--s-6`). Controls are 30 px high (`--control-h`); compact ones 28 px, small icon buttons 24 px.

**Auto Mixer and Auto Master** (`style.css`): a column of three rows, header, stage, deck, with 12 px gaps and 12/16/16 px padding. The stage is never smaller than its content, so a window too small scrolls. The header is three zones (`minmax(0,1fr) auto minmax(0,1fr)`), so the middle zone is centred on the window. The stage is a graph card over a six-cell meter strip, with the automatic card to the right (`clamp(256px,27vw,324px)`) spanning both rows by subgrid. The deck is a row of knobs in `auto-fit` columns of at least 88 px. The Advanced and Expert workspace is an overlay dialog: a strip of module cards over a controller box (graph 58 %, controls beside it).

**Auto Compose** (`compose.css`): three rows. The toolbar (tools, undo and redo, then the transport in the middle: play or pause, stop, position, tempo, repeat, metronome; on the right Chords, Instruments, MIDI, help; from 3.2.0 there is no MIDI chip and no bend pill, and the Listen tool stands second in the tool row). The row of parts, 34 px: a chip for each part on the left (colour dot, name, M, S, a notch for its menu, then a dashed + for a new part) and what belongs to the clip on the right (time signature, grid, pitch snap, key, scale); between the word "Parts" and the chips, a 24 px icon button that shows or hides the parts lane. The work area: the piano roll (58 px keyboard column, 24 px ruler with the aqua start marker and the amber flag at the end of the clip; under the ruler, when it is shown, the parts lane, 15 px a part, one block per part in the part's colour; and under that, once the roll holds chords, the 22 px chord line, which names the chords the notes make) with a column of nine note tools on its right edge, starting 12 px under those rows, and the zoom box under them; under the roll the expression panel (a 26 px row of five lane tabs, the fifth named after the controller it draws, with a dropdown for that controller while it is open, and the hint line, then the lane, 72 px, draggable from 44 to 220 px); on the right, when it is open, the side column of 320 px: the instrument rack and, when it is docked, the chord panel (two tabs when both are there). There is no inspector: a note is edited on the note. MIDI out, help (two pages: what the hands do; settings and keys) and the scale editor are popovers over the roll (316, 404 and 340 px); the wave of a drawn LFO has one on the left (290 px), clear of the others. The chord panel floats over the roll by default (340 px wide, 8 px from the top, moved by its head, folded to its head) and can be docked from 1261 px of window width.

### Responsive rules (every breakpoint in the CSS)

| Condition | What gives way |
|---|---|
| Mixer/Master height ≤ 760 | deck knobs 64 px |
| height ≤ 660 | gaps and paddings drop one step; deck knobs 54 px; readout notes, subtitle and loudness key hidden; primary button 36 px |
| height ≤ 580 (or ≤ 620 when width ≤ 860) | the compact page: header, paddings and card gaps shrink, knobs are 44 px, the primary button 32 px, the workspace button keeps only its name, knob hints go; nothing scrolls at 640×520 |
| width ≤ 1000 / 900 | bypass toggle loses its "A/B" tag / deck note hidden, the vocal/instrument tabs narrow to 150 px |
| width ≤ 860 | subtitle hidden; legend keeps only the signal entry; meter strip folds to three by two |
| width ≤ 720 | the stage keeps its two columns (card column 236 px, knob columns down to 60 px); a held knob's release pill is icon only; bypass toggle becomes icon only |
| width ≤ 700 | landing halves stack; vocal/instrument tabs become icons (44 px); the snapshots A/B/C stay |
| Workspace width ≤ 1200 / 1000 / 760 | graph 54 % / graph 50 %, live meter and card hints hidden, matrix knobs shrink / body stacks with a 190 px graph and scrolls |
| Workspace height ≤ 780 / 700 / 640 | small knobs shrink / large knobs shrink, hints and the reason line hidden / row and column titles hidden |
| Compose width < 1400 / ≤ 1260 / < 1100 / ≤ 1060 / 940 / 840 (classes `mw1399` … `mw840` on the page's root, see below) | in turn: the product name goes; the MIDI chip keeps its grip, the scale dropdown narrows, the side column is 288 px and the chord panel can only float; the side column is 264 px, Chords and Instruments keep their icons and the transport's status line goes; the help button and the word "Parts" go; the history group goes, the side column is 248 px and the tempo box loses its unit; the mark, the MIDI chip, the snap button and the hint line go |
| Compose height ≤ 760 / 640 / 560 / 520 (classes `mh760` … `mh520`) | the wheel's list shows three chords; lists show three rows and the rack's layers close up; lane 44 px, note tools 24 px high, two rows, parts row 30 px; one row and the panel's links go. The chord wheel itself is never drawn smaller than 300 px (its smallest text would fall under 10 px): in a low window its panel scrolls, and the list view fits |
| Container queries | the meter strip sets its numbers to 16 px when it is at most 560 px wide; the loudness scale hides its key below 68 px of available height and itself below 50 px (shown whole or not at all) |

**The size of the Auto Compose page** is a setting (90, 100, 110, 125, 150 %): CSS `zoom` on the page's root. Two things follow. A length measured on screen (a pointer position, a rectangle) is divided by the size before it is used as a length of the page (`local()` in `compose/settings.js`); and what a narrower or lower window hides cannot be a media query, because the window has not changed: the page sets the classes above from the window divided by the size, so 1280 px at 125 % gives way exactly as 1024 px does. The dropdown's list, which lives outside the root, takes the root's zoom and counts its place in its own lengths.

**The Still Page Rule.** Nothing changes size or place while audio plays. Cells keep their lines whether or not they have content; legend entries dim in place.

## Elevation & Depth

Depth is mostly tonal: darker means deeper (well), lighter means nearer the hand (raised). Two shadows exist. Cards combine a 1 px hairline, a gradient from `--elevated` to `--surface` over the first 140 px, and `--shadow-1`.

- **`--shadow-1`** (`inset 0 1px 0 rgba(255,255,255,.04), 0 1px 2px rgba(0,0,0,.4)`): cards and the active segmented tab.
- **`--shadow-2`** (`0 18px 44px rgba(0,0,0,.55), 0 3px 8px rgba(0,0,0,.4)`): things that float: dropdown list, context menu, workspace dialog, the landing frame.
- One-off shadows: primary button (`inset 0 1px 0 rgba(255,255,255,.28), 0 4px 12px rgba(0,0,0,.35)`), Compose zoom box (`0 6px 16px rgba(0,0,0,.5)`). The workspace scrim is `rgba(5,6,7,.72)`.

## Shapes

Radii: 4 px (`--r-1`: list items, small buttons), 6 px (`--r-2`: controls, wells), 10 px (`--r-3`: cards, menus, the brand tile), 14 px (`--r-4`: dialog, landing frame), pill (`--r-pill`: chips, switch, scrollbar). The segmented trough is `--r-2` + 2 px. Borders are always 1 px hairlines. Knobs, status dots and the play button are circles. Drawn marks use round caps and joins.

## Components

All shared controls are defined once in `controls.css` and `components.jsx`. Each is bound to a real parameter or measurement.

- **Primary button** (one per page): full width, 40 px, 13 px/600, `--ink` text on a gradient from the accent mixed 8 % toward white down to the accent. Hover brightens 7 %, press darkens 6 %, disabled 40 %.
- **Text button / icon button**: `--surface` with a `--line-2` border, 28 px high / 30 px square. Hover `--raised` and `--line-3`; press `--raised-2`. An icon button that is on takes the accent; a text button that is on takes `--warn` (it marks a hold). Disabled buttons are 38 % opaque. **Text link**: accent, underlined.
- **Segmented tabs** (`role=tablist`, arrow keys): a `--well` trough with 24 px tabs; the active tab is `--raised` with `--shadow-1`. Variants: `sub` (separate 26 px buttons, active = accent border and 12 % tint), `snapshots` (600 weight letters), `kinds` (Mixer vocal/instrument, 168 px tabs, active = accent tint and border), `stands` (Mixer: what the instance stands on, one track, a group, the whole song; three 30 px icon tabs beside the kinds, named in their tips; for the whole song the kinds give way to one accent-tinted label), `tools` (Compose, active = solid accent with ink). A tab dot is green (active), amber (locked or manual), red (off).
- **Dropdown**: a custom listbox portalled to the body. 30 px button (compact 28 px); open turns the border to the accent and rotates the chevron. The list sits on `--elevated` with `--shadow-2`, at least 180 px wide, at most 280 px high, and opens upward when there is no room below. Arrow keys, Home/End, type-ahead.
- **Switch** (`role=switch`): 30 by 18 px pill with a 10 px thumb. Off: `--raised` track, `--text-3` thumb. On: accent at 28 % with a 60 % accent border, accent thumb moved 12 px.
- **Slider**: 4 px `--raised-2` track, 14 px accent thumb with a 2 px `--surface` ring.
- **Number field**: label above a 28 px `--well` box; border goes to the accent on focus; the unit is 10 px `--text-3`.
- **Rotary knob**: a flat graphite cap with a 1 px top-lit rim, a 2.2 px pointer, a 2.6 px track over a 270 degree sweep with 11 ticks. Sizes s/m/l/xl draw at 52/64/80/132 px. Drag vertically (200 px is the full range, Shift is five times finer); arrow keys step 1/40; Enter or double-click types a value; Delete or Alt+double-click resets; the wheel acts only on a focused knob.

| Knob state | Look |
|---|---|
| auto (at its default, not held) | no arc, a small `--text-3` dot at the zero position, light pointer, green "auto" pill below |
| changed | accent arc from zero (centre on a bipolar range) to the value, accent pointer |
| held | arc, pointer and value in `--manual`; an amber release pill ("auto" plus the automatic value) returns it |
| locked | 70 % opacity, lock glyph in `--warn` over the cap, "locked" pill, not operable |
| disabled | 40 % opacity |

- **Chips**: chip (20 px pill; ok and warn variants), pill (4 px radius, accent text and border), module chip (18 px, uppercase; active green, locked or manual amber, off red), chain chip (22 px, on `--well`; its dot lights in `--accent-2` while the module acts, the chip never changes size), state pill (22 px; ok, busy, hold) and a 7 px status dot.
- **Meters** (one family, `.meter-track` / `.meter-fill` / `.meter-hold` / `.meter-scale` in `controls.css`): a track in the well colour with a hairline, a smooth fill in the accent that turns to `--warn` near the top, a 2 px peak-hold mark (held 1.5 s, then falling 12 dB/s, never below the level), and a scale with its marks at their true positions. Used as the 6 px level meter of the main page, the 10 px meters of the level and limiter panels, and the gain-reduction meter (amber, from the left or from the top). The loudness scale (`LoudnessScale`): short-term loudness as the same fill, integrated loudness as a 2 px `--text` line, the goal as a 2 px `--ok` line with a flag, and above the bar the last 30 seconds of short-term loudness as one path on the same axis (newest at the bar; an unmeasured stretch is a gap). In a short card it sheds its key, then its history, then becomes one row; it never disappears.
- **Blocks in time** (Compose): the chord line and the parts lane are rows of absolutely placed blocks over the roll's own time axis. A chord block is `--elevated` with a `--line-2` border (chosen: accent border and 16 % tint; no longer matching its notes: dashed, name in `--warn`). A part block is the part's colour at 16 % with a 50 % border (the part that is edited: 32 % and a full border, 600 weight); a part that repeats carries a 1 px tick of its colour where every repeat begins (an element per repeat, not a striped fill). Both are pressed to choose, dragged to move, and have a 7 px strip on their right edge that sets a length.
- **Step toggles** (Compose: the notes of a scale, the intervals of a chord): 24 px cells in a grid, `--well`; on = aqua border and 16 % tint; the key note is amber and cannot be switched off.
- **Hear button** (Compose): a 26 px square in front of a suggested chord, `--well` with a speaker glyph in `--text-3`; hover aqua. It plays; the row beside it adds.
- **Key cells** (Compose settings): 26 px rows, the action left, its key right in 600 weight; a changed key is aqua; the cell that waits for a key has an aqua border and shows an ellipsis.
- **Wells**: the graph, level, limiter and stereo panels, the piano roll, the installer's folder box. `--well` background, `--line-2` border, `--r-2`.
- **Cards**: `--r-3`, `--line` border, gradient and `--shadow-1` as above; the heading is a Label. The automatic card adds an accent tint (7 %) and takes a green or amber border with its state.
- **Product marks**: three glyphs on a 20-unit grid in one 2 px round stroke, coloured by `currentColor`. Mixer: five levels. Master: four levels under a ceiling line. Compose: a curve between two filled dots. In the pages each sits in a 34 px tile (28 px small) tinted with the accent.

### Signature: one lit line in a well
- **Auto Mixer**: the EQ response, 2 px in `--text`, with a 7 px `--accent-2` underlay at 20 % opacity, over the input and output spectra.
- **Auto Master**: the same response on the tonal balance graph, and the loudness scale: integrated loudness as a 2 px `--text` line against the goal as a 2 px `--ok` line, short-term loudness as an accent bar behind them.
- **Auto Compose**: the pitch line of a bent note, 2 px in `--pitch` #FFF1D6, running through its amber ribbon.
  - On the selected note only: its curve handles (a hairline in `--pitch` to an 8 px diamond) and its LFO. The LFO is the product's amber where it is the sound (a dashed rail to pull it from, then the crest line with its depth readout and depth points) and the suite's aqua (`--accent-2`) where it is control (the post and box for the number of cycles, the two posts of the run). The same split holds under the roll: velocity stems are amber, pressure, slide and pan lines are aqua.
  - Under the first selected note: five 27 by 20 px bend buttons (slide in, bend, slide out, vibrato, straight), each a small drawing of its line in `--pitch` on `--elevated`. In the toolbar, the MIDI chip (a grip and the word MIDI, accent border) is the one thing that is dragged out of the window; it shows only its grip under 1260 px.
  - Chord notes written by the chord panel are the ribbon colour mixed 28 % towards grey, so a melody drawn by hand stays in front of them.
  - Other parts, and what a part that repeats plays again, are the same ribbons at 26 %, 16 % and (silent parts) 9 % of their colour, without a pitch line: there to be seen and pressed, not in the way.
  - The chord line: one 17 px block per chord on `--elevated`, as long as the chord lasts (name at 11 px, numeral at 10 px); the chosen one has the accent border and tint, a chord whose notes in the roll no longer make it is dashed with its name in `--warn`, and a 2 px aqua mark shows where a chord that is being moved or carried will stand.
  - The chord wheel (`wheel.jsx`, an SVG on a 320-unit grid, drawn at 240 to 276 px; rebuilt in 3.2.0 with two rings in place of four): the ring of roots in fifths with the key note at the top (in-key roots on `--raised` with their numeral, the chosen root solid amber with ink text, roots that are notes of the chord tinted amber so the chord can be read on the ring), the ring of twelve kinds (the chosen kind amber-tinted; the other kinds are in a dropdown under the wheel), and the hub: the chord's name in the display face, its notes under it, its numeral above. Every label lies inside its field: a field is sized for its longest label ("maj7", "add9"), not the label squeezed to the field. Roots and kinds that cannot hold the given notes are at 24 %. A press plays, a drag carries; nothing on the wheel writes.
  - The chord panel around the wheel is a palette, top to bottom: a head (title with the key, dock, fold, close), the wheel, one line of help, a row (kind, length, a 30 px button that opens Voicing), then two wells that scroll. The first holds every chord that fits the selected notes, the second what could follow (a three-way choice at its head: Close, Usual, Surprising). Chords in a well are tiles, three to a row, 38 px: the name in `--fs-4` 600, the numeral right-aligned in `--text-3`, one short reason under it (never cut off: reasons are written to fit, twelve characters or so). The best candidate has an accent border at 55 %; the tile of the chord on the wheel is amber-tinted. Under the wells a phrase of four as one draggable strip, and a link to the user's own chords. Nothing in the panel adds to the clip except a drag.
  - Notes (3.2.1): a rounded tube in the part's colour, after MIDISketch's notes. From the bottom: a shade (black at 55 %, 2 px down), a dark edge 2 px wider than the tube, the tube (opacity 62 to 100 % by velocity), a light line along its top (white at 20 %, a sixth of the tube's width). The tube's line is pulled in by half its width at both ends so the round ends sit on the note's start and end. Selected: the tube mixed 18 % towards white, a 1.75 px light rim, the shade 3 px down. No line through the middle. Motion: added, the note scales in from its start (from 80 % by 45 %, 200 ms, `--ease`) and a ring in its colour opens once at the attack (300 ms); deleted, it folds to 12 % of its height and fades (180 ms) while up to ten sparks of 1 to 2.5 px fly 6 to 16 px off it (300 ms, up to 50 ms apart). Nothing moves for a clip the plugin hands over, nor for a note that covers where another was (split, join, chop, copy in place). Reduced motion: no motion and no leftover marks. A vibrato (3.2.2) is drawn on the note with its depth line in the part's accent and a dashed mirror of it below at 60 %, as MIDISketch draws one; its speed strip above is 28 px high, a dotted middle line for the speed as set, a sixteenth of it at the bottom and sixteen times at the top, with points at both ends of the run.
  - The instrument rack: every layer is a box of one size (`--surface`, hairline, `--r-3`): a 34 px square in the maker's tint with its initials (the piano: its icon), a 9 px dot on its corner (accent; grey when muted), the name in `--fs-4` 600 and one line under it, M, S, the instrument's window, and the level drawn behind the volume. Opened, the box is `--raised` and its settings stand under a hairline in the same box (no box in a box): Side, Transpose, "Notes bend", Bend range, the line that says how it bends, Output, figures, actions. Choosing an instrument is a sheet over the rack: a search field, then one 58 px box per maker (a 38 px tinted square with its initials, the maker, how many instruments and of what kinds, a chevron). An opened maker's box takes a tint of its colour and its instruments stand under it, indented 12 px, one 80 px box to a row: a 42 px square with the instrument's initials, the name (600, `--fs-4`), tags for its kinds and channels, then version, date installed and file in `--text-3` with tabular figures, and a + that lights in the maker's colour on hover. Groups open on a click, all at once while searching, and stay open the next time; the list items arrive 30 ms apart (180 ms each).
  - The parts: 24 px chips on `--well`; the part that is edited has its own colour as border and 12 % tint; a silent part's dot is hollow and its name at half strength. A part's menu holds its colour (six 18 px swatches), its repeat, the instruments it plays on (pills, aqua when chosen), and four actions.
  - A chord in the hand (dragged out of the wheel or a list) is a small card at the pointer with its name and where it would go; over the roll its notes are outlined where they would fall.
- **Installer**: a 2 px line under each plugin row that fills in the product's accent, then turns green (done) or red (failed).

### Motion
- Tokens: `--t-fast` .12s, `--t-med` .2s, `--ease` cubic-bezier(.2,.8,.2,1). Buttons transition colour, border, shadow and opacity in `--t-fast`; the switch in `--t-med`.
- Entrances, each once and in answer to a click: lists and menus fade and drop 4 px (`--t-fast`); the workspace fades and rises 6 px (`--t-med`); Compose's popovers and tool choices fade and drop 4 px (`--t-fast`); the floating chord panel fades, drops 6 px and grows from 98 % (`--t-med`).
- The chord wheel is the one place where motion is authored, all of it in answer to the hand: when the panel opens the rings arrive from the outside in (opacity and scale from 88 %, 320 ms; the kinds turn in over 300 ms and the hub follows 90 ms after the roots); a change of key turns the ring of roots the short way round in 500 ms while every label stays upright; roots and kinds that can no longer hold the given notes fade to 24 % in `--t-med`. Nothing on the wheel moves by itself.
- What moves without the hand, as built: meters and the loudness scale (linear, 60 to 200 ms), chain chip dots (.35s colour), the Compose playhead and the meters of its rack, the dot of an instrument that is loading (1.4 s pulse), and during analysis the busy dot (1.4 s pulse) and the progress bar (1.6 s slide when indeterminate).
- `prefers-reduced-motion: reduce` removes every animation and transition.

## Do's and Don'ts

### Do:
- **Do** take every colour, size, radius and duration from `tokens.css`; write tints as `rgba(var(--accent-rgb),a)`.
- **Do** put anything measured from audio in a well, and draw the product's subject as its brightest line.
- **Do** keep a cell's height fixed whether or not it has content, and dim instead of removing.
- **Do** use green for automatic, amber for held by hand, red for off or failed, and nothing else for those meanings.
- **Do** use the display face only for titles and readout numbers.

### Don't:
- **Don't** add glowing knobs, coloured gradient panels or neon on black; that is the look this system refuses.
- **Don't** use a product accent to signal state, or a state colour as decoration.
- **Don't** animate anything that is not a meter or an answer to a click, key or drag.
- **Don't** restyle a shared control inside a page stylesheet; pages arrange, the system draws.
- **Don't** set text below 10 px.

## Installer

`installer/Installer.cs` is WPF and cannot read CSS, so it repeats the values: brushes in the XAML resources, the three accents and the three mark paths in `class Theme`.

| Installer | Value | Token it mirrors |
|---|---|---|
| Window ground, primary button text | #0D0E10 | `--bg`, `--ink` |
| `Surface`, `Raised`, `Well`; header tile; pressed quiet button | #15171A, #24282D, #090A0C; #1B1E22; #2D3238 | `--surface`, `--raised`, `--well`; `--elevated`; `--raised-2` |
| `Line`, `Line2`, `Line3` | #12FFFFFF, #1FFFFFFF, #33FFFFFF | `--line`, `--line-2`, `--line-3` |
| `Text`, `Text2`, `Text3` | #EDEEF0, #A8ACB3, #868C95 | `--text`, `--text-2`, `--text-3` |
| `Ok`, `Warn`, `Bad` | #62D0A0, #E9B866, #EC6E6A | `--ok`, `--warn`, `--bad` |
| `Theme.Mixer`, `Master`, `Compose`; `Theme.MixerMark`, `MasterMark`, `ComposeMark` + `ComposeDots` | #63CFE0, #A99CF7, #F2B45E; path data | the three accents; `ProductMark` in `components.jsx` |
| Fonts | Segoe UI Variable Text; title in Segoe UI Variable Display | `--font`, `--font-display` |

Where the installer differs: it belongs to no product, so its primary button is light (#EDEEF0, hover #FFFFFF, pressed #C9CCD1) and its focus ring is always #63CFE0. Its sizes are its own: text 21, 15, 14, 13, 12.5 and 11.5; radii 14, 11, 10 and 8; switch 38 by 22 with a 14 px thumb; window edge white at 14 % (#24FFFFFF). Its motion is cubic ease-out at 160 ms (switch), 180 ms (the window's one fade-in), 220 ms (row line completing) and 320 ms (tick). The window is 760 wide (520 at least, never wider than the work area) and as tall as its content.

## How to Extend

1. **A new token** goes in the `:root` block of `tokens.css`, in the group it belongs to (surfaces, hairlines, text, accents, states, meter ramp, shape, type, depth, motion). A colour used in tints also needs its `-rgb` twin. A per-product value goes in the `.app.<product>` line.
2. **Change the installer in the same edit.** If the token has a counterpart in `Installer.cs` (the table above), update the XAML brush or literal and `class Theme` together with `tokens.css`. Hex values in the XAML are written per use as well as in the resources, so search the file for the old value.
3. **A new shared control** goes in `controls.css` (look) and `components.jsx` (behaviour), once. A changed product mark is changed in both `ProductMark` and `Theme`. After either, regenerate `.impeccable/design.json` with this file.
4. **Pages add layout only.** `style.css` and `compose.css` import the system and arrange it: grids, sizes, what gives way at a breakpoint. A page-local value (such as Compose's `--pitch`) is declared on the page root and stays in that file.
5. **A new breakpoint** follows the existing order: height first (paddings and knobs shrink, then notes go), then width (side column narrows, the header sheds, the meters fold, the stage stacks).
