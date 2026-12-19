# Auto Audio: project status

Product 3.2.2 (development alpha) · 19 December 2026 · state schema 7 · decision rules 18 · DSP revision 17 · session protocol 7 · UI bridge 7

This file is the single place that says what is done, what is not, and what was actually run.
Details of every change are in [AutoAudio/CHANGELOG.md](AutoAudio/CHANGELOG.md); the full test
record is in [AutoAudio/docs/VALIDATION.md](AutoAudio/docs/VALIDATION.md); the design system is in
[DESIGN.md](DESIGN.md).

The brief for 3.0.0 is the conversation saved as
[Redesign Auto Compose Instrument VST.html](Redesign%20Auto%20Compose%20Instrument%20VST.html): the
owner's own description, a first development prompt, and a revised one ("Final revised AutoAudio
development prompt"). The hand-drawn sketch it refers to was not saved with the page; the layout
was built from its description there (the roll in the middle, the instrument rack as a column on the
right, a large chord wheel lying over the right side, the lanes at the bottom, the transport at the top).

## Completed in 3.2.2

From the owner's report after trying 3.2.1 in Fender Studio Pro, with a MIDISketch screenshot of a
vibrato that grows to more than an octave.

| Reported | What 3.2.2 does |
|---|---|
| A vibrato should extend to the maximum, in any direction, as in MIDISketch | Its depth points were a share (0 to 1) of the depth it started with, so it could never grow past that. They now go as far as they are pulled (up to 96 times the depth, within the clip's 48 semitones) and below the middle, where the wave turns over. A dashed mirror line, as in MIDISketch. Its speed runs from a sixteenth to sixteen times. Found on the way: the plugin never read the speed line, so a speed drawn in 3.2.0 or 3.2.1 was seen but not heard; it is played now. |
| Moving a point moved the whole line | Two causes. The first point in the speed strip set the speed everywhere, so moving it lifted the whole line; it now comes with a point at each end, and only the point that is dragged moves. A drag on the line of a bent note moved the stretch between two points; a press near a pitch point now takes that point alone, and elsewhere the whole note moves. |
| Dragged MIDI did not have the same structure in the DAW | Seen in the owner's screenshot: an E5 that glides into a G5 arrived as one long E5, because the file joined glides into one note as playback does. Files now hold every note as drawn. Also, on one channel the pitch wheel followed the note struck last, so a chord held under a gliding melody took the glide out of the file; a note that bends is now followed first. |

What a MIDI file can and cannot carry: the notes (pitch, start, length, velocity) arrive exactly as
drawn; a glide is pitch-bend data on the track, which a DAW shows in its controller lane, not in its
piano roll; and notes that sound together on one channel share one bend.

## Completed in 3.2.1

Asked for after 3.2.0: notes redrawn after MIDISketch's, with "minimal animations" when a note is
added and deleted; the rack with "uniform box sizes", the instruments grouped so that "all waves
plugins could be shown in a category", and inside a group "one instrument box per each row … a
slightly bigger box having sufficient info".

| Asked for | What 3.2.1 does |
|---|---|
| Notes redrawn after MIDISketch | A note is a rounded tube in its part's colour, with a dark edge, a shade under it and a light line along its top; its round ends sit exactly on its start and end. A selected note is lighter with a light rim. The second line through every note is gone. |
| An animation when a note is added | It grows out of where it starts in 200 ms, and a ring opens once at its attack. |
| An animation when a note is deleted | It folds to a line and fades in 180 ms while a few sparks of its colour fly off it (when one to three notes go at once; more go without sparks). |
| Instruments in the rack as boxes of one size | Every instrument is a box of one size with its maker's initials in a tinted square; opened, its settings stand in the same box. |
| Waves (and every maker) as a category | "Add an instrument" shows one box per maker with how many instruments it has. A box opens to its instruments. |
| One instrument per row, bigger, with enough information | 80 px boxes of one size: the name, tags for its kind and channels, its version, when it was installed, its file, and "In the rack" when it is loaded. The plugin now reads version and categories from each VST3 file. |

Kept short on purpose: both animations are well under a third of a second, because notes are added and deleted many times in a session. Nothing moves when the plugin hands over a clip, nor for a note that is split, joined, chopped or copied in place. With "reduce motion" on in Windows nothing moves.


3.2.0 answers the owner's seven observations after trying 3.0.0 in the DAW (19 December 2026, with
the screenshots in `screenshots/Auto Compose Screenshots` and `screenshots/MIDI Sketch Screenshots`),
and builds the three things 3.1.0 had left. Every row is built and covered by automated tests; none
of it has been listened to or tried in a DAW (see Pending).

### The seven observations

| # | Observation | What 3.2.0 does |
|---|---|---|
| 1 | MIDI dragged to the DAW arrived as several layers with one note each; no MIDI button wanted, the notes themselves should be dragged | The MIDI chip and its button are gone. Selected notes are dragged out of the window onto a track (Ctrl + A selects all notes of the part); a part is dragged out by its chip or its block (Shift: every part). The cause of the layers was found: the clip was set to one channel per note, and the DAW made a track per channel. The file is now always one track on one channel, whatever the clip is set to, with the notes, their lengths, velocities and bends as they stand in the roll. Limit: in one channel, notes that sound together share one bend (the last one's), because that is all a MIDI channel can carry. |
| 2 | An opened instrument did not look good; "Add an instrument" showed effects too | An opened layer is a card in the middle of the rack column with its settings in two aligned columns. The list shows instruments only (each VST3 file is asked what it holds; effects are left out), as cards two to a row with a mark, the name and the maker. A file that holds several instruments (the Waves shell) shows each of them. The first reading of the VST3 folder took 28 s on this machine and is kept; after that the list opens at once. |
| 3 | A bend joined to the next note should merge with it and sound legato | "Glides join notes" (on by default, in the MIDI panel): a note that glides to the pitch of the note that follows it at once is played on as that note, with no new attack, and a small tie is drawn where they join. A note struck again on the same pitch without a glide is still struck. Two further causes of bends that sounded wrong were found and repaired: a loaded instrument was told a range of two semitones however wide the clip bent (the range of a layer is now "Auto" and follows the clip), and nothing checked whether the instrument obeys the range it is told (it is now measured; see the table of instruments below). |
| 4 | Things MIDISketch has and Auto Compose lacked | Built: the depth of a vibrato pulled at either end, so it grows or dies away (the "narrowing at one point"); a strip over the vibrato with break points for its speed over time; an arrow after a selected note that carries the note on to another pitch without a new attack; several pitch points selected with Ctrl + right-drag and moved or deleted together; a middle-click that curves or straightens a stretch; Ctrl + R for the ramp choices; a drag in the ruler that marks a stretch to repeat; "New clip"; page sizes of 175 and 200 %. The full comparison is in the next table. |
| 5 | The chord window was confusing: five chords shown of many, chords added by themselves, "Any notes" starting over, text outside the wheel's fields | The panel is a palette. Pressing a chord only plays it; nothing is written until a chord is dragged into the roll or onto the chord line. With notes selected, every chord that holds them is in a box that scrolls; under it, in a second box, what could follow the chord before (three choices: Close, Usual, Surprising). The wheel has two rings (twelve roots inside, twelve kinds outside; the other kinds are in a list) and every label lies inside its field. The separate progression with its buttons (start, fill, replace, save) is gone: the chord line over the roll simply shows the chords the roll holds, so what is seen is what plays, and what comes next continues from them. |
| 6 | Complicated information should be kept off the page | The layer of an instrument says in one line how its notes bend and whether anything needs doing; key and velocity ranges are behind a link. The MIDI panel shows three buttons and two switches; what the host is sent is behind a link. The help is in six short tabs and one for the settings. The bend pill, the MIDI chip, the progression buttons and the third ring of the wheel were removed; voicing is behind one button. |
| 7 | A Listen tool beside the pencil | Built (key H). A press in the roll draws a line and plays every note that sounds there, with the name of the chord beside it; dragging moves along the clip; a press on a note plays that note alone. Nothing is changed by listening. |

### What 3.1.0 had left

| Left open in 3.1.0 | What 3.2.0 does |
|---|---|
| An LFO speed envelope | The speed strip of observation 4. |
| Several controller lanes at once | A clip can draw up to four controllers per note. The lane shows one; when it is turned to another, what was drawn stays with the notes and goes on sounding, and a dot in the list marks the controllers that hold lines. One lane is visible at a time. |
| A signature change inside a clip | The signature chosen in the list holds from the bar the start marker stands in (in bar 1: for the whole clip). The ruler shows where it changes; a right-click on that mark takes the change away. Bars, the position, the metronome, the MIDI file and what loaded instruments are told follow it. |
| The same part in two places without a copy | Ctrl + drag on a block in the Parts lane stands the part there as well: a block with a dashed edge that plays what the part plays, and changes when the part is changed. It is moved by a drag, taken away by a right-click, and written out as notes of its own from the part's menu. |
| Audition on hover | Not built as hover: the Listen tool of observation 7 does this on a press. |

### Against the MIDISketch help, line by line

| MIDISketch | Auto Compose 3.2.0 |
|---|---|
| Click to place a note | Same |
| Right-click = context menu | Different by the owner's brief: right-click deletes the note; the menu is the "…" button under a selected note |
| Double-click for pitch points | Same |
| Ctrl = pitch desnap; Alt = free time | Same |
| Shift + drag = set length | Different: keep dragging after the click for the length; Shift + drag takes a copy |
| Ctrl + drag to highlight; Ctrl + A; Shift + click | Same |
| Esc = stop all notes | Same |
| Drag pitch points; Alt + drag handle = bezier | Same |
| L = quick LFO, Ctrl + L = editor | L and Ctrl + L both put the vibrato on the note, where it is edited in place (depth, speed strip, shape, ends) |
| Delete = remove points | Same, from 3.2.0 also for several selected points |
| Mid / Alt + click = curve | Middle-click curves or straightens a stretch (new). Alt + click puts a point; Alt + drag curves |
| J = join notes/points | J joins notes |
| R = quick ramp, Ctrl + R = editor | R ramps; Ctrl + R opens the ramp's choices (new) |
| Hold + drag = whole note | Same (hold still for a third of a second on a bent note) |
| Ctrl + B = duplicate at end; Ctrl + C / V; Shift + drag = duplicate | Same |
| Highlight top bar = loop | Same (new): a drag in the ruler |
| Ctrl + right-drag = select points | Same (new) |
| Scroll = pan horizontally | Different: the wheel scrolls up and down, Shift + wheel sideways |
| Ctrl + scroll, Alt + scroll = zoom; middle-drag = pan; Z = fit; F = follow | Same |
| Load a VST3; pick an MPE synth; bend range 48 | The rack; whether an instrument bends note by note is measured, and the range is set by itself |
| Space = play/stop your DAW | Not possible: a VST3 plugin cannot start the host. Space plays the plugin's own transport while the host is stopped |
| Velocity in the bottom panel | Same, with pressure, slide, pan and a controller |
| Param strip maps CCs | Not built. The controller lane draws up to four controllers per note |
| Drag + drop file icon = MIDI | Replaced at the owner's request: the notes or a part are dragged out |
| File > New Workspace | "New clip" in the MIDI panel (new) |
| Starting bar sets offset | Not built: with the host running, the clip lies from the host's bar 1. The start marker is for the plugin's own Play |
| V P E C B S tool keys; Shift + Up/Down; Ctrl + Z / Y; ? = shortcuts | Same |
| The arrow after a note; the vibrato's two depth ends; the speed line with break points | Built (observation 4) |
| Sizes 100 to 200 % | 90 to 200 % |
| Dark / Light | Dark only |
| Help shown on startup | An empty clip shows four hints instead |
| Trackpad: two-finger pan, pinch zoom | Should work as wheel events; not tried on a trackpad |

### Removed in 3.2.0

- The MIDI chip, the "drag MIDI" button of a part, the bend pill in the toolbar.
- The progression as a thing of its own: start, fill, replace, complete, save and load of progressions,
  and writing a phrase straight into the clip. A phrase of four is still offered, to be dragged.
  A clip saved with a progression opens with its notes unchanged; the progression itself is no longer shown.
- The third ring of the chord wheel and its paging; "Any notes" as a mode.

Found and repaired on the way:

- A note that began exactly where the plugin's own transport turned round was played one sample early.
- A part's block, and a chord dropped on the chord line, assumed bars of one length; they follow the bar lines that are there.

## Completed in 3.1.0

3.1.0 is the answer to "implement all the gaps": the things the check of 3.0.0 against the brief
found missing or built short. Every row below is built and covered by automated tests; none of it
has been listened to or tried in a DAW (see Pending).

| Gap found in 3.0.0 | What 3.1.0 does |
|---|---|
| No pause; the clip always started at bar 1 | The play button plays, pauses and goes on (Space); Stop is its own button (Shift + Space). A click in the ruler sets a start marker: Play begins there, and a clip that runs goes there at once. The flag at the end of the ruler is dragged for where the clip ends. |
| A bend was silent while it was dragged | Dragging an end, a point or a stretch of a pitch line sounds the note at the pitch the handle is at (through the rack, and as note and pitch wheel for the host). Not while the clip plays. It can be switched off. |
| The wheel's inversion, voicing and octave applied only to a chord dragged into the roll | A chord added from the wheel is written as the third ring is set, and with a chord of the progression chosen the ring changes that chord at once. Root position, close and no octave still means "next to the chord before it". The chord line names an inversion (C/E). |
| A suggested chord was added by the press that played it | Every suggestion has a small button that plays it where it would stand, without adding it; in the list view a right-click on any chord does the same. |
| Memory per instrument was not shown | What loading an instrument took is shown under its processor share ("about … MB"). Instruments are loaded one after another so that the figure belongs to one. |
| No random variation of velocity and timing; no swing | A ninth note tool, Vary: small differences in loudness and timing from note to note. Quantize has swing (54 to 66 %). |
| Patterns could not be moved, split or joined as blocks | A parts lane over the roll: one block per part. A drag moves the part in time with its notes (Shift: a copy), the right edge pulled out repeats it up to there, the Cut tool splits it at a bar, the part's menu joins two parts, splits one at the start marker and writes repeats out as notes. |
| Four beats to a bar | One time signature per clip, from 2/4 to 12/8: ruler, grid, bar snap, position, chord and repeat lengths, metronome, the MIDI file, and what loaded instruments are told. |
| One stereo output | Eight stereo outputs; a layer of the rack is sent to one of them and stays on the main one while the host has not switched that output on (the layer says so). |
| The user had to know whether an instrument has MPE on | An instrument is listened to: when it is added, and on request, the plugin plays it two notes where nobody hears them, one bent up a fifth on its own channel, and measures whether both pitches sound. The layer says what was heard; a new instrument that bends note by note is set to MPE by itself. |
| 19 scales and 33 chord kinds, fixed | Scales of the user's own ("Your scales…" at the end of the list) and chords of the user's own ("Your chords" in the chord panel), kept for every project; a clip that uses one carries it along. |
| No drawn LFO shapes, no further controller lane | A fifth LFO shape drawn in sixteen steps. A fifth lane that draws one more controller per note (ten to choose from: modulation wheel, expression, breath and others). |
| No shortcut customisation, no size setting | In the help panel, "Settings and keys": the size of the page (90 to 150 %) and the keys of the eighteen actions that have a single key. Kept in a file of the user's, the same in every project. |

Found and repaired on the way:

- A layer played through its pitch wheel was left bent when playback stopped in the middle of a
  bend (a key played next sounded out of tune). The bend now goes back.
- Auto Compose loaded as an instrument inside another Auto Compose ignored the bend range it was
  told and bent two semitones at most. It keeps to the range now.
- The audio thread waited for an instrument that was busy on the message thread. It passes it by.

## Completed in 3.0.0

| Area | What was done |
|---|---|
| Auto Compose is an instrument | A VST3 instrument with a stereo output and no input. It makes sound by itself, takes MIDI in (a keyboard plays its instruments) and still sends its clip to the host as MIDI where the host takes MIDI from an instrument. |
| Its own piano | A piano built into the plugin (no samples, no files): it sounds the moment a note is drawn, 32 voices, soft notes duller than hard ones, every note bending on its own. It is the sound of a new instance. |
| Instrument rack | Up to eight layers that play the clip together: the piano and VST3 instruments of the user's, loaded inside the plugin. Per layer: level, side, mute, solo, keys, velocities, transposition, the instrument's own window, replace, remove, level meter, processor share. Saved with the project; a missing instrument is shown as missing and its settings are kept. |
| Bending with any instrument | Per layer one of three ways: the instrument's pitch wheel (any instrument; overlapping notes share one bend), MPE (one channel per note), or two to eight copies of the instrument with one note each (chords bend apart with any instrument). The page says which is which and what each costs. |
| Parts | A clip holds its notes in up to sixteen parts (a lead, a bass line, chords): name, colour, mute, solo, a stretch that repeats, the instruments it plays on, a copy, removal, its own MIDI. The other parts stay visible, dimmed, while one is edited. |
| Mouse | Left-click places a note, right-click deletes it, a right-drag erases every note it crosses. Alt + drag curves a stretch of a note (as before); Shift + drag takes a copy; Ctrl + drag selects. |
| Chord wheel | A wheel of twelve roots in fifths, 33 kinds of chord, and a ring for inversion, voicing, octave and bass; floating over the roll, folded, or docked. The chord in its middle is played by a press and dragged into the roll, onto the ruler or onto the chord line. |
| Chords from notes | Select one, two or three notes in the roll (or press the dots round the wheel): the wheel shows the chords that contain them, fewer with every note, each with the notes it still needs; one button writes the missing notes. |
| Progressions by rule | What could come next in three ways (closest, balanced, unexpected) from three pools (the key, borrowed, all including the fifths of the chords of the key); a phrase of four written by rule. The progression lies over the roll as a line of chords that can be chosen, replaced, moved, lengthened and removed. |
| Transport | Play, the position, the tempo of the clip's own transport, repeat, a metronome. The loaded instruments follow whichever transport runs. |
| MIDI into the host | The whole clip, one part, or the selected notes are dragged out of the plugin as a MIDI file (notes, bends, pressure, slide, pan, tempo, time signature), or saved. A MIDI file is read; its tracks become parts. |
| Auto Mixer: a group, the whole song | A choice of what the instance stands on: one track (as before), a bus that carries a group of voices or of instruments, or the bus that carries the whole song. On a bus the sum is mixed (headroom, tone, what builds up between the tracks, drums and bass piling up, one gentle compressor) and the instance stays out of the balance of the tracks. |
| Skills | The eight repositories of UI skills named by the owner are installed for Claude Code (see "Skills" below). |

Everything listed as completed for 2.6.0 and 2.5.0 still stands; see the changelog.

## The brief, line by line

| Asked for | State |
|---|---|
| Auto Compose as a VST3 instrument with audio output | Built and tested |
| A basic piano when no instrument is loaded | Built and tested (measured, not listened to: see Pending) |
| Third-party VST3 instruments inside the plugin, several at once, sounding together | Built and tested with this build's own plugin as the loaded instrument; eight instruments installed on the development machine were each loaded, played and saved by a test program, and three of them (Nexus, Sonic Atlas, MIDISketch) were loaded into one rack and measured alone and together (list under "Build and verification") |
| Per layer: add, remove, replace, open its window, state saved, mute, solo, volume, pan, key range, velocity range, transposition | Built and tested, except that opening an instrument's window was only tried by the test program, not by hand |
| MIDI routing per layer | Built as routing of parts: a part plays on every layer or on chosen ones |
| Separate outputs per instrument to the host | Built in 3.1.0: eight stereo outputs, a layer sent to one. Tested with a host layout that switches a further output on (the test program); not tried in a DAW |
| MPE and conventional instruments; replication for per-note bends; a limit on the copies; resource display | Built: the share of the processor and, from 3.1.0, the memory per layer. From 3.1.0 an instrument is listened to for whether it bends its notes one by one (the VST3 hosting library offers no such question, so the answer is measured on its sound; see Partially completed) |
| Left-click adds, right-click deletes, right-drag erases, Shift + drag duplicates, Ctrl + drag selects, Delete, Ctrl + Z / Y | Built and tested |
| Alt + drag bends a note; points, Bezier handles, free, semitone and scale snapping | As in 2.6.0, tested there and still tested |
| Vibrato and LFO: one click, depth, speed, fade, four shapes, depth points, bake | As in 2.6.0, from 3.1.0 a fifth shape that is drawn, from 3.2.0 its depth pulled at either end and its speed over time (a strip with break points) |
| Expression: velocity, pressure, slide, pan lanes | As in 2.6.0, and from 3.1.0 a fifth lane for one more controller (the modulation wheel or one of nine others). From 3.2.0 up to four controllers sound at once; one lane is shown at a time. Not built: release velocity |
| Chop, join, quantise, transpose, octave, duplicate, glides, strum, arpeggio | As in 2.6.0; swing and random variation of velocity and timing from 3.1.0. Not built: chopping that stays editable (a chop writes notes at once; undo takes it back) |
| Melodies, leads, bass lines, riffs, chords as one kind of note in one editor | Built: everything is a note in a part |
| Pattern management: create, duplicate, rename, loop | Built as parts (a part repeats 1, 2 or 4 bars from its menu, or any number of bars by the edge of its block) |
| Patterns moved, resized, split, joined and arranged as blocks | Built in 3.1.0 as the parts lane: one block per part, moved, repeated by its right edge, cut, joined, copied. From 3.2.0 the same part can stand in further places (Ctrl + drag). Not built: a block shortened from its left |
| Chord wheel: roots, kinds, voicings; floating, expanding, collapsing, docking; motion | Built and tested |
| User-defined scales and chord kinds | Built in 3.1.0 |
| Recognition of selected notes with ranked candidates and the missing notes | Built and tested |
| Progression maker: functions, voice leading, common tones, borrowed chords, secondary dominants, modes of exploring | Changed in 3.2.0 at the owner's request: what could come next is offered after the chords the roll holds (three ways of exploring), and a phrase of four, all to be dragged in. The separate progression with its buttons was removed. Not built: reading a melody to choose chords for it; modulations |
| Chords auditioned, dragged into the roll, placed, lengthened, inverted, voiced, with a bass note | Built and tested. From 3.2.0 a press only plays a chord and a drag places it; inversion, voicing, octave and bass are behind the Voicing button and apply to the chord that is dragged |
| A progression strip; chords moved, duplicated, replaced, resized | From 3.2.0 the chord line shows the chords the roll holds: a press selects and plays one, a chord dropped on one replaces it, a right-click removes it. Moving and lengthening is done on its notes in the roll |
| Audition of notes, chords, the clip, single layers (solo) and all layers; stop and panic; no stuck notes | Built and tested as MIDI and as levels. From 3.1.0: pause, a start marker, and a bend heard while it is dragged. From 3.2.0: the Listen tool (what sounds at a place, on a press) and a stretch of the ruler that repeats. Not built: audition on hover |
| Metronome, tempo, loop | Built and tested |
| Time signature | Built in 3.1.0: 2/4 to 12/8. From 3.2.0 it can change at a bar line |
| MIDI dragged into the DAW: the whole clip, a part, selected notes; import and export | Rebuilt in 3.2.0 after the owner's try in the DAW: the notes or a part are dragged out themselves, and the file is always one track on one channel. The messages and the files are tested; the drop on a track of the DAW has not been tried with 3.2.0 |
| Dark graphite with restrained blue accents | Built on the suite's graphite system: amber stays the colour of what sounds (notes of the first part, the chord on the wheel), the suite's blue-green is the colour of what steers (voicing, the notes a chord must hold, routing), and the parts take the suite's six band colours. A page all in blue was not made: the three products are told apart by their accent |
| Tooltips; advanced controls hidden until needed | Built |
| Keyboard shortcut customisation; a setting for the size of the interface | Built in 3.1.0 (Auto Compose): the keys of the single-key actions (nineteen from 3.2.0), and seven sizes from 90 to 200 %. Keys with Ctrl, Shift or Alt, the arrows, Space and Esc are fixed |
| Auto Mixer: no redesign; individual tracks; vocal group, instrument group, whole song | Built and tested: one choice added, nothing else moved |
| Auto Mixer hearing how tracks interact | On a bus the sum that arrives is analysed. Between single tracks, the instances exchange what they measure, as since 1.2.0. No side-chain input was added |
| Auto Master unchanged | Unchanged |

## Partially completed

| Item | State |
|---|---|
| Instruments that need a moment | Loading happens on the message thread, as VST3 requires: while a large instrument opens (seconds), the plugin's window and the host's do not answer. Audio goes on. |
| Listening for MPE | The answer is a measurement on the sound that is loaded when it is asked. Five answers: every note bends by itself; one bend moves all its notes; its notes bend apart but with another range than MPE asks for (the range is named); it plays on its first channel only; and none, for an instrument that is silent or whose sound has no pitch (drums, noise). An instrument that gave none when it was added is listened to again by itself a few seconds later, twice at most and only while it is not being played; one whose MPE switch is turned on later has to be listened to again with the button on its layer. Listening takes about a second, during which that instrument is silent and the window does not answer. Proven on made-up instruments in the tests and on Auto Compose loaded into itself. Six instruments of other makers were tried by the test program: Nexus, Sonic Atlas and MIDISketch were heard to move all their notes with one bend; Massive XL gave no answer while it was starting and that same answer a few seconds later, by itself; Omnisphere and Kontakt 8 gave none (they were silent). None of them has MPE, so "every note bends by itself" has not been seen from an instrument of another maker. |
| Separate outputs | Proven with a host layout made by the test program. Whether and where Fender Studio Pro offers the further outputs of an instrument was not tried. A project of 3.0.0 saw one output; what a host does with the changed layout on reopening was not tried. |
| Memory per instrument | The figure is of the whole process (what it held after loading, less before), so what the host itself did in those seconds is in it, and sounds a sampler loads later are counted only when nothing else was loaded within four seconds. Windows only; elsewhere the row is not shown. |
| Parts as blocks | A part can stand in up to sixteen further places (3.2.0); every place plays the whole part, a place cannot be shortened or changed by itself. A block is cut between its notes: a note that crosses the cut stays whole, on the left. |
| Time signature | It changes at bar lines only, sixteen times at most. The "Bar" snap of the roll, the length of a dropped chord and the repeat lengths of a part count bars of the first signature. A MIDI file that is read brings its first signature only. A grid that does not divide the bar (quarters in 7/8) is drawn by the beats of the signature while notes still snap to the grid. A project following the host keeps the host's bars for playback; the roll is drawn in the clip's own signature. |
| The size of the page | Auto Compose only. Checked at 125 % (a note placed, the ruler, a list, the panels) and by measurement at 90 and 150 % (a note placed); the instrument windows of loaded plugins are not scaled. |
| Hearing a bend | The note is struck once and bent; it is heard through whatever plays the clip. Curving a stretch with Alt, and the depth and speed of an LFO, are not sounded while dragged. |
| Copies | Every copy is a whole instance of the instrument (memory and processor). Copies start with the state of the first and take it over again when the instrument's window is closed; a change made in the window is not heard on the other copies until then. |
| Delay of a loaded instrument | An instrument that reports latency is not compensated: Auto Compose reports none. |
| Legato | Two notes are played as one when the second starts where the first ends, in the same part, at the pitch the first has glided to, and the pitch is moving where they meet; not when both carry a vibrato, and not further than two octaves from where the glide began. What the instrument does with a long note that is bent that far is the instrument's own. Not listened to. |
| The bend range of an instrument | Measured on its sound, like MPE: whether it bends as far as it is told. Of the instruments tried, MIDISketch did; Nexus bent two semitones whatever it was told (its layer says so and what to do); Sonic Atlas and Massive XL gave no answer; Omnisphere, Kontakt 8 and SwarPlug were silent. Where there is no answer the instrument is told the range and assumed to keep to it. |
| Dragging notes out | The drag to the DAW begins when the pointer leaves the plugin's window with the button held. Tested as the message the page sends and as the file that is written; the hand-over to Windows and the drop in Fender Studio Pro were not tried. |
| The chord line | It shows notes that start together (two or more, in the part being edited) as a chord with its name. A melody over held chords is not read as chords. |
| Controllers | Four per clip. The other three are heard but not seen until the lane is turned to them. |
| Instruments that start late | Omnisphere made no sound in the rack until its own window had been opened once (the button on its layer); after that it played. Open an instrument's window once after loading it. Whether other instruments behave so is not known. |
| Chord recognition | 33 kinds on any root, in any inversion. Slash chords are named by their chord. Two chords with the same notes (C eleventh and B flat six-nine) are told apart by the lowest note only. |
| Auto Mixer on a bus | Decided from the sum alone: it cannot name the track that causes a build-up, and it does not tell the tracks' instances. |
| Linux / macOS | CMake targets unchanged; nothing was built or run on those systems. |

Everything listed as partial for 2.6.0 that is not replaced above still holds (chord reading from the
roll, the mixer's module chips in a short card).

## Installed

`C:\Program Files\Common Files\VST3` holds **3.2.0**, put there by the owner. 3.2.1 and 3.2.2 are not installed there; `AutoAudio_3.2.2.exe` was tried into a scratch folder only. Close Fender Studio Pro before running it.

## On GitHub

The project is kept at https://github.com/KiranKK1111/auto-audio (from 3.2.2). A tag `v<version>` makes GitHub Actions (`.github/workflows/release.yml`) build the plugin pages, the three plugins, run the core tests, build the installer and publish it as a release with the changelog's section as notes; every push to `main` builds the same and keeps the installer as an artifact. Kept out of the repository: the installers, the saved ChatGPT conversation of the brief, the owner's screenshots and the design tool's working files.

## Pending

- The seven observations, checked by the owner in the DAW with 3.2.0: notes dragged out onto a
  track (one clip, the same notes as in the roll); a glide into the next note heard as one note on
  Omnisphere and the other instruments; the list of instruments; the chord panel; the Listen tool.
- Listening. Nobody has heard 3.0.0, 3.1.0 or 3.2.0 in a session that is recorded here: the piano,
  the loaded instruments, legato and the mixer's bus rules were checked as numbers (levels, spectra,
  MIDI), not by ear.
- Loading the three plugins in a DAW (Fender Studio Pro 8 is the owner's host) with 3.2.0. The
  owner tried 3.0.0 there; the seven observations above are what came back.
- Everything new in 3.1.0 that the owner has not reported on: the parts lane, a clip in 3/4 or 6/8
  with the metronome, an instrument on a second output in the DAW's mixer, the page at 125 %.
- `pluginval` (not installed on the build machine; not run).
- CPU and memory inside a host with several loaded instruments and several copies.
- Code signing of the installer and the plugin binaries.
- A second look by an independent design reviewer.

Not built (asked for somewhere, or in MIDISketch): a light theme; a strip that maps controllers to
an instrument's parameters; Space starting the DAW (a plugin cannot); release velocity; a chop that
stays editable; a block shortened from its left; a delay of a loaded instrument made up for; reading
a melody to choose chords for it; modulations.

## Known issues

- At the default window size the floating chord panel covers the right third of the roll. It can be
  moved, folded or docked; docked it shares the side column with the rack (two tabs).
- In a window lower than 720 px the chord wheel keeps its size (so that its text stays readable) and
  its panel scrolls; the list view fits every size.
- Auto Compose shows up to sixty controls at once (fifty-four in 3.0.0).
- With many parts the parts lane is tall (15 px a part); it is switched off with the button beside "Parts".
- A chord of the user's own with the same notes as another chord on another root (four stacked fourths on C are also F seven sus four) is named by whichever fits the lowest note.
- Instrument windows float above the host. They close with Auto Compose's window.
- The preview page (`UI/dist/compose.html` in a browser) is silent and its rack is an illustration.
- Every drag of notes out of the window, and every export, writes a new file into `Documents\Auto Audio\MIDI`; they are not cleaned up.
- A drag of selected notes that reaches the edge of the window becomes a drag to the DAW and cannot be turned back into a move; the notes stay where they were.
- The first time "Add an instrument" is opened after new plugins were installed, the list takes as long as reading them takes (28 s for the whole folder on the development machine); it says that it is reading.
- The installer's primary button is light while the plugins' are in their accent (deliberate, unchanged).
- `npm audit` reports advisories in development-only packages; nothing from npm is loaded at run time.

## Build and verification status of 3.2.2 (19 December 2026, Windows 11, Visual Studio Build Tools 2022, Ninja)

| Check | Result |
|---|---|
| Build as 3.2.2 | 0 errors; files read 3.2.2 |
| `ctest` | 4 of 4 passed: core 691,555 checks; Auto Compose 179 (new: a vibrato's depth points far past its depth and below zero, and its speed line, read and counted in the range; a file with a glide holds both notes at their own pitches, starts and lengths, with the bend, while a chord is held under it) |
| Browser suites | All four passed. New in ComposeUiTests: a depth point pulled past the starting depth and below the middle, the mirror line, a first speed point with points at both ends, a speed point dragged alone down to a sixteenth, an end point that stays at the end up to sixteen times, a press beside a pitch point that moves that point alone, a drag elsewhere that moves the whole note |
| A vibrato drawn to grow to 12 semitones, photographed | Drawn as in the owner's MIDISketch picture: the depth line rising, its dashed mirror, the speed strip with its points |
| Installer `AutoAudio_3.2.2.exe` into a scratch folder and out | Exit code 0 twice, identical binaries, nothing left |

Not executed: listening; a DAW; the GitHub Actions build itself is checked after the push (see "On GitHub").

## Build and verification status of 3.2.1 (19 December 2026, Windows 11, Visual Studio Build Tools 2022, Ninja)

| Check | Result |
|---|---|
| Build of the three plugins, the integration executables and the core tests as 3.2.1 | Built, 0 errors; files read 3.2.1 |
| `ctest` | 4 of 4 passed: core 691,555 checks, Auto Compose 176, Auto Mixer and Auto Master as before |
| Browser suites (`npm test`) | All four passed. ComposeUiTests: the picker part now checks the groups by maker, that they start closed, open and close, that the boxes are one to a row and of one size, and the version, date and file of an instrument; a new part checks the tube (its line pulled in at both ends), that a drawn note grows in with its ring, that a deleted note folds away with sparks and is gone afterwards, that undo brings a note back growing in, and that a clip from the plugin arrives without motion |
| The motion, slowed to a twelfth in the browser's animation inspector and photographed frame by frame | Added: the note grows from its start and fades in, the ring opens. Deleted: the note folds to a line, sparks leave it. In real time both were also confirmed running (the browser's list of running animations) |
| The list of instruments on this machine (`--list`) | 21 instruments, each with its version and date (Waves 17.1.42.50, Kontakt 8.13.1, Omnisphere 3.0.2 …); read again once in 27 s because the kept list changed its version, then 0.3 s |
| Design detector (`impeccable detect`) | No findings |
| Pictures of the roll, the rack, the opened instrument and the picker with Waves opened | One fault found and repaired: an opened group was a box holding boxes; the maker's box now stands above its instruments. The striped look of the first tube (a dark line through the middle) was removed |
| Installer `AutoAudio_3.2.1.exe`, silent install into a scratch folder and uninstall | Exit code 0 both times; binaries identical to the built ones, version 3.2.1; nothing left |

Not executed: listening; anything in a DAW; the motion judged by eye at full speed by anybody but
the test (it needs a look on the real screen).

## Build and verification status of 3.2.0 (19 December 2026, Windows 11, Visual Studio Build Tools 2022, Ninja)

Executed on the final build of 3.2.0, with the result seen:

| Check | Result |
|---|---|
| Build of Auto Mixer, Auto Master, Auto Compose (VST3 and standalone), the three integration executables and the core tests, as 3.2.0 | Built, 0 errors; the version in the files' Windows properties reads 3.2.0 (the generated resource files were removed before the build, as they are not renewed by themselves) |
| `ctest`: core suite, Auto Mixer, Auto Master and Auto Compose processor integration suites | 4 of 4 passed: core 691,555 checks (18 new: legato on eight made-up cases, the speed of an LFO, the pitch-wheel range of four made-up instruments, a further controller in the rack's feed); the Auto Mixer and Auto Master suites unchanged; Auto Compose 176 checks (22 new: legato read and played, a MIDI file that is one track on one channel from a clip set to one channel per note, the Listen tool's notes, the stretch that repeats with its notes on the exact sample, the bend range of a layer, a part in further places, two controllers at once, a signature that changes with the metronome and the MIDI file, a MIDI file read over a clip with changes) |
| Browser suites (`npm test` in `AutoAudio/UI`): UiTests, BridgeTests, SurfaceTests, ComposeUiTests | All four passed on the final pages. In ComposeUiTests the part for the chord panel was written anew for the palette (a press only plays; every chord that fits, in a box that scrolls; what comes next; a phrase; voicing; a chord carried into the roll and onto the chord line), the parts for the page and the rack follow the new layout (the Listen tool in the tool row, the MIDI panel, notes and parts dragged out of the window, layer cards, instrument cards two to a row), and a seventh part covers the rest of 3.2.0 (legato and its ties, the arrow after a note, the two depth ends and the speed strip of a vibrato, pitch points selected together, the stretch that repeats, a new clip, a part in further places, several controllers, a signature from the bar of the start marker) |
| The list of instruments on this machine (`AutoComposeIntegrationTests --list`) | 21 instruments and no effect: Auto-Tune Slice, Battery 4, Kontakt 8, Massive XL, MIDISketch, Nexus, Omnisphere, Sonic Atlas, Stylus RMX, SwarPlug and eleven instruments of the Waves shell. 28 s the first time, 0.3 s from then on |
| Seven instruments of other makers, each added to the rack, played, measured (`AutoComposeIntegrationTests --host`) | All seven loaded. Bends note by note: none of them (Nexus, Sonic Atlas, MIDISketch: no; Massive XL: no answer at first, no a few seconds later; Omnisphere, Kontakt 8, SwarPlug: silent, no answer). Bends as far as it is told: MIDISketch yes; Nexus no, two semitones whatever it is told; Sonic Atlas and Massive XL no answer; the three silent ones no answer. Nothing was listened to |
| Design: the built page through the detector of the design skill (`impeccable detect`) | No findings |
| The new pieces looked at as pictures (the whole page, the layer card, the instrument cards, the chord panel, the vibrato with its strip, the tie and the arrow, the MIDI panel, the help, the parts lane with a part standing twice and a change of signature) | Three faults found and repaired: the arrow after a note could only be grabbed on its two-pixel line; the texts on the chord tiles were cut off; the help and the MIDI panel opened under the floating chord panel. Noticed and left: a note with a wide vibrato is selected on its wavy ribbon, so a click on the row beside the ribbon draws a new note |
| Installer `AutoAudio_3.2.0.exe` compiled; silent install into a scratch folder, then uninstall | Exit code 0 both times; the three installed binaries identical to the built ones, version 3.2.0; nothing left after uninstall. The system VST3 folder was not touched: it holds 3.0.0 |

Not executed for 3.2.0: listening; anything in a DAW, the drop of dragged notes on a track included;
dragging notes out of the real plugin window by hand; `pluginval`; a trackpad; the page at sizes
other than 100 and 125 %; Linux and macOS.

## Build and verification status of 3.1.0 (19 December 2026, Windows 11, Visual Studio Build Tools 2022, Ninja)

Executed on the final build of 3.1.0, with the result seen:

| Check | Result |
|---|---|
| Build of Auto Mixer, Auto Master, Auto Compose (VST3 and standalone), the three integration executables and the core tests, as 3.1.0 | Built, 0 errors. After the first build the version in the files' Windows properties still read 3.0.0 (the generated resource file that is not renewed by itself, as in 3.0.0); it was removed, everything was built again, and it reads 3.1.0 |
| `ctest`: core suite, Auto Mixer, Auto Master and Auto Compose processor integration suites | 4 of 4 passed: core 691,537 checks (27 new: the drawn LFO, the controller lane in the player and in the rack's feeds, a wheel that is not left bent, listening for MPE on nine made-up instruments); the Auto Mixer and Auto Master suites as in 3.0.0; Auto Compose 154 checks (40 new: pause, the start marker and play from a place, a bend heard while pulled, time signatures in the clip, the metronome and the MIDI file, the controller lane, the drawn LFO, parts that repeat inside their block, separate outputs, the settings file, and the loaded instrument listened to) |
| Browser suites (`npm test` in `AutoAudio/UI`): UiTests, BridgeTests, SurfaceTests, ComposeUiTests | All four passed on the final pages. ComposeUiTests has a sixth part for 3.1.0: the model's new functions and the settings alone, then the page against a mocked plugin (pause, stop, the start marker, the flag of the clip's end, a bend heard while pulled, the signature, the controller lane, the wave editor, swing and Vary, the parts lane with move, repeat, cut, copy, join and split at the marker, a chord heard first and lying as set, a chord and a scale of the user's own, what a layer says about MPE, output and memory, keys that change hands, and the page at 125 %: it fills the window, a click lands on the right beat and key, a list opens under its button, the ruler is read right) |
| A VST3 instrument loaded inside Auto Compose (part of the Auto Compose integration suite; the instrument is this build's own Auto Compose bundle) | Everything of 3.0.0, and: listened to when it was added and found to bend every note by itself, set to MPE for that; its memory measured; listened to again on request while in use, with the same answer, and it played on at the same level; switched back to its pitch wheel and to MPE |
| Listening for MPE on instruments of other makers (`AutoComposeIntegrationTests --host`), each added to the rack, played, listened to again on request, played again | Nexus, Sonic Atlas, MIDISketch: "one bend moves all its notes" when added and again on request; each played on afterwards at the level it had. Massive XL: no answer when added (it is silent for its first seconds), listened to again by itself a few seconds later: "one bend moves all its notes", the same on request. Omnisphere and Kontakt 8: no answer at any time (both were silent throughout: Omnisphere until its window has been opened, Kontakt with nothing loaded in it). None of the six has MPE: a "yes" has been seen only from made-up instruments in the core suite and from Auto Compose loaded into itself |
| The same runs, memory per instrument as the layer shows it | Nexus about 170 to 200 MB over four runs, Sonic Atlas 430 to 460, MIDISketch 7 to 10, Massive XL 330 to 365, Omnisphere about 1,160, Kontakt 8 about 150. Not compared with another measure |
| What the try-out of real instruments changed | The first version of the listening looked for two frequencies (220 and 330 Hz) and gave no answer for Nexus, Sonic Atlas and Massive XL, whose first sounds are not a plain tone on that key; it was replaced by a comparison of the whole sound (see the implementation record). Then Massive XL, once, and Sonic Atlas, once, were called "first channel only" because they found their voice in the middle of being listened to; the note channel is now asked once more before that is said. In the run made after that change, Massive XL, Nexus, Sonic Atlas and MIDISketch each gave one answer at every asking |
| Design: the built page through the detector of the design skill (`impeccable detect`) | No findings. One advisory on the first pass (a striped fill marking the repeats of a part's block) was taken: the repeats are marked by ticks now |
| The new pieces looked at as pictures (eight screenshots: 1280 by 780 at 100 % and 125 %, 860 by 520) | Three faults found and repaired: the column of note tools lay over the new lanes; the editor for the user's chords opened below the visible part of the chord panel; the key note in the scale editor looked switched off |
| Installer `AutoAudio_3.1.0.exe` compiled; silent install into a scratch folder, then uninstall | Exit code 0 both times; the three installed binaries identical to the built ones; nothing left after uninstall |

Not executed for 3.1.0: listening; anything in a DAW; `pluginval`; the instruments of other makers
beyond what the rows above say; the page at 110 %; Linux and macOS.

## Build and verification status of 3.0.0 (19 December 2026, as recorded then)

Executed on the final build of 3.0.0, with the result seen:

| Check | Result |
|---|---|
| Build of Auto Mixer, Auto Master, Auto Compose (VST3 and standalone) and the three integration executables | Built, 0 errors |
| `ctest`: core suite, Auto Mixer, Auto Master and Auto Compose processor integration suites | 4 of 4 passed: core 691,510 checks (64 of them new: the piano, the rack's feeds, the mixer's bus rules); Auto Mixer and Auto Master suites with the new scope checks; Auto Compose 114 checks (34 in 2.6.0) |
| Browser suites (`npm test` in `AutoAudio/UI`): UiTests, BridgeTests, SurfaceTests, ComposeUiTests | All four passed (ComposeUiTests about twice its former size: the model's new functions and a fifth part for the right button, parts, the rack, the wheel, chords from notes, the chord line and the panel). One assertion of UiTests (the hover readout) failed once in about ten runs and passed when repeated; it now waits for the next frame |
| A VST3 instrument loaded inside Auto Compose (part of the Auto Compose integration suite; the instrument is this build's own Auto Compose bundle) | Loaded, played, two layers together, solo, three copies, saved and restored with its copies and settings, a missing instrument kept, a file that is no instrument refused, removed |
| Instruments installed on the development machine, each loaded into the rack by the test program (`AutoComposeIntegrationTests --host`), played a three-note phrase with a bend, saved | Omnisphere, Nexus, Kontakt 8, SwarPlug, Massive XL, Battery 4, Sonic Atlas and MIDISketch: all eight loaded (0.1 to 5.4 s), opened and closed their own window, and were saved with the project. Nexus, Sonic Atlas and MIDISketch sounded at once (peaks 0.58, 0.45, 0.32 of full scale); Massive XL sounded eight seconds later (0.15); Omnisphere was silent for ten seconds and sounded (0.24) after its window had been opened once; Kontakt 8, Battery 4 and SwarPlug stayed silent, as they start with nothing loaded in them. Auto-Tune Pro was turned away as an effect. Nothing was listened to: these are levels |
| VST3 metadata of the built bundles against the installed 2.6.0 bundles | Version 3.0.0; class ids identical for all three; Auto Compose is now category Instrument (was Fx, Tools). The version in the files' Windows properties still read 2.5.0 (a generated resource file that had not been renewed since 9 December); it was renewed, everything was built and tested again, and it reads 3.0.0 |
| Installer `AutoAudio_3.0.0.exe` compiled; silent install into a scratch folder, then uninstall | Exit code 0 both times; the three installed binaries identical to the built ones; nothing left after uninstall |
| Three instruments of other makers in one rack (`AutoComposeIntegrationTests --host-together`): Nexus, Sonic Atlas, MIDISketch | All three ready; the same phrase peaked at 0.51, 0.45 and 0.35 of full scale through each alone and at 0.76 through the three together; the project state with all three was 44 kB |
| Installed into `C:\Program Files\Common Files\VST3` at the owner's request (19 December 2026, `AutoAudio_3.0.0.exe --silent`) | Exit code 0; the three installed binaries are byte for byte the tested ones, version 3.0.0; the 2.6.0 bundles were replaced. The installed Auto Compose was then loaded by a VST3 host (the test program's rack) as an instrument and its piano sounded (peak 0.075) |
| Auto Compose opened as a real window (standalone build, WebView2), captured and closed | Showed its page with the piano in its rack; closed with exit code 0. (During one of the captures somebody clicked in the window: the note that was placed was selected and the rack's meter moved.) |

Not executed: everything listed under Pending; an install into the real system VST3 folder; the
installer's window states (unchanged since 2.5.0, not re-inspected).

The installers of 2.6.0, 3.0.0 and 3.1.0 (`AutoAudio_2.6.0.exe`, `AutoAudio_3.0.0.exe`, `AutoAudio_3.1.0.exe`) were left in the folder beside the new one; they are not needed any more.

## Skills

Installed on 18 December 2026 into `C:\Users\Admin\.claude\skills` (Claude Code reads them from
there in every project). Each repository was cloned and read before anything was copied.

| Repository | What was installed |
|---|---|
| pbakaus/impeccable | `impeccable`, updated from 4.13.1 to 4.13.16 |
| Leonxlnx/taste-skill | `design-taste-frontend`, updated from 2.5.1 to 2.6.0, and `taste-copywriting` |
| nextlevelbuilder/ui-ux-pro-max-skill | `ui-ux-pro-max`, `design`, `design-system`, `ui-styling`, `brand`, `banner-design`, `slides` |
| anthropics/skills | `frontend-design`, `web-artifacts-builder`, `theme-factory`, `webapp-testing`, `algorithmic-art`, `brand-guidelines`, `slack-gif-creator` |
| emilkowalski/skills | all 23 (`emil-design-eng`, `animate`, `choreograph`, `gestures`, `review-animations` and the rest) |
| Dammyjay93/interface-design | `interface-design` |
| shadcn-ui/ui | `shadcn`, `migrate-radix-to-base` |
| vercel-labs/agent-skills | `composition-patterns`, `react-best-practices`, `react-view-transitions`, `web-design-guidelines`, `react-native-skills` |

Left out: from anthropics/skills the eight that Claude Code already has under another name (`docx`,
`pdf`, `pptx`, `xlsx`, `canvas-design`, `mcp-builder`, `skill-creator`, `claude-api`) and four that
are not about interfaces (`academy-guide`, `discernment-nudge`, `internal-comms`, `doc-coauthoring`);
from vercel-labs/agent-skills the three that act on a Vercel account and `writing-guidelines`.
The two skills that were replaced are kept in `C:\Users\Admin\.claude\skills-backup-2026-12-18`.
