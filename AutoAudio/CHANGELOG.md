# Changelog

Versions follow semantic versioning for the product. Each internal contract carries its own
integer version so that saved projects, linked instances and the interface can detect mismatches.

| Contract | Where | 0.1.0 | 0.2.0 | 0.3.0 | 0.4.0 |
|---|---|---|---|---|---|
| Product | `CMakeLists.txt`, `Types.h::productVersion`, `UI/package.json` | 0.1.0 | 0.2.0 | 0.3.0 | **0.4.0** |
| Plugin state schema | `Types.h::stateSchema`, `PluginProcessor::getStateInformation` | 3 | 4 | 5 | **6** (reads 1–6) |
| Decision rules | `Types.h::rulesVersion`, `Brain.h` | 3 | 4 | 5 | **6** |
| DSP revision | `Types.h::dspRevision`, `Dsp.h`, `Analysis.h` | 3 | 4 | 5 | **6** |
| Session protocol | `Types.h::sessionProtocol`, `Session/Session.h` | — (named groups) | 1 | 1 | **2** (Settings layout) |
| UI bridge | `Types.h::bridgeVersion`, `UI/src/App.jsx` | 1 (implicit) | 2 | 3 | **4** |
| Host parameters | `PluginProcessor.cpp` | 41 / 41 | 1 (Bypass) | 1 (Bypass) | **13 mixer / 29 master** (Bypass + neutral controls) |
| Reported latency (48 kHz) | `PluginProcessor::prepareToPlay` | mixer 0, master ≈ 76 | mixer 0, master ≈ 76 | mixer 96, master ≈ 172 | mixer 96, master ≈ 172 |
| JUCE | `CMakeLists.txt` | 8.0.12 | 8.0.12 | 8.0.12 | 8.0.12 |
| libebur128 | `vendor/ebur128` | 1.2.6 | 1.2.6 | 1.2.6 | 1.2.6 |

## Version numbering (from 11 November 2026)

Versions are MAJOR.MINOR.PATCH and no part ever reaches 10: a tenth minor release becomes the next
major (x.9.z is followed by x+1.0.0) and a tenth patch becomes the next minor (x.y.9 is followed by
x.y+1.0). What belongs in each part is defined in `docs/VERSIONING.md`. Under this rule the two
releases first numbered 0.10.0 and 0.11.0 are **1.0.0** and **1.1.0**; their entries below carry
both numbers. Entries up to 0.9.0 keep their numbers.

## 3.2.2 — 19 December 2026 — Auto Compose: a vibrato without limits, points that move alone, MIDI as drawn

PATCH release, from the owner's report after trying 3.2.1 in Fender Studio Pro. Contracts unchanged
(state schema 7, rules 18, DSP 17, session protocol 7, UI bridge 7). A clip of 3.2.1 is read
unchanged. Also the first version kept on GitHub, with a release built by GitHub Actions.

### A vibrato without limits
- **Its depth points go anywhere.** A depth point could not pull a vibrato wider than the depth it
  started with (the points were a share of it, 0 to 1). Now a point goes as far as it is pulled, up
  to 96 times the depth and within the 48 semitones a clip can bend, and below the middle, where the
  wave turns over. The range the clip needs counts it. The label at its end says the depth reached
  there; a dashed line mirrors the depth below the note, as MIDISketch draws it.
- **Its speed runs from a sixteenth to sixteen times** (was a quarter to four), in a 28 px strip,
  in steps of a twelfth of a doubling.
- **Repaired: the speed line was not played.** The plugin did not read `spd`; a speed drawn in
  3.2.0 and 3.2.1 changed the picture and not the sound. It is read and played now.

### Points that move alone
- **A speed point bends the line, not all of it.** The first point in an empty speed strip lifted
  the whole line (a single point set the speed everywhere). It now comes with a point at each end
  of the run, at the speed as set; the end points stay at the ends.
- **A drag on a bent note's line** moved the stretch between two points. Now a press within 14 px of a
  pitch point takes that point alone; elsewhere the whole note moves (no more waiting to hold still).

### MIDI as it is drawn
- **A file holds every note as drawn.** The file dragged to a DAW (and every export) joined a glide
  into the next note into one note, as playback does: in Fender Studio Pro an E5 that glides into a
  G5 arrived as one long E5. Files now keep both notes, at their own pitches, starts and lengths; the
  glide is the pitch bend between them. Playback still plays them as one.
- **The pitch wheel follows the note that bends.** On one channel, notes that sound together share
  one wheel, and it followed the note struck last, so a chord held under a gliding melody took the
  glide away (in the file and on a pitch-wheel instrument). A note that bends or carries a vibrato
  is now followed first.

## 3.2.1 — 19 December 2026 — Auto Compose: notes and the rack redrawn

PATCH release: nothing new to learn, the same things look and move better, at the owner's request
("redesign the MIDI notes more attractively … take the reference of MIDI sketch"; "in the
instrument rack … uniform box sizes … all waves plugins … in a category … one instrument box per
each row"). Contracts unchanged (state schema 7, rules 18, DSP 17, session protocol 7, UI bridge 7;
Auto Compose's own state schema 2). The list of instruments the plugin sends carries more about
each one; the page reads it and needs nothing else.

### Notes
- **A note is a rounded tube**, as MIDISketch draws its notes: solid in its part's colour, a dark
  edge, a shade under it, a thin light line along its top. Its line is pulled in by half the tube's
  width at both ends, so the round ends sit exactly on its start and end. How hard it is played is
  how solid it is (62 to 100 %). A selected note is lighter, with a light rim. The second line that
  ran through every note is gone; the middle of the tube is the pitch.
- **Added:** the note grows out of where it starts (200 ms) and a ring opens once at its attack
  (300 ms). **Deleted:** it folds to a line and fades (180 ms) while a few sparks of its colour fly
  off it (300 ms; sparks only when one to three notes go at once). Only what the hand does moves: a
  clip handed over by the plugin, and a note split, joined, chopped or copied onto itself, do not.
  With "reduce motion" switched on in Windows nothing moves.

### The rack
- **Every instrument is a box of one size**, with its maker's initials in a tinted square and a dot
  for whether it sounds. An opened instrument's settings stand under a line in the same box.
- **Choosing an instrument:** the instruments are grouped by maker (every Waves instrument under
  Waves). A group opens to its instruments, one box to a row, all of one size (80 px): the name
  (Waves' "Stereo" becomes a tag), its kind, its version, when it was installed and the file it is
  in, and "In the rack" when it is loaded already. A search opens every group with a match; the
  groups that were open stay open the next time.
- The plugin now reads each instrument's version and all of its categories (`version`, `types`,
  `file`, `date` in the list). The list kept in `instruments.json` is version 4: the first time
  3.2.1 opens the list it reads every VST3 file once more (27 s on the development machine).

## 3.2.0 — 19 December 2026 — Auto Compose after the owner's first try in the DAW

MINOR release. It answers seven observations the owner made with 3.0.0 in Fender Studio Pro
(`../status.md`, "The seven observations") and builds the three things 3.1.0 had left. Auto Mixer
and Auto Master are unchanged in what they do; the one shared component that changed (a list opens
at the right place when the page is drawn larger) behaves as before at 100 %. State schema 7,
decision rules 18, DSP revision 17, session protocol 7 and UI bridge 7 are **unchanged**. Auto
Compose's own state stays schema 2 (a layer gains `autoRange` and `wheel`; a state of 3.0.0 or 3.1.0
is read as it was and keeps the bend range it was saved with). A clip of 3.1.0 is read unchanged.
Verification: `../status.md` and `docs/VALIDATION.md`.

**Things were taken away at the owner's request** (see "Removed"). A project that used them opens
and plays as before.

### MIDI out of the plugin
- **The notes are dragged, not a button.** Selected notes dragged past the edge of the window become
  a drag of a MIDI file to the host (`{type:'dragMidi', ids}`); a part is dragged out by its chip or
  its block (`{part}`; Shift: `{}` = every part). The MIDI chip, the bend pill and the part menu's
  MIDI button are gone.
- **Always one track on one channel.** A file made from a clip set to one channel per note was
  written with a channel per note; a host splits that into a track per channel with one note each.
  `exportMidi` now always writes as "one channel" (`Mode::Single`), with the pitch-wheel range the
  bends need (RPN 0 at the start). Notes that sound together share one bend in such a file.
- **MIDI panel** (the toolbar's MIDI button): read a file, save a file, new clip, "Glides join
  notes", "Pass my playing on to the host"; what the host is sent while the clip plays (mode, range,
  channel) is behind a link.

### Legato
- **A glide into the next note is one note** (`bend::joinGlides`, `"legato": false` in the clip
  switches it off). Joined when the second note starts where the first ends (within 1/128 beat), in
  the same part and for the same instruments, at the pitch the first has reached (within 0.05
  semitones), with the pitch moving where they meet, not further than 24 semitones from where the
  chain began, and not when both carry an LFO. Pressure, slide, pan and controller lines are carried
  over. Applied when the clip is played, exported and dragged out. The page draws a tie.
- **The bend range follows the clip** (`"autoRange": true`): a chain of glides can need more than any
  one of its notes; `Clip::needed` is 2, 12, 24 or 48.

### The rack
- **Bend range "Auto"** per layer (default for a new layer): what the clip needs, or the instrument's
  own range where that was measured. `set("range", "auto" | number)`.
- **Does the instrument bend as far as it is told?** Listening (3.1.0) first measures the pitch
  wheel on channel 1 with the range set to seven semitones: `wheel` 0 = it keeps to what it is told,
  n = it bends n whatever it is told, −1 = no answer. A layer whose instrument bends less than the
  clip needs says so, and what to do.
- **Instruments only, as cards.** The list of "Add an instrument" is made by asking each VST3 file
  for its classes (the factory's class info, or `moduleinfo.json`); only those of the category
  Instrument are shown, one card per instrument, two to a row. A file that holds several is listed
  once for each (`{op:'add', path, which}`). Read on a background thread and kept in
  `%APPDATA%\Auto Audio\Auto Compose\instruments.json` by path and date.
- **The layer card.** An opened layer shows Side, Transpose, "Notes bend" (Together / Each note
  (MPE) / Each note (copies)), Bend range, Output and one line that says how it is and what, if
  anything, to do; keys and velocities are behind a link.

### In the roll
- **Listen tool** (H, beside the pencil): a press plays what sounds at that place and names the
  chord; on a note, that note alone. `{type:'listen', notes:[[pitch, offset], …]}` /
  `{type:'listen', off:true}`, up to eight notes, each on a channel of its own.
- **The arrow after a selected note:** dragged, the note goes on to the pitch under the pointer
  without a new attack (it is made longer and glides there).
- **Vibrato:** a dot at each end of its depth (pull one down: it grows, or dies away); a strip over
  it for its speed over time, with points (double-click adds, right-click removes) and a tick where
  every swing begins. `vib.spd` in the clip; `Vibrato::speed` in the engine.
- **Pitch points together:** Ctrl + right-drag puts a box round points; one dragged moves all,
  Delete removes all. A middle-click curves or straightens a stretch. Ctrl + R opens the ramp's choices.
- **The end of one of several selected notes** sets the length of all.
- **A stretch that repeats:** a drag in the ruler (`{type:'loop', from, to}`); the plugin's own
  transport turns round inside it, exact to the sample. A right-click takes it away. A click still
  sets where Play starts.

### Chords
- **A palette.** A press on a chord plays it and writes nothing; a drag places it (in the roll at the
  octave of the pointer, on the chord line from that bar or in the place of the chord there).
- **Every chord that fits** the selected notes, in a box that scrolls; **what could come next** after
  the chords before, in a second box (Close, Usual, Surprising); a phrase of four to drag in.
- **The wheel** has two rings: twelve roots, twelve kinds (the others in a list). Inversion, spread,
  octave and bass are behind "Voicing".
- **The chord line shows the chords the roll holds** (`chordsInRoll`): notes of the part that start
  together. A press selects and plays one; a right-click removes its notes.

### What 3.1.0 had left
- **A part in further places.** Ctrl + drag on a block: the part stands there as well (`also` of a
  part: distances in beats). It plays what the part plays, repeats included; moved by a drag, taken
  away by a right-click, written out with "Write out".
- **Several controllers at once.** Turning the lane to another controller keeps what was drawn for
  the one before (`ccx` of a note: a line per controller number), and it goes on sounding. Four at
  most (`Clip::ccMore`, `Note::more`; the rack's feeds pass them on like the first).
- **A signature that changes.** `sigs` of a clip: `{bar, sig}`, the signature from that bar on. Set
  with the signature list while the start marker stands in that bar. The ruler, the grid, the
  position, the block of a part, the metronome, the MIDI file (a time-signature event at each change)
  and what loaded instruments are told follow it.

### Settings
- Page sizes 175 and 200 %. "Follow the playhead" is a switch in the settings as well as a key.
  Listen has a key of its own (nineteen keys can be changed).

### Removed
- The MIDI chip, the bend pill, the part menu's MIDI button.
- The progression as an object of its own (start, fill, replace, complete, save, load, write by rule
  into the clip), the third ring of the wheel with its paging, "Any notes" as a mode. `prog` of a clip
  is still read and kept, and no longer shown.

### Repaired
- A note exactly at the end of the stretch the own transport repeats sounded one sample early.
- A layer was always told a bend range of two semitones unless it was changed by hand.
- The block of a part and a chord dropped on the chord line assumed bars of one length.
- Reading a MIDI file left the signature changes of the clip that was there.

## 3.1.0 — 19 December 2026 — Auto Compose: what 3.0.0 left open

MINOR release (new functions; nothing that worked is changed in how it is operated). It closes the
gaps that the check of 3.0.0 against the owner's brief found (`../status.md`, "The brief, line by
line"). Auto Mixer and Auto Master are unchanged in what they do; their page shares one component
that changed (a list opens at the right place under a page drawn larger or smaller, which only Auto
Compose can be). State schema 7, decision rules 18, DSP revision 17, session protocol 7 and UI
bridge 7 are **unchanged**. Auto Compose's own state stays schema 2 (a layer gains `out` and `mpe`;
a state of 3.0.0 is read as it was). A clip of 3.0.0 is read unchanged. Verification: `../status.md`
and `docs/VALIDATION.md`.

**The VST3 bus layout of Auto Compose changed:** it has eight stereo outputs instead of one (the
further seven are off until the host switches them on). A host that keeps the layout with the
project may ask about it when a project of 3.0.0 is opened.

### Transport
- **Pause.** The play button plays, pauses and goes on from where it was held (Space). Stop is its
  own button (Shift + Space) and goes back to the start marker. `{type:'pause'}`; the state reports
  `paused` and `start`.
- **Play from a place.** A click in the ruler sets the start marker (a right-click: the beginning);
  Play begins there, and a clip that is running goes there at once. `{type:'seek', beat}`,
  `{type:'play', value:true, from}`. Where the clip ends is set by dragging the flag at its end
  (before, a press anywhere in the ruler did that).

### A bend is heard while it is pulled
- Dragging an end or a point of a note's pitch line, or a stretch of a bent note, sounds the note
  at the pitch the handle is at, through the rack and (as a note and a pitch wheel) for the host;
  the wheel goes back once the note has faded. Not while the clip plays. It can be switched off in
  the settings. `{type:'audition', pitch, offset}` / `{type:'audition', off:true}`.
- A layer played through its pitch wheel is no longer left bent when playback stops in the middle
  of a bend (a key played next sounded out of tune): with nothing sounding, a bend from the clip
  now reaches the instrument.

### Chords
- **A chord of the progression keeps how it lies.** What the wheel's third ring is set to
  (inversion, close / open / spread, octave) is written with the chord when it is added, and
  changes the chosen chord of the progression at once. Root position, close, no octave still means
  "next to the chord before it". The chord line names the inversion (C/E). In the clip: `inv`,
  `st`, `oct` on a chord.
- **Hear a chord before adding it.** Every suggestion has a button that plays it where it would
  stand, after the chord before it; in the list view a right-click on any chord does the same.
- **Chords of the user's own.** "Your chords" in the chord panel: a name and the notes above the
  root (or the notes selected in the roll). Such a chord stands on the wheel, in the Stamp tool and
  among the chords found from notes, in every project; a clip that uses one carries it along
  (`kinds`). Notes that are a chord there is already are not added a second time.

### Notes
- **A drawn LFO.** A fifth shape: one cycle drawn in sixteen steps (drag across the bars; five
  shapes to start from). `vib.shape` 4 with `vib.wave`.
- **One more controller per note.** A fifth lane beside velocity, pressure, slide and pan, sent as
  the controller the clip names: modulation wheel, breath, foot pedal, volume, expression,
  resonance, release, attack, reverb or chorus. In the clip: `cc` (the number) and a `cc` line on a
  note. With a note that does not draw it, the controller goes back to rest.
- **Swing.** Quantize has a choice of swing (54 to 66 %): every second step of the grid comes late.
- **Vary.** A ninth note tool (Y): small differences in loudness and timing from note to note; each
  press makes others.
- **Scales of the user's own.** "Your scales…" at the end of the list of scales: twelve notes above
  the key note, each in or out; used in this clip only, or saved by name for every project. In the
  clip: `scale:'custom'`, `steps`, `scaleName`.
- **Time signatures.** One per clip, from 2/4 to 12/8: the ruler, the grid, the bar snap, the
  position, the lengths of chords and of repeats, the metronome (a tick on every beat of the
  signature, higher on the first), what the loaded instruments are told, and the MIDI file follow
  it; a MIDI file that names a signature brings it along. In the clip: `sig`.

### Parts as blocks in time
- A lane over the roll (the button beside "Parts"; shown by itself when there is more than one
  part) with one block per part. A drag moves the part in time with its notes (Shift: a copy; the
  arrow keys: a bar); the right edge pulled out repeats the part up to there; the Cut tool splits a
  part at a bar into two; the part's menu joins two parts, splits one at the start marker and
  writes repeats out as notes.
- A part repeats from the bar it begins in, not from the beginning of the clip, and up to where its
  block ends (`at`, `end` beside `rep`). A part of 3.0.0 that repeats its first bars plays as it did.

### The rack
- **Separate outputs.** Auto Compose has eight stereo outputs; a layer is sent to one of them
  ("Output" among the layer's settings) and stays on the main output while the host has not
  switched that output on (the layer says so).
- **Listening for MPE.** A VST3 instrument cannot be asked whether it bends its notes one by one,
  so it is listened to: when it is added, and on request ("Listen"), the plugin plays it one note
  and then two where nobody hears them, the second bent up on its own channel, and compares what
  sounds (`Core/MpeProbe.h`). Five answers: every note bends by itself; one bend moves all its
  notes; its notes bend apart but it keeps another bend range than MPE asks for (the range is
  named); it plays on its first channel only; and no answer, for an instrument that is silent or
  whose sound has no pitch. The layer says what was heard and, set to MPE, what to do about it; a
  new instrument that bends note by note is set to MPE by itself.
- **Memory.** What loading an instrument took (what the process held after, less what it held
  before), shown as "about … MB" under the processor share. Instruments are now loaded one after
  another, so that the figure belongs to one of them.
- Auto Compose itself, loaded as an instrument, keeps to the bend range it is told per channel (it
  kept to two semitones): played with MPE by another Auto Compose, its notes bend apart.
- The audio thread no longer waits for an instrument that is busy on the message thread (it is
  passed by for that block).

### Settings
- A second page in the help panel, kept in a file of the user's
  (`%APPDATA%\Auto Audio\Auto Compose\settings.json`): the size of the page (90 to 150 %), whether
  a bend is heard while it is pulled, and the keys of the six tools, the nine note tools, erase,
  fit and follow (press an action, then the key; a key that another action has changes hands with
  it). What a narrower window hides now follows the window as the page sees it, so a page drawn
  larger makes room the same way.

### Not built
A speed envelope for the LFO; release velocity; several controller lanes at once (there is one,
with a choice of controller); a change of time signature inside a clip; a part placed twice
without a copy; reading a melody to choose chords for it; latency compensation for loaded
instruments; choosing among several instruments of one file.

## 3.0.0 — 19 December 2026 — Auto Compose becomes an instrument: its own piano, a rack for VST3 instruments, parts, the chord wheel; Auto Mixer on a group or on the whole song

MAJOR release (a redesign of how Auto Compose is operated: it was an effect that sent MIDI, it is
an instrument that makes sound). Decision rules **18** (the bus rules of Auto Mixer), state schema
**7** (Auto Mixer keeps its scope), UI bridge **7** (`mixScope`, `{type:'scope'}`). DSP revision 17
and session protocol 7 are **unchanged**; Auto Master is unchanged; an Auto Mixer on one track
decides exactly as in 2.6.0. Auto Compose's own state is schema 2 (a rack beside the clip; a state
of schema 1 is read). Host parameters: Auto Compose gains `Volume` at the end (2 in all); Auto Mixer
13 and Auto Master 29 as before. Verification: `../status.md` and `docs/VALIDATION.md`.

The owner's brief for this release is the conversation kept as `Redesign Auto Compose Instrument
VST.html` beside this folder (a sketch of the layout, a first prompt, then a revised one). What of
it is built, what is built differently and what is not built is listed in `../status.md`; nothing
is described here that was not run.

### Auto Compose

| Area | Change |
|---|---|
| **An instrument** | `IS_SYNTH TRUE`, VST3 category `Instrument`, one stereo output and no input (`BendProcessor`, `CMakeLists.txt`). It still takes MIDI in and still sends the clip to the host as MIDI where the host takes MIDI from an instrument. Plugin code `AuNb`, bundle id `audio.auto.NoteBend` and the state tag `NoteBend` are unchanged, so the clip of an earlier project is read; whether a host puts an instrument where an effect stood is the host's matter and was not tried |
| **Its own piano** | `Source/Core/Piano.h`: an additive model, no samples. Partials a little sharper than whole multiples (string stiffness, rising up the keyboard), a hammer that makes soft notes duller, partials that die away separately and the high ones first, a louder first moment, two strings a fraction of a cent apart from the middle up, a short thump, dampers on release (none above the top octave and a half), 32 voices, a pitch offset per voice so that the notes of a chord bend apart. It sounds the moment a note is drawn, with no other instrument and no routing. It took the place of the "built-in tone" of 2.6.0 (the `audition` field of a clip is read and dropped) |
| **The instrument rack** | `Source/Bend/InstrumentRack.*`, `Source/Core/Rack.h`. Up to eight layers: the piano and VST3 instruments of the user's, loaded inside the plugin (`JUCE_PLUGINHOST_VST3`). Every layer plays the clip unless a part is routed elsewhere; what the layers play is added together. A layer has a level in decibels, a side, mute and solo, a range of keys and of velocities, a transposition, its own window (the instrument's editor), replace and remove, and shows its level and its share of the processor |
| **Three ways of bending** | Per layer. *Wheel*: one channel and the instrument's pitch wheel, for any instrument; notes that sound together share the bend of the newest. *MPE*: one channel per note at 48 semitones, for an instrument with MPE switched on. *Copies*: two to eight copies of the instrument, one note each, so chords bend apart with any instrument; a copy that has been silent for three seconds and is sent nothing is not run. The rack hears the clip in one form (one channel per note) and each layer's feed turns that into what its instrument takes; the piano follows every bend by itself. Whether a VST3 instrument supports MPE cannot be asked through the hosting library, so it is the user's choice and the page says so |
| **Loading without stalling audio** | Instruments are made, shown and destroyed on the message thread; the audio thread gets the list of layers as one object and hands the old one back. Nothing is locked or allocated while audio runs. A layer is shown as loading while its file is opened; the piano steps aside when the first instrument of the user's is ready and comes back when the last is gone, until the user mutes or unmutes it themselves |
| **Saved with the project** | Every layer with its settings, the instrument's description and its own state. An instrument that is not on the computer is shown as missing, in its place, and its state is saved again unchanged. A host that saves from another thread gets the rack as it was about a second earlier |
| **The list of instruments** | The VST3 files of the usual folders, by name, without loading any: a bundle that lists its classes says whether it is an instrument; what loading a file once showed is remembered in `%APPDATA%\Auto Audio\Auto Compose\instruments.json`; the rest are listed as not opened yet. An effect is turned away with a sentence on its layer |
| **Parts** | A clip holds its notes in parts (a lead, a bass line, chords), up to sixteen: name, one of six colours, mute, solo, a stretch that repeats to the end of the clip (1, 2 or 4 bars), the instruments it plays on. One part is edited at a time; the others stay in the roll, dimmed, and a press on a dimmed note makes its part the one that is edited. A part can be copied, removed with its notes, and dragged out or saved as MIDI by itself. A MIDI file with several tracks is read as that many parts, named as the tracks are. Not built: parts as blocks on a timeline (moved, split, joined) |
| **The right button** | A right-click deletes the note under it; a right-drag erases every note it crosses (the first one at the press); each is one step back. The menu that a right-click opened is now behind the last button under a selected note |
| **The chord wheel** | `UI/src/compose/wheel.jsx`. Twelve roots in fifths with the key note at the top (the ring turns when the key changes), the kind of chord on a second ring (33 kinds, eleven to a turn), a third ring for how the chord lies (inversion, close / open / spread, the octave, a bass note), and the chord in the middle: a press plays it, a drag carries it into the roll (its notes, in the octave under the pointer) or onto the ruler or the chord line (a chord of the progression). The panel floats over the roll and is moved by its head, folds to its head, or docks in the side column; a list view holds the chords of the key, borrowed chords and any chord by name, for small windows and the keyboard |
| **Chords from notes** | Twelve dots round the wheel are the notes a chord must contain: the notes selected in the roll, or the dots that were pressed. With one note there are many chords, with every further note fewer; roots and kinds that cannot hold the notes go dim, and a list ranks the chords that can, each with the notes it still needs ("Add E") or "These notes, as they are". One or two notes are never called a chord. A button writes the missing notes beside the selected ones |
| **What comes next** | Three ways of weighing the same chords: *Closest* (the fewest notes move), *Balanced* (the usual step, as in 2.6.0), *Unexpected* (chords from outside the key that still lead somewhere), drawn from the key, from the key of the same name, or from all (which adds the fifths of the chords of the key; a chord from outside the key that is such a fifth is expected to resolve). A phrase of four is written by rule in the chosen way; no chord follows itself and the last one leads back. Fixed tables and distances between chords: no model, the same answer every time |
| **More kinds of chord** | Elevenths, thirteenths, major 7 ♯11 and five altered dominants (33 kinds; 22 before). They are named, recognised from notes and offered on the wheel |
| **The chord line** | The progression lies over the roll in time, one block per chord, as long as the chord lasts: a press chooses a chord (the wheel then replaces it), a drag moves it (Shift: a copy), its right edge sets its length, a right-click removes it. It took the place of the row of slots in the panel |
| **Transport** | The tempo of the clip's own transport, repeat and a metronome (a tick on every beat of the plugin's own transport, higher on the first of a bar) stand in the toolbar. The loaded instruments are given the transport that runs: the host's, or the plugin's own |
| **MIDI out of the plugin** | The MIDI chip drags the whole clip (every part that plays, repeats written out); a part's menu drags or saves that part; a grip under the selected notes drags those notes, from the bar the first is in. The file carries a track name and a time signature. The page that sets how the host is sent MIDI is now called "MIDI out" |
| **Layout** | Toolbar (tools, undo, transport, Chords, Instruments, MIDI out, the MIDI chip, help); a row of parts with the grid, key and scale on its right; the roll with the chord line under its ruler; the lanes; the side column (320 px) with the rack and, docked, the chords. `DESIGN.md` records it |

### Auto Mixer

| Area | Change |
|---|---|
| **One track, a group, the whole song** | A new choice of what the instance stands on, on the landing page and as three icons beside the tabs (`mixScope`). On a bus (rules 18, `decideBus` in `Brain.h`) the sum of several tracks is mixed: headroom (6 dB under the peaks of the song for Auto Master, 3 dB on a group), the tone of the sum against the limits the master uses for the kind of music (a third of the way, at most 2.5 dB), what builds up where the tracks overlap between 200 and 500 Hz, a band near 90 Hz that gives way only while drums and bass hit together, one gentle compressor over all of it, the low end of the song in mono. A group of voices is filtered under its lowest voice and de-essed together. Nothing that belongs to one track is applied (phrase riding, click repair, breath control, the room), and loudness is left to Auto Master |
| **Outside the balance of the tracks** | An instance on a bus carries the tracks; it is not one of them. It leaves the session (it is not counted, balanced or coordinated) and neither reads nor writes the live interplay of the tracks, so the lead voice does not duck the bus and the bus does not mask the tracks |
| **Vocal and instrument mixing** | Unchanged. On a group bus the two tabs name a group of voices or of instruments; for the whole song there is no such choice. What the plugin can know is what plays through it: an instance on one track still learns of the others only through their own instances, as before |

### Not changed
Auto Master; the audio of Auto Mixer on a track; the installer's design.

## 2.6.0 — 9 December 2026 — Auto Compose: simple bends for any instrument, MIDI drag, any chord with suggestions and saving; review fixes

MINOR release (new tools and a new panel in Auto Compose; new fields in its clip). Decision rules 17,
DSP revision 17, state schema 6, session protocol 7, UI bridge 6 and the host parameters are
**unchanged**; Auto Mixer and Auto Master process audio exactly as in 2.5.0. Auto Compose's clip
gains optional fields (below); a clip written by 2.4.0 or 2.5.0 is read unchanged, and its saved
state tag, plugin code and VST3 class ids are the same. Verification: `../status.md` and
`docs/VALIDATION.md`.

The owner asked for three things in Auto Compose: fewer options, the way of working of MIDISketch
(eliotonic.com; its documentation, product page and host guides were read for this release), and
chords that are simple to choose, with suggestions for what comes next. What of MIDISketch is in
Auto Compose and what is not is listed in `../status.md`. Nothing of its look, names or code is
used: the interface is this suite's own design system.

| Area | Change |
|---|---|
| **No inspector** (Auto Compose) | The 288 px inspector with its three tabs (about 25 fields) is gone. A note is edited on the note; a tool has at most two choices; what is left to set once is in one Output popover (mode, bend range, channel, repeat, follow, pass-through, built-in tone, tempo, MIDI files). The page with the chord panel open holds about 70 controls, toolbar included |
| **Tools** | Pencil (V, M), Bend (P; called Point in MIDISketch), Select (E, H), Cut (C), Brush (B), Stamp (S). The pencil is in the hand to begin with. Erasing is a gesture, not a tool: right-drag, or hold X. The hint line under the roll says what the tool in the hand does |
| **Bending made simple** | A selected note shows five buttons under it: slide in, bend, slide out, vibrato, straight. One click each; a second choice replaces the first. The Bend tool (P) bends a note with one drag: press it where it should bend and pull up or down. Everything below (points, handles, curves) is still there for finer work, but none of it is needed to bend a note |
| **Any instrument** | The default output is one channel and the pitch wheel, which every instrument understands; it is now called "Any instrument" and comes first (MPE is the second choice, for instruments that support it). The bend range is on **Auto**: it is the smallest of ±2, ±12, ±24, ±48 that holds the widest bend in the clip (vibrato and curves included), follows the bends as they are drawn, is sent to the instrument when playback starts and is written into the MIDI file. A range chosen by hand is a limit, as before. With one channel, notes that overlap share the newest note's bend; chords whose notes bend apart need MPE |
| **MIDI dragged into the host** | The MIDI chip in the toolbar is dragged onto a track: the plugin writes the clip as a MIDI file (notes, bends, range, pressure, slide, pan, in the current output mode) and hands it to Windows as a file being dragged (`dragMidi`, `DragAndDropContainer::performExternalDragDropOfFiles`). A click on the chip saves the file and shows it, as Export did. Files are written to `Documents\Auto Audio\MIDI` |
| **Pitch points** | Double-click a note: a point on the line (Ctrl: where the pointer is). Alt + click: a point there. Drag: Shift whole semitones, Ctrl between the notes, Alt off the grid. Double-click or right-click a point: gone. A label beside the pointer says the note and the offset while a point is dragged. The start of a note now also drags sideways (trims the start; the end stays) |
| **Curves** | Bezier handles on points (`i`, `o` in the clip; `Point::hasIn/hasOut` in `Bend.h`, solved by bisection, time never runs back). Alt + drag a stretch of line curves it (the middle follows the pointer), also on a note with no points; Alt + click a point gives it a mirrored pair; a handle drags mirrored, or alone with Alt; a click on a handle, or Alt + double-click on the stretch, makes it straight. The former bow and ease of a segment are still read and played |
| **A bent note** | With the pencil, a quick drag moves the stretch of line under the pointer (its two points together); holding still for a third of a second first moves the whole note |
| **LFO (vibrato)** | Pulled out of a rail above the selected note: the distance is the depth. On the note afterwards: the crest line (depth, with its value in semitones), a box for the number of cycles (drag; Alt between whole cycles), the shape (sine, triangle, saw, square), two posts for where it runs, and depth points on the line (double-click adds, right-click removes). L applies the last LFO or takes it off. The right-click menu bakes it into points. Engine: depth up to 48 semitones, `end`, `env`, shapes 2 and 3 |
| **Note tools** (beside the roll) | Ramp (R; six ready-made lines), LFO (L), Strum (G; up or down, three spreads), Join (J), Chop (K; pieces of 1/4 to 1/32), Detune (U; 2, 3 or 5 voices, needs MPE), Arp (A; four patterns, four steps), Quantize (Q). A click applies the tool as it was last used; the notch beside it opens its choices, and a choice replaces what the tool just did (one undo step) |
| **Brush and Stamp** | Brush paints one note whose line follows the hand (on the notes of the scale while pitch snap is on). Stamp places a chord on the clicked note: in key (triad or seventh of the scale), or one of 22 named chords in three families, in any inversion; the wheel chooses chord, Shift + wheel inversion, Ctrl + wheel family; a dashed outline shows what a click would place |
| **Expression lanes** | Velocity, Pressure, Slide, Pan under the roll; the panel's top edge drags. Click under a note adds a point (to every selected note there), drag paints, right-click removes, right-drag wipes. Engine: slide is CC 74 and pan CC 10, per note in MPE; a note without a line puts its channel back to rest (pressure 0, slide and pan centred), which also ends pressure left over from an earlier note |
| **Keyboard** | As MIDISketch: Shift + ↑↓ semitone (every note when none is selected), Ctrl + ↑↓ octave, ←→ grid step (Shift a beat, Ctrl a quarter step), Alt + ↑↓ the selected point by 10 cents, arrows alone move the view, Ctrl + B / Shift + B duplicate after / before, Ctrl + D select none, Ctrl + Q simplify, Shift + P hide points. The wheel now scrolls up and down, Shift + wheel sideways |
| **Bend range** | See "Any instrument". The toolbar shows mode and range (`Bend ±2`, `MPE ±48`); with a range chosen by hand a bend stops at it and the hint line says so |
| **Chords** | A panel, not a tab. Pick a first chord; it is written into the roll and sounded, and the panel lists what could come next, best first, each with one reason ("Lift", "Tension, pulls home", "Leads back to C"). A chord in the progression is changed by choosing it and choosing another, or removed. "Write one for me / Finish it for me / Add four more" completes whole phrases of four. The voicing follows the chord before as the roll holds it (the voices move as little as they can). The suggestions are fixed tables of how chords follow one another in major and in minor keys, adjusted for the place in the phrase and for what was just heard: no model, no service, the same answer every time |
| **Any chord, any length** | A chord is a root and a kind (`{r, q}`; 22 kinds: triads, sus, power, sevenths, sixths, ninths), so a progression can hold anything: the chords of the key as triads or as sevenths (one switch), three chords borrowed from the key of the same name (in D major: B♭maj7, C7, Gm7), or any root with any kind from two dropdowns. A chosen chord can have a length of its own (¼ bar to 2 bars) and the chords after it move. Up to 512 chords; the row of chords scrolls inside the panel. Numerals are counted from the key note (♭VI, ♭VII). A change of key moves every chord with it. A progression kept by 2.5.0 as degrees is read as the triads of the key |
| **Only what changed is written** | Changing, adding or removing a chord writes that chord only: the chords before and after keep their notes (those after move in time when lengths change), so chord notes edited by hand elsewhere stay. Notes drawn by hand are never touched |
| **Chords from the roll** | Chord notes changed by hand are recognised (`identify`: every root and kind tried against the notes, the lowest note deciding between equals): the panel shows the chord they now make and keeps it; notes that make no known chord are flagged on their chord. "Read from the roll" turns the notes in the roll (the selected ones, or all) into the progression: notes that start together are a chord, each lasts until the next begins; nothing is rewritten |
| **Saved progressions** | The bookmark in the panel: a name saves the progression with its key; a click on a saved one writes it. Kept by the plugin in one file of the user's (`%APPDATA%\Auto Audio\Auto Compose\progressions.json`, command `library`, handed back with the clip), so it is there in every project and every instance; the preview page keeps it in the browser |
| **Chord audition** | `preview` takes up to six pitches (`pitches`), so a chosen or stamped chord sounds as a chord |
| **Meters** (Auto Mixer, Auto Master) | One family everywhere (`.meter-track`, `.meter-fill`, `.meter-hold`, `.meter-scale`): the smooth bar of the main page also in the level and limiter panels, in place of the LED segments. The output scale's marks stand at their true positions (-60, -36, -12, 0); the peak-hold mark no longer sinks below the level. Drawing only; what is measured is unchanged |
| **Loudness** (Auto Master) | The loudness scale shows the last 30 seconds of short-term loudness above its bar, on the same axis, with the goal through both (measured values only; an unmeasured stretch is a gap). In a short card it sheds its key, then its history, then becomes one row, and is now visible in Simple, Advanced and Expert at 980×720 and 900×600 |
| **Large and small windows** (Auto Mixer, Auto Master) | At large sizes the automatic card uses its height: the Mixer lists its modules one to a row, the Master's history fills the card. At 640×520 and 720×560 the page no longer scrolls: a compact layout keeps two columns, with every control still there |
| **Removed from Auto Compose** | The Erase tool (a gesture now), the nine named progressions and the chord options for inversion, octave, arpeggio pattern and write position (voicing is automatic, the Arp tool arpeggiates, a progression starts at bar 1), number fields for start, length, velocity, point value and vibrato rate, delay and fade (all on the roll now; an old clip's delay and fade still play) |

## 2.5.0 — 9 December 2026 — Auto Compose, chords and progressions, one design system, cleanup

MINOR release (a new view and new controls in the interface; a rename). Decision rules 17, DSP
revision 17, state schema 6, session protocol 7, UI bridge 6 and the host parameters are all
**unchanged**: no audio code was touched. Verification: `../status.md` and `docs/VALIDATION.md`.

| Area | Change |
|---|---|
| **Note Bend is Auto Compose** | The plugin's name everywhere a user or a host shows one: `PRODUCT_NAME`, the VST3 bundle and module (`Auto Compose.vst3`), `getName()`, the window, the page, the installer, the exported MIDI file (`Auto Compose <date>.mid`), documents and tests. Deliberately unchanged, so that hosts and saved projects still recognise the plugin: plugin code `AuNb`, bundle id `audio.auto.NoteBend`, the state tag `NoteBend`. The VST3 class ids of this build equal those of Note Bend 2.4.0 (compared from `moduleinfo.json`). CMake target `AutoCompose`, test `AutoComposeIntegrationTests`, page `UI/dist/compose.html`, sources `UI/src/compose/`; the C++ classes keep the name of what they are, the bend engine (`Source/Bend`, `Core/Bend.h`) |
| **Chords and progressions** (Auto Compose) | A Chords tab: the seven chords of the clip's key and scale, built by stacking every other note of the scale (so a chord never leaves it), as triads or sevenths, named with Roman numerals and chord names. Voicing (inversions), octave, an optional bass note, block chord or arpeggio (up, down, up and down), chord length from one beat to two bars. Nine progressions stored as scale degrees, so each follows the key and scale. Everything is written into the roll as ordinary notes at a write position that moves on; one chord or progression is one undo step; the clip grows by whole bars when needed. A chord written over a chord replaces it (notes carry an optional `ch` mark in the clip text); a note drawn by hand is never replaced. Scales with fewer than seven notes are harmonised with the major or natural minor scale they belong to, and no scale with the major scale of the key; the panel says which. `UI/src/compose/model.js`: `harmonyOf`, `chordSemis`, `chordLabel`, `chordPitches`, `chordNotes`, `writeChords`. The processor reads the notes as before: no engine change |
| **Inspector tabs** (Auto Compose) | Notes are drawn with square ends, so notes that meet at a bar line no longer overlap; the field Tempo without host is Own tempo. Note, Chords, Setup. Selecting a note brings Note forward and letting go returns to Setup; the Chords tab stays while chords are written. The former Output section is Instrument |
| **Design system** | `UI/src/system`: `tokens.css`, `controls.css`, `components.jsx`, shared by the three pages and mirrored in the installer. Graphite surfaces (`#0D0E10` to `#2D3238`), black wells for everything drawn from the audio, white hairlines, one accent per product (Mixer `#63CFE0`, Master `#A99CF7`, Compose `#F2B45E`), green = automatic or done, amber = held by hand, red = bypassed or failed. Segoe UI Variable with a display cut for titles and figures; no text under 10 px (it went down to 8 px). Three authored product marks. Decisions in `../DESIGN.md` |
| **Auto Mixer page** | The automatic card names its two scopes: **This track** (modules at work, with their number) and, among the three facts, the **Song** (the session); the listening choice keeps its names Whole song / Quick 20 s. New knob (flat cap, crisp pointer, arc in the accent) |
| **Auto Master page** | A loudness scale in the automatic card: short-term as a bar, integrated as a line, the goal as a mark; shown whole or not at all (a container query), never cut. The two knobs of the Custom profile are labelled Goal and Ceiling |
| **Installer** | The same system natively: a mark and an accent per plugin, the destination in a well, a light primary button, states for ready, working (with "2 of 3"), done, error and remove. The folder is checked before anything starts; the window says when Windows will ask for permission; it fits small and scaled screens (never larger than the work area, rows wrap and scroll). Installing Auto Compose removes `Note Bend.vst3` from the same folder, and puts it back if the new bundle cannot be put in place. Fixed: a silent uninstall ignored `--no-register` |
| **Responsive** | The workspace stacks its graph over its controls under 760 px. Meter captions and fact labels no longer cut off at the default size. Auto Compose's inspector is 288 px and narrows in three steps to 224 px; its tabs drop their icons when narrow |
| **Performance** | No SVG glow filter on knobs and chips, one shared gradient for every knob cap instead of one per knob, no backdrop blur behind the workspace. The Auto Compose page no longer contains the Mixer stylesheet (31 kB of CSS, was 70 kB) |
| **Build** | Tailwind CSS removed (no utility class was in use; its reset is 14 lines of `tokens.css`): the interface build is esbuild alone and writes only the two embedded pages. `scripts/build-windows.ps1` loads the Visual Studio environment itself, builds with Ninja by default, and takes the JUCE source from `build-deps/juce-src` when it is there. `installer/build-installer.ps1` packs from `build/`. `scripts/corpus-levels.py` no longer points at a folder that does not exist |
| **Removed** | Two stale build trees configured for a path that no longer exists, duplicate preview pages at the top level, intermediate files in `UI/dist`, the 2.4.0 installer, the original prompt documents. The list with reasons is in `../status.md` |

## 2.4.0 — 7 December 2026 — vocal and instrument mixing apart, Note Bend, one installer

MINOR release. Decision rules **17**, session protocol **7**, UI bridge **6**; DSP revision 17 and
state schema 6 unchanged (one optional property, `mixKind`). Host parameters **14** / 30: Auto Mixer
gains one parameter at the end, De-ess. A third plugin, **Note Bend**, and one installer for the
suite. Saved projects open as before.

### Added

| Change | Detail |
|---|---|
| Vocal mixing and instrument mixing | Auto Mixer is two tools. A new instance opens on a landing page with one question, "What is on this track?", and two equal choices: a voice, or an instrument (keys V and I). After that two equal tabs in the header switch between vocal mixing and instrument mixing; the landing page itself shows no tabs. Each tab has its own deck (vocal: Intensity, Presence, Body, Air, De-ess, Room; instrument: Intensity, Focus, Punch, Warmth, Width, Air), its own control groups and its own modules (no transient shaper on a voice, no de-esser on an instrument). The level switch and the three snapshots moved from the header into the deck they act on |
| What the choice does (rules 17) | Vocal mixing treats the track as a voice whatever it measures like. Instrument mixing never does: no de-essing, no breath or mouth-click control, no phrase riding, no plosive control, and the session never takes the track as the lead voice, also when it sounds or is named like one (a synth lead, a flute). Switching tab decides again at once from what was already heard. Without a choice the rules infer as before |
| De-ess control | A knob on the vocal deck and a host parameter: down to none of the automatic de-essing, up to twice of it plus a quarter of the range, so it also acts where the analysis found no excess |
| Projects saved before 2.4.0 | Open on the tab their plan belongs to. The tab is only shown, not applied: nothing is decided again and the session is not balanced again until the user chooses |
| Note Bend | A new plugin: an effect with MIDI output. A piano roll in which a note is its own pitch line. A note is drawn as a ribbon that follows where its pitch goes; its two ends and every point on it are handles. A click with the pencil places a note; a double-click breaks the ribbon with a point; dragging a point or an end bends the note; the end also drags sideways for the length. Ctrl lands between the notes of the scale, Alt leaves the grid, Alt and a drag on the ribbon curves a stretch. Point, cut and erase tools; J joins the selected notes into one that glides; L puts a vibrato on or takes it off (depth, rate, start, growth, tempo-synced or not, sine or triangle in the inspector); six ready-made lines; Shift and a drag takes a copy; right-click menu; box select; velocity and pressure lanes; scale lock with eleven scales and eight ragas; grid with triplets; undo and redo; wheel pans, Ctrl and Alt with the wheel zoom, Z fits, F follows the playhead; the ruler sets the clip length |
| What Note Bend sends | Notes, pitch bend and channel pressure, in time with the host (or with its own transport when the host is stopped). Two ways: one channel with one pitch bend, which works with almost every instrument (when notes overlap, the newest sets the bend), or one channel per note (MPE), so the notes of a chord bend apart. The bend a note starts with is sent before the note. The bend range is set in the plugin and must be the same on the instrument; the plugin sends it (RPN 0) when playback starts. Incoming MIDI passes through. Esc stops every note. A built-in tone lets the lines be heard with nothing connected. The clip is saved with the project, written as a MIDI file with its bends, and read from the notes of a MIDI file |
| One installer | `AutoAudio_2.4.0.exe` (6.4 MB) carries the three plugins and installs them in one window: a row and a switch per plugin, the folder, one button. Each row fills in and is ticked as its plugin lands. It asks Windows for permission only when the folder needs it, replaces an installed copy only once the new one is complete, registers the suite under Installed apps and removes it again from there. `--silent`, `--dest`, `--pick`, `--uninstall` for unattended use. Built with the C# compiler that is part of Windows (`installer/build-installer.ps1`) |

### Changed

| Change | Detail |
|---|---|
| Session protocol 7 | The snapshot an instance publishes carries its kind of mixing, so the session's lead voice is a track under vocal mixing when there is one |
| Font | The interface names Segoe UI first; a font that was named but never shipped is gone from the list, so the page looks the same on every machine |
| Buttons | Buttons step down when pressed; text selection and the text cursor take the suite's colour |
| After the design review | Dim text is lighter (it measured under 4.5:1 on raised panels); the selected tab is marked with an outline and a tint like every other selection, so the filled button stays the page's one action; the landing page shows no state pill and no pass buttons; in Note Bend the name of a note stands clear of its ribbon, the scale keeps its name at every width and the zoom buttons are solid; the installer says "Installed to" when it is done |

### Vocal mixing: what is there and what is not

| Already done by the rules | Not built |
|---|---|
| Hum removal; click repair and mouth-noise reduction; plosive control; clearing a muffled voice; de-essing at the measured sibilance; phrase-by-phrase level riding; compression timed to the tempo; harshness and resonance control; breath control; reduction of recorded room after phrases; room and tempo delay sized for a voice; the lead held against the music; other tracks dipping for the voice | Pitch correction; a doubler for choruses and backing voices; a dynamic band for nasal or boxy tone (800 Hz to 1.5 kHz); spectral noise reduction (hiss under the voice while it sings); a separate treatment for backing vocals (darker, wider, further back) |

### Not done, and why

| Item | Reason |
|---|---|
| Free Bezier handles on every point | A stretch of the pitch line is shaped by one bow value and an ease switch (Alt and drag, or the right-click menu), which the engine evaluates exactly as the page draws it. Two free handles per point would need a different curve model in the engine |
| Vibrato drawn as an editable overlay with its own depth and speed envelopes | Vibrato is a set of values per note (depth, rate, start, growth). It is drawn in the ribbon as it will sound |
| Hosting an instrument inside Note Bend | It is an effect that sends MIDI; the instrument stays where it is in the host |
| Dragging the MIDI file out of the window | The page runs in an embedded browser that cannot start a file drag. Export writes the file and shows it in its folder |
| An entry under Installed apps on this machine | The plugins were installed by the installer run silently with `--no-register`. Running the installer by hand adds the entry |

## 2.3.0 — 7 December 2026 — a page that holds still, one figure for the session, lighter instances

MINOR release. UI bridge **5**. Decision rules 16, DSP revision 17, session protocol 6 and state
schema 6 are unchanged (one optional child, `asked`, is added to the saved state). Host parameters
and latency are unchanged. Saved projects open as before.

### What was wrong

| Seen | Cause |
|---|---|
| The page "glitches" while the song plays and is calm when it stops | Every background pass (a refinement, a session balance, a check) changed the title and the state pill, showed and hid the progress bar (moving the button under it), emptied the meters and the spectrum for a few seconds, and the chips of the processing chain grew and shrank with their live figures and wrapped to a second line. A session was balanced again whenever any track changed, and every track then ran a full new pass even when its answer was the same; the pass counter in the screenshots climbs from v16 to v25 for that reason |
| The meter strip lies over the foot of the graph and of the automatic card | The row of the two cards had a fixed minimum height (22% of the window) that was smaller than the automatic card |
| "Playing together" lists the same track twice | The screenshots show two Auto Mixers on one channel (the host's tabs "1 - Auto Mixer" and "2 - Auto Mixer 2"). The second one heard the first one's output and the two were balanced against each other as if they were two tracks |

### Changed: the main page

| Change | Detail |
|---|---|
| Layout | Three rows: header, stage, deck. In the stage the graph stands over the meter strip, both equally wide; the automatic card stands beside them and is as tall as the two together, with its three facts level with the strip. The stage is never smaller than what it holds, so no card can lie over another; a window too small for everything scrolls |
| Nothing moves while audio plays | The progress bar, the status text (two lines), the legend entries, the note under each readout and the reset button of the deck keep their place when they have nothing to show. The Auto button has one height in every state. Checked by the interface suite: every card and the button are measured through a whole pass and at five window sizes |
| One state, said once | The title and the pill change only between waiting, listening, balanced (or mastered), paused and standing by. A pass that is being verified in the background is one line under the title ("Checking the result · 47% of the 8 s check") and the progress bar |
| Meters and spectra stay | A pass starts the plugin's two meters afresh. The page keeps the last measurement on screen until the new one is there |
| Findings removed | The list of decisions is no longer on the main page. It is on the result page (header button), on each chip of the automatic card (hover) and in each module of the workspace |
| "Playing together" removed | The session is one of the three facts of the automatic card: "Session: 4 tracks", or "This track" when no other Auto Mixer plays the song. What it means is on hover |
| At work | On a track the automatic card lists the modules that are active as chips of fixed size. A chip lights its dot while its module acts. No changing figures |
| Three facts | Seconds analysed, confidence, session (tracks) or, on the master, whether Auto Mixer tracks are linked. The pass counter is gone from the page |
| Responsive | From 1000 px down the header drops the snapshots and shortens the compare button; from 860 px the meter strip folds to three by two and the legend keeps only the audio lamp; from 720 px the stage stacks. In short windows paddings and knobs shrink first and notes are dropped last. The centre of the header is centred on the window whatever stands beside it |

### Added

| Change | Detail |
|---|---|
| Two on one channel | An Auto Mixer that is fed by another Auto Mixer on the same channel recognises it (its input is, bit for bit, the other one's output, at the same place in the song, on a channel of the same name) and stands by: it does not listen, takes no part in the session, keeps the settings it had and says "Already on this track". The first one says that a second one follows. When the first one is removed the second one works by itself. A bus that is fed by one track alone is a different channel and is not affected |
| Live state (bridge 5) | Between full states the plugin sends only what moves with the audio (`partial: true`: meters, reductions, progress, the two measurements). The full state goes out when a pass, a command or a host parameter may have changed it, and four times a second besides. `session: {tracks, coordinator}`, `standby` and `followed` are new; the `tracks` list is gone |

### Changed: the engine

| Change | Detail |
|---|---|
| The same answer is not applied twice | A session answer within a tenth of a dB of the last one (every value within a five-hundredth of its range, every switch equal) changes nothing. An answer equal to what already plays is noted without a pass |
| A refined track keeps its balance | An analysis that is refined while a session balance plays is handed to the session; the balance keeps playing until the answer arrives (30 s at most, or until the session has gone). Before, the track fell back to its own level for the eight seconds of a check, then moved again |
| Opening a project | What the session last asked of a track is saved with the project, so the first playback after opening does not start a pass on every track |
| Meters only while they are read | The input and output meters of a track run while its window is open, while a pass is verified and while the loudness-matched comparison is on. A settled track with its window shut keeps only its long listen |
| Analysis worker | Measurements are turned into figures ten times a second of audio instead of after every 512 samples; the two rate constants of the click detector are no longer computed for every sample; the 16 kHz encoder-cut filters run on Auto Master only (tracks never used them); the worker wakes 50 times a second instead of 100 |
| Related-track checks | Polarity and alignment share one correlation per pair. A screen over every eighth value ends unrelated pairs before the full sum. A pair found unrelated three times running is looked at every 16 s. No allocation per check |
| Session bookkeeping | The full snapshot of an instance (measurements, plan, reasons) is stored only when it changed; otherwise five values are written in place. An instance reads its group in place and copies it only when it is the coordinator of a settled group whose make-up changed |
| Song map | Only rows in use are summed, and the result is worked out once per half second for the whole process instead of once per instance |
| Audio thread | The analysis FIFO is published once per block instead of once per sample |
| Editor | No state is built while the window is not on screen |

### Measured (this machine, synthetic material, 48 kHz)

These are timings of the parts that changed, compiled from the 2.2.0 and the 2.3.0 sources and run
on the same synthetic material (`scripts/bench.cpp`, two runs, the larger figure of each pair shown). They
are not a profile of the plugins inside a host.

| Work | 2.2.0 | 2.3.0 |
|---|---|---|
| Analysis worker of one track, per second of audio | 55 ms (always) | 8.6 ms on a settled track with its window shut; 27 ms while its window is open or a pass is verified |
| The same for 30 tracks | about 1.6 processor cores | about 0.26 core with the windows shut |
| Related-track check of one unrelated pair | 0.22 ms | 0.03 ms |
| Related-track checks of 30 tracks, per 2 s, on the host's interface thread | 290 ms (14.5% of the thread) | 3.7 ms (0.2%) once the pairs are known to be unrelated; 26 ms (1.3%) during the first six seconds |
| Session bookkeeping of 30 tracks, per second, on the host's interface thread | 30 ms | 0.6 ms |

### Not done, and why

| Item | Reason |
|---|---|
| One Auto Mixer for all instruments | An insert effect hears only the channel it sits on. One instance for the song would need every track routed into it by hand and could not act before each track's fader. The instances agree among themselves instead, and the page shows the session as one figure |
| Skipping the engine on silent tracks | Rooms, delays and release tails outlast the input, and most hosts already suspend plug-ins on silent channels |
| A shared analysis thread for all instances | It would change the threading of every instance at once and cannot be judged without a loaded host project. Each instance keeps its own worker, now with a third of the work when nothing is open |

## 2.2.0 — 12 November 2026 — master and tracks linked, alignment, breaths, encoded-peak safety, result page

MINOR release. Decision rules **16**, DSP revision **17**, session protocol **6**; state schema 6
(new values are optional properties), UI bridge 4. Host parameters **13 / 30**: Auto Master gains
one parameter at the end, Dither. Latency unchanged from 2.1.0. One new control (Dither) and one
new button (the result page); everything else is automatic.

### Added

| Change | Detail |
|---|---|
| Auto Master hands cuts to the tracks | The two products are separate modules, so they now share a small block of memory named after the host process (`session::MasterLink`). Auto Master writes half of each tonal cut it decided for the whole mix (low end, low mids, treble) over the ten live bands. Each Auto Mixer takes it on in the bands it causes: in full when it carries half of the band or more, proportionally less otherwise. While tracks answer, Auto Master makes only the other half itself, so nothing is corrected twice. Lifts are never passed on |
| Delay alignment | The tap that tracks share is finer (below 1.5 kHz at about 5600 values a second) and the lag is read between the values. A track that carries the same source as another (correlation 0.7 or more) and arrives 0.1 to 6 ms early on three checks in a row is delayed by that much; the late track is left alone. Saved with the project. The polarity check of 2.1.0 now tells a cancelling pair from one that is half a period apart |
| Breath control | On voices: sound that is 14 to 45 dB under the phrase before it, noise-like (carried by what lies above 1.5 kHz) without being a sibilant, and lasts longer than 80 ms is lowered by up to 6 dB and restored within 60 ms. Never removed |
| Drum hits | On drum tracks the attack emphasis acts on hits only: while a hit is carried by what lies above 6 kHz it is a cymbal or hi-hat and is left as it is |
| Bass notes | The analysis files the level of every low note under that note. A note whose usual level stands 3 dB or more above the others rings (instrument or room) and is cut in a narrow band by six tenths of its excess, up to 5 dB. A note that is only played more often is not affected. Resolution is the 12 Hz of the analysis, about two semitones at 80 Hz |
| Encoded-peak safety | The output meter also measures the peak of the signal cut off at 16 kHz, as lossy encoders cut it (`Features::codecPeak`). When that exceeds the ceiling, the output is lowered by the excess, up to 1.5 dB. This is an estimate of one cause of encoder overshoot, not a run of a real encoder |
| Dither | A choice on Auto Master (Stereo & Output): off, 16 bit or 24 bit. Adds triangular noise of one step so the rounding of the host's export does not distort. Off by default, because the plugin cannot see the word length of the export |
| Result page | A button in the header writes one page in plain words to `Documents/Auto Audio/Reports` and opens it: what was heard, before and after figures, every decision with its reason, what was checked, and for a track the other tracks it plays with and what each was taken as |
| Album mode | `AutoMasterIntegrationTests --album <folder> <out>` masters every song, picks the one closest to the average tone as the anchor and masters the others again with the anchor's master as reference (same loudness, tone within 3 dB). In the plugin the same is done by choosing the anchor's master as the reference recording |

### Changed

| Change | Detail |
|---|---|
| Balance targets from real mixes | The stems of 144 professionally mixed songs (MUSDB18 seven-second excerpts, Zenodo record 3270814) were measured with the plugin's own loudness meter (`scripts/corpus-levels.py`). Against the vocal: drums -3.3 dB (half of the songs between -5.6 and -0.8), bass -4.5 (-7.3 to -1.1), the whole instrumental +2.2 (+0.8 to +4.4). The targets were -1.5, -4 and +1 and are now **-3, -4.5 and +2**, each within 2 dB. The finer parts (kick, snare, guitar, keys, backing voices) have no such measurement behind them |

### Not done, and why

| Item | Reason |
|---|---|
| Reading the whole song without playback (ARA) | It needs the ARA SDK and changes how the plugin is inserted in the host (on audio events, not on the channel). It cannot be built responsibly without the host to test in. The existing way to learn without playback is to give the plugin the audio file |
| Levelling every single drum hit | It needs about 20 ms of look-ahead on every track to know a hit's level before it sounds. Only the attack emphasis was made hit-aware |
| A corpus of raw multitracks with their finished mixes | The measured set has four stems per song, already mixed. It calibrates level relations; it cannot show how Auto Mixer treats raw recordings |

## 2.1.0 — 12 November 2026 — the tracks judge each other: balance by part, unmasking, sections, one room

MINOR release (new stages and rule families; nothing a saved project relies on is broken).
Decision rules **15**, DSP revision **16**, session protocol **5**; state schema 6 (new values are
optional properties, older projects load and sound as before until they are analysed again), UI
bridge 4, host parameters 13 / 29. **Reported latency grows by 23 samples** in both products (the
oversampled saturation). No new control: everything below is decided automatically and explained
in the list of decisions. The work follows `docs/ENHANCEMENT_ANALYSIS.md`; what was left out is
listed at the end.

### Added: mixing

| Change | Detail |
|---|---|
| What a track is (rules 12) | The name the host gives a track is evidence: "Lead Vox", "BGV", "Kick", "Snare", "OH", "Drums", "Tabla", "Bass", "Gtr", "Piano", "Strings", "FX", "Instrumental" and many spellings of them are recognised (`partFromName`). A name is believed only when the audio allows it (a "Bass" without low end is decided from the measurements). The user's Role still decides first |
| Balance by part (rules 12) | Every part has a place relative to the lead voice (dB of gated loudness, with a tolerance): backing voice 7 under, kick 4, snare 5, drums as a whole 1.5, bass 4, guitar 7, keys 8, strings and pads 10, percussion 10, cymbals 11, effects 13, an instrumental mix 1 over. A track outside its range is moved to half the tolerance inside it; a track inside is left alone. Without a voice the same relations hold between the instruments. A lift that the track's peak headroom does not allow is taken from all the others. Replaces "the lead sits 1 dB above the loudest other track" |
| Unmasking across all tracks (DSP 12) | Each Auto Mixer publishes the level of its output in ten bands (45 Hz to 8 kHz) with a priority: lead voice 4, drums 3, bass 2, accompaniment 1, effects 0. A track dips a band by up to its depth (accompaniment 3 dB, bass 2.5, drums 1.5, effects 4, the lead never) while a track of higher priority is active in that band and this track stands within 9 dB of it or above. The dips rise in 40 ms and fall in 200 ms; where the voice dip or the kick dip of 1.2.0 already acts only the remainder is added |
| Backing voices (rules 14) | A second voice next to the lead is a backing voice (7 dB under); two or more are placed left and right in turn |
| Sections of the song (DSP 15, rules 15) | The tracks record the energy of the song over its timeline together (cells of two seconds). Once half a minute is known, each track follows how full the present section is: accompanying tracks become up to 0.8 dB fuller and stereo ones 10 % wider in the fullest sections, and every room closes by up to 30 % there and opens by as much in sparse ones |
| Polarity between related tracks (DSP 16) | Each track writes its signal below 350 Hz to the session. Two tracks whose low bands correlate strongly within 1.5 ms carry the same source; when that correlation is negative on three checks in a row the later track is turned over, and says so. Saved with the project |
| One room (rules 13) | Tracks of one session that carry a room share its decay time, chosen from the tempo (two and a half beats, 0.8 to 2.2 s). A voice's room answers after 60 ms and is cut above 7 kHz, so the voice stays in front |

### Added: sound

| Change | Detail |
|---|---|
| Room (DSP 13) | The four comb filters are replaced by a feedback delay network: eight delay lines of unrelated lengths mixed through an energy-preserving matrix, two of them read at a slowly moving position, six early reflections, pre-delay, a darker return. Decay 0.5 to 2.6 s. Level matched to the earlier room |
| Limiter (DSP 13) | The gain no longer drops in one step when a peak enters the look-ahead: it follows the mean of the last look-ahead's worth of envelope values, a ramp that ends as the peak leaves. The ceiling still holds exactly (tested with random peaks) and the latency is unchanged |
| Saturation (DSP 13) | Runs at twice the sample rate through a linear-phase half-band filter (47 taps). Measured with a 9 kHz tone driven by 6 dB: 30 dB less fold-back, level unchanged. Without drive the stage is an exact delay |
| Soft clipper of the master (DSP 13) | Moved into the limiter's four-times oversampled stage |
| De-esser (DSP 14) | Finds each sibilant by how far its range dominates the signal, not by level, so quiet and loud phrases are treated alike (measured: the same reduction for a sibilant 26 dB quieter) and vowels pass untouched. Acts as a bell where this singer's sibilants were measured (`Features::sibilantHz`, 5 to 9.5 kHz) |

### Added: mastering

| Change | Detail |
|---|---|
| Kind of music (rules 13) | The limits inside which the tone is left alone follow the music: acoustic, beat-driven with a strong low end, a dense band sound, orchestral, or general song-based music. The same low end that is trimmed in general music is kept in beat-driven music |
| Treble on the sides (rules 13, DSP 13) | When a dark mix with a wide, mono-safe image is brightened, a quarter of the lift is taken out of the centre and up to 2 dB is added to the side signal only |

### Verified

Core suite 691 365 checks (4 873 new), covering every item above with synthetic signals; both
integration suites; the three interface suites. See `docs/VALIDATION.md` for what was not run.

### Not done from the analysis, and why

| Item | Reason |
|---|---|
| A test corpus of professional multitracks | Needs several gigabytes of downloads and licence checks; the project's own material folder no longer exists. Every result here is from synthetic signals |
| The master reporting to the tracks | Auto Master and Auto Mixer are separate modules that share no memory; it needs a channel between processes and a host session to prove it |
| Breath control | A breath and a quiet "h" or "f" look alike to a detector. Without recorded voices to test on, a stage that lowers them would be a guess |
| Delay alignment between microphones | Only polarity is corrected. The low-band tap resolves 0.7 ms, too coarse to align microphones |
| Hit-by-hit drum treatment, note-by-note bass levelling, pitch check | Not started |
| Four-band linear-phase master dynamics, codec overshoot prediction, dither, album mode | Not started |
| Whole-song reading through ARA, the result page, one character choice for the session | Not started |
| The user's own fader balance as evidence | Not possible: the plugins sit before the host's faders and cannot see them |

## 2.0.0 — 12 November 2026 — two products only

MAJOR release. A third plugin for stem separation, added in 1.3.0 and changed in 1.4.0 and 1.4.1,
has been withdrawn together with its sources, engine, tests and documentation; a project that has
it inserted will report it as missing. Those three releases changed nothing in Auto Mixer or Auto
Master, so their entries are no longer kept here.

Auto Mixer and Auto Master are unchanged in behaviour: state schema 6, decision rules 11, DSP
revision 11, session protocol 4, UI bridge 4, host parameters 13 / 29. Saved projects of both load
and sound as before.

### Corrected

| Item | Detail |
|---|---|
| The 1.2.0 note on the supplied stems | It called the four Teliyadhe stems "accurate exports, not a separation". A later comparison showed they were themselves made from the finished song by a separation tool. They add up to the song, but they are not the original recorded tracks |

### Added (documentation)

| Item | Detail |
|---|---|
| `docs/ENHANCEMENT_ANALYSIS.md` | An analysis of where mixing and mastering can improve and a proposed order of work. Nothing in it is implemented yet |

## 1.2.0 — 11 November 2026 — tracks that react to each other, mouth-click remover (rules 11, DSP 11)

MINOR release (new stages, no control added, saved projects load unchanged). Decision rules 11,
DSP revision 11; state schema 6 (new optional properties), session protocol 4, UI bridge 4 and host
parameters 13 / 29 are unchanged. Reported latency is 8 ms (was 2 ms).

### Added

| Change | Detail |
|---|---|
| Live link between the Auto Mixer instances of a project (`Session.h` `LiveBus`) | Each playing track publishes three numbers of its output per block (voice-band envelope, low-end envelope, 3 s power) with what it is and its transport position; lock-free, inside the host process, no routing. Nothing moves unless a matching track plays at the same transport position |
| Room for the lead voice | While a voice track sings, every accompanying track dips by up to 2.5 dB around 2.5 kHz (drums 1 dB), following the voice's own envelope (30 ms in, 250 ms out) |
| Kick and bass | While a drum track's low end hits, a bass track's range below 150 Hz steps aside by up to 3 dB for the length of the hit (3 ms in, 90 ms out) |
| Voice against the music | The lead voice follows the 3 s level of the other tracks: lifted by half of what the music gains against it, lowered when the music falls away, within ±3 dB; the usual balance is learned while both play |
| Mouth-click remover (replaces the mouth-noise reducer) | Looks 5 ms ahead. A burst above 2 kHz that rises 12 dB over the recent level of that range and is over within 4 ms is a click, at any level, also on top of a sung note: the range is turned down 16 dB under a smooth window, in the delayed signal. Longer bursts are consonants and pass. The range is separated with a linear-phase filter, so the body of the voice is never altered |
| Harness | `--stem-check <song> <folder>` (do the stems add up to the full export, per band, and do they bleed into each other); the vocal scan counts short ticks at any level; the session render runs all stems side by side so the live link is part of the result |

### Fixed

| Problem | Fix |
|---|---|
| A full song or an instrumental bounce on a track was "voice-like" and never a "dense full mix" (real mixes measure a spectral flatness of 0.03–0.05, the rule wanted 0.08) | A mix needs a flatness of 0.02 and no stream of onsets; a voice never has a real share of energy below 120 Hz |
| Drum kits got a static treble cut ("harsh treble") because cymbals are bright | No static treble cut on percussive material; the calm band still acts on a narrow build-up |
| Automatic-only values (echo reduction of 1.1.0, the live-link depths) were not saved with the project | Saved as optional properties of the plan |

### Measured on the Teliyadhe material

| Measure | Result |
|---|---|
| Stems against the full export (`Teliyadhe Final.mp3`) | The four stems add up to the song: correlation 0.997, residual −22 dB (two MP3 encodings), gain 0.3 dB, no lag; stems are unrelated to each other (correlation at most 0.08). They add up to the song (see the correction in 2.0.0: they are not the original recorded tracks) |
| The user's export | −10.6 LUFS, true peak +1.05 dBTP (over full scale), crest 13.1 dB; tonally it is the plain sum of the stems (0.3 dB RMS difference) |
| Automatic master from the stems | −14.0 LUFS, −1.16 dBTP, crest 14.8 dB; 1.3 dB RMS from the export's tone (0.9 dB fuller at 70–90 Hz … 3.3 dB less at 8 kHz) |
| Vocal, short ticks (any level) | Raw 397 (146 audible) → 1.1.0 processing 232 (126) → 1.2.0 96 (33); tick energy −17 dB against the raw stem |
| Vocal, impulsive clicks / phrase spread | 26 → 6; 8.4 → 4.9 dB |
| Damaged stems against the clean result | Master tone 3.9 → 0.9 dB, loudness error 1.7 → 0.0 LU, balance 1.1 → 0.1 dB |

## 1.1.0 (first built as 0.11.0) — 11 November 2026 — rescue of a careless first mix (rules 10, DSP 10)

The plugins now correct the faults a rough first mix carries without being asked: wrong levels,
lopsided channels, a muffled or washy voice, clipping, a quiet or leaning mix. Decision rules 10,
DSP revision 10; state schema 6, session protocol 4, UI bridge 4 and host parameters 13 / 29 are
unchanged, and there is no new control: every stage is automatic and explained in the decision
list. On clean material no rescue stage engages (the result from the user's clean stems is the
1.0.0 result).

### Added

| Change | Detail |
|---|---|
| Left / right balance (measured: `balanceDb`) | One source that is louder on one side is centred (the louder channel is turned down to match, the level restored); a lead voice and a bass are always centred; a recording on one channel only is placed on both speakers; true stereo material keeps its picture and only a tilt above 2.5 dB is levelled, by half, at most 4 dB. Auto Master centres a mix that leans by more than 1 dB (at most 4 dB) |
| Recorded room / echo on a voice (measured: `tailMs`, the time a phrase ending takes to fall from 10 dB to 25 dB below the phrase) | Above 220 ms the tail after each phrase is turned down by up to 9 dB by a new tail stage in the transient shaper (held notes pass); no room or delay is added to a voice that already carries one |
| Muffled / thin voice | The 2–6 kHz region is compared with the body of the voice (250 Hz–1.5 kHz). More than 19.5 dB under: up to +6 dB of presence at 3.5 kHz and up to +5 dB above 6 kHz. Less than 4 dB under: up to −4 dB of presence |
| Levels | Track gain range ±24 dB (was ±12 dB); a mix is raised by up to 20 dB (was 8 dB) while its noise floor stays under −48 dBFS |
| Master: peaks before loudness | Peaks that would overrun the limiter budget are first taken up by soft clipping (1.5 dB) and firmer band compression (2 dB); only the rest lowers the drive |
| Master: closed loop on the goal | Verification compares the measured output with the goal and raises the drive (while the limiter has room) or takes it back, up to 3 dB |
| Wider corrections where the fault is large | Low-mid cut up to 6 dB on tracks (drums keep 3 dB), treble up to ±5 dB on tracks, low / body / treble up to ±4 dB on the master, calm band up to 6 dB on tracks. Thresholds are unchanged, so ordinary material gets what it got before |
| Robust character | Width is judged as if the channels were level-matched; a drum kit is never voice-like (treble above the mids, dense onsets); a bass or a drum kit is never inferred as the lead |
| Verification | A deliberate treble or low-end correction is no longer undone by the brightness and low-loss gates; the bus-headroom estimate accounts for a balance correction |
| Harness | `--degrade <folder> <out>` writes deliberately damaged stems; `--features <file>` prints the full measurement of any file |

### Measured: deliberately damaged stems against the clean result

The four Teliyadhe stems were damaged (vocal −12 dB, right channel a further −6 dB, −9 dB above
3 kHz, a 1.2 s room at 40 %; bass +8 dB into hard clipping with +8 dB at 250 Hz; drums −16 dB with
+9 dB at 400 Hz; ensemble −4 dB, left a further −5 dB, +8 dB at 3.5 kHz), mixed and mastered
unattended, and compared with the unattended result from the clean stems.

| Measure against the clean result | Damaged, unprocessed | Rescued |
|---|---|---|
| Master: tonal distance (RMS over 40 Hz–12 kHz) | 3.7 dB | 0.9 dB |
| Master: loudness error | 1.6 LU (true peak +0.7 dBTP, clipped) | 0.3 LU (−13.7 LUFS, −0.96 dBTP) |
| Master: left / right balance error | 1.1 dB | 0.1 dB |
| Vocal: balance error | 6.2 dB | 0.4 dB |
| Vocal: tail (15 dB of decay) | 330 ms | 90 ms (clean result 110 ms) |
| Vocal: tonal distance | 3.7 dB | 2.0 dB |
| Track level errors (vocal / bass / drums / ensemble) | 5.5 / 8.5 / 5.8 / 2.1 dB | 1.8 / 0.2 / 1.2 / 0.2 dB |
| Bass: clipped runs | 9 | 0 |

Not recovered: an equaliser mistake inside an instrument (the boom on the bass, the boxiness on
the drums, the harsh bell on the ensemble: 0–9 % of the tonal distance). Without knowing how the
instrument is meant to sound, a rule cannot tell such a fault from the instrument's own tone; the
master corrects what the faults add up to in the mix.

## 1.0.0 (released as 0.10.0) — 11 November 2026 — the voice: levelling, click repair, mouth noise (rules 9, DSP 9)

After the user's listening note on the Teliyadhe vocal ("not uniform, some clicks"). Decision
rules 9 and DSP revision 9; state schema 6, session protocol 4, UI bridge 4 and host parameters
13 / 29 are unchanged. Everything here was measured on the raw vocal stem against the processed
one with the new `--vocal-scan` tool (level spread, impulsive clicks with their size and time,
mouth-noise bursts by duration and level).

### Changed

| Change | Detail |
|---|---|
| Voice levelling (rules 9) | A voice-like lead with a phrase-level spread above 6 dB is levelled: the rider's strength grows with the spread, and an uneven voice (spread above 10 dB) is held at a ratio of at least 2.5:1 after the rider. Previously a voice with a high crest factor got no riding at all |
| Level rider (DSP 9) | Rides toward a long-term reference (12 s, seeded from the first second) instead of a 1.8 s average, cuts loud phrases within 20 ms and lifts quiet ones over 300 ms so a consonant never overshoots, lifts by at most 2 + 4·strength dB and cuts by at most 2 + 8·strength dB, and never lifts silence (below −45 dBFS) |
| Click repair (DSP 9) | Triggers from −44 dBFS instead of −34 dBFS (quiet clicks in gaps), accepts events up to 32 samples, repairs a span from 8 samples before to 24 samples after the detected spike (codec-smeared clicks ring past it), and in a quiet gap (below −40 dBFS) erases the span with a raised-cosine dip instead of interpolating. For a voice-like lead the repair is always armed |
| Mouth-noise reducer (DSP 9, new stage after the repair) | Short bursts of the band above 4 kHz that appear between words (lip smacks, tongue clicks) are dipped by 18 dB for their duration (at most 12 ms, 1 ms attack, 10 ms release); sibilants are longer and louder and pass. Armed with the click repair |
| Harness | `AutoMixerIntegrationTests --vocal-scan <file>`: 400 ms and 1 s level spreads, click events with time and size, mouth-burst histograms |

### Measured on the Teliyadhe vocal

| Measure | Raw stem | 0.9.0 processing | 0.10.0 processing |
|---|---|---|---|
| Phrase level spread (1 s windows) | 8.4 dB | 8.4 dB (no riding) | 6.3 dB |
| Short-window spread (400 ms) | 12.2 dB | 12.2 dB | 9.3 dB |
| Impulsive clicks | 26 (−7 … −26 dB) | 26 (repair not armed) | 8 residuals (−20 … −32 dB) |
| Mix bus / master | | −18.4 LUFS / −14.0 LUFS | −18.8 LUFS / −14.0 LUFS, TP −1.13 dBTP |

## 0.9.0 — 11 November 2026 — whole-song listening, rules 8 from real material, evaluation harness

The first release tuned on real material. Decision rules 8; state schema 6, DSP 8, session
protocol 4, UI bridge 4 and host parameters 13 / 29 are unchanged (the saved state gains the
listening mode).

### Added

| Change | Detail |
|---|---|
| Whole-song listening | The plugin keeps measuring for the entire song and re-decides after every further minute of active audio and once more when the song ends (transport stop, or 3 s of silence), whenever the fuller picture materially differs from what plays. Each refinement is written into the decision list with the seconds it used |
| Listening mode | *Whole song* (default): the audio passes untouched while the song plays through once, then the first decision is made from everything heard. *Quick 20 s*: decide after 20 active seconds and keep refining. Switch in the automatic card; saved with the project; `listen` bridge command, `listenMode` and `heardSeconds` in the state |
| Evaluation harness (`Tests/PluginTests.cpp`) | `AutoMixerIntegrationTests --stem-info <folder>` describes stems (level, low-frequency share per 10 s, correlation of each stem with the sum of the others); `--mix-session <folder> <out> [extraSeconds] [exclude…]` runs one Auto Mixer per stem as a session (plays the song once, stops so the instances decide, plays again for verification and balance), renders every processed stem and the summed mix and writes `scorecard_mix.json`; `AutoMasterIntegrationTests --master-file in.wav out.wav` masters a file, renders it through the live chain and measures the result (`scorecard_master.json`) |

### Fixed (rules 8, found on the user's stems)

| Problem | Cause | Fix |
|---|---|---|
| Session headroom trimmed every track by 15 dB; the mix landed at −32 LUFS and the master could not recover it | The bus peak was estimated as the coherent sum of all track peaks plus 6 dB each | The bus peak is the loudest track plus 5 dB per decade of track count plus 1 dB; the shared trim keeps it under −3 dBTP and is never deeper than 6 dB (0.9 dB on the test song) |
| A sparse bass, a wide pad and a dynamic vocal were "percussive" | Percussive meant a crest factor of 15 dB or more | Percussive means onsets: at least 3 per second, or 1 per second with a high crest factor; the slower compressor attack for peaky material now follows the crest factor directly |
| Attack sharpening on bass, vocal and pad, then halved by verification | Same trait | Sharpening needs at least 2 onsets per second and no voice character, at half the former amount |
| A low voice and a kick-heavy groove were "low-register foundation" | Energy below 180 Hz above 55 % | A foundation has over half its energy below 100 Hz, or over 55 % below 180 Hz with a centroid under 200 Hz; dense high-crest onsets are never a bass |

## 0.8.0 — 10 November 2026 — sidechain keying, level panels, filters off until clicked, no knob flicker

After the user's sixth review. DSP revision 8, decision rules 7 and session protocol 4: the
`Settings` image gains `sidechain`, `scAmount` and `scDepth` (77 fields), `Features` gains
`sidechainDb`, and Auto Mixer gets a sidechain input bus. State schema 6 is unchanged (new
fields default when absent); host parameters stay 13 / 29.

### Added

| Change | Detail |
|---|---|
| Sidechain keying (Auto Mixer) | A second, optional stereo input bus "Sidechain". With *Sidechain key* on, the compressor's detector blends the track's own level with the sidechain level by *Key amount* (0 = track only, 1 = sidechain only) and its reduction is capped by *Duck depth* (0–24 dB). The key must be routed by the host; the controller head shows *Key −xx dBFS* or *No sidechain signal*. Auto Master has no sidechain: a master has no other track to key from, so the three values are hidden there |
| Automatic sidechain rule (rules 7) | When the sidechain carries a signal above −50 dBFS during analysis, the track is keyed from it automatically: ratio at least 2:1, threshold 12 dB under the track's peak, duck depth 6 dB (3 dB for a declared vocal, never for drums), with the reason written into the decision list. Analysis measures the sidechain level with a 1.5 s follower |
| Level panels | Gain, Output and Limiter show a channel-strip box: Input and Output as stacked L / R LED bars with a numbered −60 … 0 dB scale, peak hold and the numeric level, plus a vertical reduction bar with its own scale on the limiter |
| Test | `PluginTests.cpp` `sidechainTests`: the bus accepts stereo, a loud key against a quiet track drives the compressor (capped by the duck depth), the level and presence are reported, key amount 0 ignores the key |

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| Equaliser curve rose again at the far right | Display responses were computed at 48 kHz and folded back above 20 kHz | Display responses are computed at 96 kHz; the low-pass and high-pass contribute nothing at their extremes (20 kHz / 20 Hz), draw as a straight line with a dimmed node, and a click on the dimmed node activates the filter (16 kHz / 40 Hz) as in current equalisers; double-click returns it to automatic |
| Knobs flickered back on release | On release the page dropped its local value before the plugin's next state echoed the new one | Local edits stay until the plugin echoes them (or 600 ms pass); drags now send live, throttled to about 30 per second, so the audio follows the knob while it moves |

### Changed

| Change | Detail |
|---|---|
| Compressor workspace | Two rows of three large knobs (threshold, ratio, attack · release, key amount, duck depth) so the column never scrolls in a short window; switches for Dynamics on and Sidechain key. Every graph module with up to six values uses the large knob in rows of at most three (multiband: crossovers and low-band ratio over the three band amounts); below 700 px tall they shrink a little |

## 0.7.2 — 10 November 2026 — edge-to-edge bands, stereo field, free compressor handle, LED meters

Interface only, after the user's fifth review.

| Change | Detail |
|---|---|
| Equaliser and dynamic EQ bands | Curves are sampled from the plot's left edge to its right edge (beyond the 20 Hz–20 kHz labels), so band fills reach the borders without the diagonal closing edge that showed as a dark triangle |
| Equaliser matrices in narrow windows | Columns are sized by their content and the two blocks never stack, so the knobs are not cut off or scrolled in a 960 px wide plugin window |
| Stereo module | A goniometer-style image field fills the box: a vertical line is mono, a circle is fully wide, pan shifts it; L / M / R marks, rings and diagonals; correlation bars above, phase chips centred below; width, high-band width and pan as large knobs |
| Compressor and glue | The threshold point moves freely: left / right sets the threshold, down / up raises / lowers the ratio (arrow keys likewise); the ratio square still sets the slope. Under the plot, centred: an LED-style gain-reduction bar with a dB scale and the current / peak values, replacing the history line |
| Gain and output modules, limiter | In L / In R / Out L / Out R as channel-strip LED bar meters (green → amber → red by position, peak hold, dB scale); the limiter adds a vertical limiting bar |
| Knob sizes | Modules with a graph use large knobs when they have up to six values (compressor, multiband, limiter, stereo) and an extra-large knob for a single value (glue); matrices keep small knobs |

## 0.7.1 — 10 November 2026 — matrix spacing

Interface only. Matrix cells (equaliser, dynamic EQ) keep a clear gap between knobs; a held small
knob's release pill reads `auto` with the automatic value in its tooltip, so pills never touch;
below 1200 px wide the cells tighten and the graph yields a little width so both equaliser blocks
stay side by side at 1100×700.

Equaliser graph: the high-pass and low-pass bands draw their response as a line only (no filled
wedge at the ends), and curves are clipped by the plot instead of clamped at ±12 dB, so they leave
the view smoothly instead of flattening. Every graph instance now uses unique SVG ids for its clip
paths and gradients (a shared id resolved to the main-page graph and hid the workspace curves).

## 0.7.0 — 10 November 2026 — movable shelves, release-on-return, smooth curves, aligned rows

After the user's fourth review inside Studio Pro. DSP revision 7 and session protocol 3: the
`Settings` image gains four frequency values (`lowHz`, `presenceHz`, `highHz`, `airHz`, defaults
180 / 3000 / 6000 / 12000 Hz = the former constants), so the field table has 74 entries and linked
instances must run the same protocol. State schema stays 6 (new fields default when absent);
rules 6, UI bridge 4 and host parameters 13 / 29 are unchanged.

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| A value dragged back to its automatic value stayed "manual" | A commit always held the field | A commit within 1/150 of the knob's travel of the automatic value (log scale for Hz) releases the field instead, in the page and in the processor; a click on a graph node without movement never commits |
| Shelf and presence bands moved only up and down | Their frequencies were constants in `Dsp.h` | The low shelf, presence bell, high shelf and air shelf have frequency fields (40–600, 800–8000, 1500–12000, 5000–18000 Hz); their graph nodes drag in both axes; the engine smooths the frequencies like every other value |
| Graph curves looked segmented | ~100 straight segments | 200 samples per curve joined as Catmull-Rom cubic Béziers, `shape-rendering: geometricPrecision`; the dynamic bells and the compressor curve likewise |
| `AUTO` pills in a row sat at different heights | Labels of one or two lines | Workspace knob labels reserve two lines and bottom-align, so values and pills line up |

### Changed

| Change | Detail |
|---|---|
| Equaliser workspace | Two side-by-side band × (Frequency, Gain) matrices (High-pass, Low shelf, Body, Mid · Presence, High shelf, Air, Low-pass) with the band colours; clicking a row selects its node |
| Tests | `PluginTests.cpp`: a hand-set value away from automatic reads manual; brought back it is released, never a bypass. `SurfaceTests.cjs` reads the mock's automatic value when choosing the nudge direction; shelf frequency nodes covered |

## 0.6.0 — 10 November 2026 — explicit locks and bypasses, Auto re-decides tweaks, pro-grade graphs

Interface and control-layer semantics, after the user's third review inside Studio Pro. Processing
contracts are unchanged (state schema 6, rules 6, DSP 6, session protocol 2, UI bridge 4, host
parameters 13 / 29); the saved state gains two optional attributes (`lockGroups`, `offGroups`)
that older states do without.

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| Returning a module's only knob to 0.00 by hand switched the module off | "Bypassed" was derived: every held field at its bypassed value | Module bypass and module lock are explicit per-module flags (`offMask`, `lockMask` in the processor, persisted as group ids). A hand-set value is reported as `manual`, never as a bypass or a lock. Older states derive the flags once on load |
| A manually tweaked value made its module read "locked" | Same derivation | Groups report `manual` (amber) separately from `locked` (explicit Lock) and `bypassed` (explicit switch) |
| Pressing Auto after tweaking changed nothing the user had touched | Plain tweaks were held through every pass | A pressed Auto listens afresh and re-decides every value except locked and bypassed modules; tweaks are released so the new pass can set them (self-started passes still keep holds) |
| A / B / C and other labels sat off-centre; Processing / Original changed width | Flex content not centred; auto width | Segmented buttons centre their content; the bypass toggle has a fixed width |
| Release pill wrapped in narrow cells; focus drew a rectangle round graph nodes | Default wrapping and outline | `nowrap` on the pill; focused nodes brighten their disc instead of an outline |

### Changed

| Change | Detail |
|---|---|
| Main-page equaliser | In Advanced and Expert the graph on the main page is itself editable (drag, arrow keys, double-click to release); it no longer navigates to the workspace |
| Graphs | Equaliser and dynamic EQ draw every active band's own response in its colour (filled and outlined), the selected band brighter, the summed curve white with a glow; decade grid with labelled frequencies and ±dB scale; the compressor plot fills the area under its curve, marks the live input / output point on the curve, and keeps its gain-reduction meter and history under the square plot |
| Rotary knob | Tick scale around the ring, single value arc with a soft glow, rim-lit cap, longer pointer; `auto` is a green pill of the same height as the amber `auto 0.00` release pill, in the workspace as well as on the deck, so rows never change height |
| Dynamic EQ workspace | The sixteen values form a band × parameter matrix (Frequency, Q, Depth, Trigger per band; row dots in the band colours; clicking a row selects the band) that fits without scrolling |
| Controls tab | Direct processing values alongside the macro knobs: pan, high-pass and low-pass on the mixer's Level & Image group; high-pass and low-pass on the master's Tone group |
| Auto Mixer on a bus | Unchanged: an Auto Mixer instance on the master bus listens to and balances that bus like any track; Auto Master handles the final master |
| Tests | `PluginTests.cpp`: a pressed Auto releases plain tweaks and keeps locks; a value set by hand to its neutral reads as manual, not bypass. Browser suites: manual chip, auto pills in the workspace, the dynamic EQ matrix, filters in the Tone group |

## 0.5.2 — 10 November 2026 — centred labels, editable main graph, steady deck, single-ring knobs

Interface only, after the user's second review of the plugin inside Studio Pro.

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| Labels sat low inside tabs, chips, pills and buttons | Chromium renders "Segoe UI Variable Text" with offset vertical metrics; buttons inherited a loose line height | Font stack is Inter → Segoe UI → system; every button, tab, chip, pill and state label is a flex box with `line-height:1` and fixed height, so its text is centred |
| A moved knob looked double-layered | The held-knob rule set a fill on the open arc path, so the value arc was filled as a wedge over the ring | The arc only strokes; only the tip dot is filled |
| The deck changed height when a knob moved | The `auto` hint was plain text while the release control is a pill; the *All to auto* button appeared only when needed | `auto` is a pill of the same 16 px height as the release pill; the reset button always occupies its slot (invisible until something moves) |

### Changed

| Change | Detail |
|---|---|
| Main-page equaliser | In Advanced and Expert the graph on the main page is itself editable (drag, keyboard, double-click to release) instead of opening the workspace |

## 0.5.1 — 10 November 2026 — card strip and controller box, knob and scrollbar polish

Interface only, after the user's review of 0.5.0 inside Studio Pro; every processing contract is
unchanged.

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| Huge "undo" boxes under moved deck knobs in the plugin | The small-height rule that shrinks deck knobs (`.deck .knob svg`) also matched the icon inside the release pill | Knob sizing rules target `svg[role=slider]` only; the release control is a compact amber pill (`auto 0.00`) with a 9 px icon |
| Knobs drew two rings | A stroked housing circle sat outside the value track | One ring: the track with the value arc over it, pointer cap inside; hover and focus use the ring and an outline |
| Browser-default scrollbars | No scrollbar styling | Thin themed scrollbars (`scrollbar-color` and `::-webkit-scrollbar`) everywhere |

### Changed

| Change | Detail |
|---|---|
| Controls and Modules tabs | Back to the card strip the user asked for: effect / group cards centred in a row of five; when more than five exist, left and right arrows page the strip one card at a time (the picked card is kept in view). Module cards carry the round on / off switch, name, hint and state (active / not needed / locked / bypassed); group cards show how many controls moved |
| Controller box | One box under the strip holds everything for the picked card. Modules with a graph (equaliser, dynamic EQ, multiband, compressor, glue, limiter, stereo) split it: graph on the left (58 %), every value of the module on the right as centred rows of knobs (filters / shelves / bells; band 1–3 / calm; crossovers / bands) plus its switches; modules without a graph centre their knobs and switches; gain and output show in / out level meters. The head carries the module switch, state chip, live reduction meter, Lock and Module to automatic; the foot shows the decisions that mention the module. Nothing in the box scrolls at the five sizes of the brief except the dynamic EQ's sixteen knobs at 900×600 |
| Compressor workspace | Gain-reduction meter and history sit under the square transfer plot |
| Browser suites | Target the card strip (`.fx-card[data-id]`, Previous / Next cards), the controller head and the head toggle (`<Name> enabled`; the card switch keeps `<Name> module`) |

## 0.5.0 — 10 November 2026 — the premium interface (UI brief)

Interface, meter exports and tests; every processing contract is unchanged (state schema 6,
rules 6, DSP 6, session protocol 2, UI bridge 4, host parameters 13 / 29). The page is rebuilt
around the UI brief: a design-token system, a graph-first main page, real metering, a premium
rotary knob, custom dropdowns, and an Advanced / Expert workspace with a secondary tab strip and
graph-first module areas. Nothing on the page is decorative: every curve is computed from the real
filter parameters, every meter reads the engine, every control is bound to a host parameter or a
processing field.

### Added

| Change | Detail |
|---|---|
| Design tokens (`UI/src/style.css`) | Background `#0C1018`, surfaces `#151B26` / `#1D2532` / `#252D3D`, lavender accent on the master and cyan on the mixer, emerald / amber / red statuses, 4 / 8 px spacing scale, four radii, tabular numerals, `prefers-reduced-motion` honoured |
| Header | Product icon, name, track name and character, status pill (Waiting / Listening / Verifying / Ready / Paused) · Simple / Advanced / Expert tabs and A / B / C snapshots · Undo and the Processing / Original A-B toggle |
| Main visualisation | Calibrated 20 Hz–20 kHz log graph: input spectrum (filled), output spectrum, reference curve and the real EQ response (RBJ biquad magnitudes of the eight stages, identical to `Dsp.h`) with the eight band nodes. Hover readout shows frequency, input level and EQ gain. Read-only in Simple; in Advanced / Expert a node click opens the workspace at the equaliser |
| Automatic-processing card | State title and sub-line, progress bar while listening / verifying, the primary Auto action, the workspace button under it (Advanced / Expert), style and delivery dropdowns on the master, pass / coverage / confidence facts |
| Metering strip | Integrated (goal on the master), short-term, true peak or output peak (ceiling and encoded-peak warning), loudness range or crest, correlation with the low-band value, and L / R output meters with peak hold. Values show a placeholder until measured |
| Macro deck | Large rotary knobs for the Simple controls; each shows `auto` until moved, amber when steered, and offers its automatic value back; custom loudness and ceiling appear for the Custom profile |
| Rotary knob (`UI/src/components.jsx`) | Three sizes; vertical drag (200 px per range), Shift for fine steps, arrow / Home / End keys, Backspace or Alt+double-click to reset, Enter or double-click for numeric entry, wheel only when focused, logarithmic frequency ranges, locked and disabled states |
| Dropdown | Themed button with a portaled listbox: arrow / Home / End / Enter / Escape / type-ahead, flips upward near the bottom edge, closes on outside click; Escape closes only the list |
| Workspace (Advanced / Expert) | Controls | Modules navigation plus a secondary tab strip (no arrows; keyboard arrows move between tabs; a dot per tab shows moved / active / locked / bypassed). A module fills the content: graph on top, contextual knobs under it, the remaining values under *More values*; a side panel with the on / off switch, state chip, Lock, *Module to automatic*, live reduction meters and the decisions that mention the module |
| Dynamic EQ graph | Static band shapes with the live reduction drawn inside them from the engine's per-band gain reduction |
| Multiband graph | Band colours, draggable crossovers that keep their order and at least an octave apart, per-band gain-reduction bars, band click selects its amount |
| Compressor and glue workspace | Transfer curve with a 6 dB knee, draggable threshold node and ratio handle, input and output level lines, gain-reduction meter and history |
| Limiter display | In / out level meters, true peak, ceiling, goal, current and peak limiting, reduction history |
| Stereo tools | Correlation and low-band correlation bars, side / mid ratio, image ellipse from width and pan, low-end mono and phase warnings (no goniometer: the page receives no sample data) |
| Auto Mixer layout | Processing chain chips under the graph with live reduction per stage; dense track cards (name, lead, state, character, level bar, LUFS, gain, pan) |
| Engine meter exports (`Dsp.h`, `PluginProcessor.cpp`) | Snapshot adds `expanderDb`, `riderDb`, `glueDb`, `deesserDb`, `dynamicGr[4]`, `bandGr[3]` and `peaks[4]` (input and output L / R, dBFS, −100 when no audio for 300 ms); the worker measures peaks per batch |
| Typed bridge (`UI/src/bridge.js`) | JSDoc typedefs for `Meter`, `Control`, `Field` and `State`, shared formatting helpers |
| Graph sizing | Graphs measure their box (`ResizeObserver`) and fill it; the main graph and the module graphs take the available height instead of a fixed one |

### Changed

| Change | Detail |
|---|---|
| Browser suites | `UiTests.cjs`, `BridgeTests.cjs` and `SurfaceTests.cjs` target the new header, dropdowns, tab strips, knob semantics (numeric entry, release, reset), live meters and the five sizes of the brief (900×600, 1100×700, 1280×800, 1440×900, 1600×1000) with and without the workspace; `AUTO_SCREENSHOTS` captures every state at every size |
| Card strip and controller box | Replaced by the secondary tab strip and the graph-first module area |

## 0.4.3 — 10 November 2026 — graph editors, per-product modules, exhaustive surface tests

Interface and tests; every processing contract is unchanged (state schema 6, rules 6, DSP 6,
session protocol 2, UI bridge 4, host parameters 13 / 29).

### Fixed

| Problem | Cause | Fix |
|---|---|---|
| Some controller boxes did nothing | Room and Tempo delay exist only on tracks, Limiter and Glue only on the master, Soft clip and Pan only on one product (`Dsp.h`, `PluginProcessor.cpp`); the panel listed them for both products | Product-specific modules and fields are hidden (`HIDDEN_GROUPS`, `HIDDEN_FIELDS` in `App.jsx`); the surface suite asserts it |
| A drag on a graph node could end by committing the pre-drag value | Pointer-up closures captured a stale value | Commits read the latest dragged value from a ref |

### Added

| Change | Detail |
|---|---|
| Equaliser editor | Frequency-response graph (20 Hz–20 kHz, ±12 dB) with eight draggable nodes: high-pass, low shelf, body bell, mid bell, presence, high shelf, air, low-pass. Drag vertically for gain and horizontally for frequency, arrow keys for fine steps, double-click or Backspace returns the band to automatic; a chip row selects bands; the selected band's gain and frequency are knobs under the graph. Node labels show the live value |
| Dynamic EQ editor | Four bands (three adaptive cuts and the calm band) as nodes on a 0 to −8 dB depth graph with their bell shapes; drag down for depth, sideways for frequency; the selected band's depth, frequency, Q and trigger are knobs |
| Multiband editor | Spectrum backdrop with two draggable crossover handles labelled with their frequency, band amounts drawn as shaded bands, and knobs for the crossovers, low-band ratio and amounts |
| Pixel-accurate graphs | Graph width is measured, so nodes and labels are never stretched; edge nodes keep a margin |
| Generated field table | `UI/build.mjs` derives `UI/src/fields.json` from `Source/Core/Fields.h`, so the design preview and the browser suites use exactly the plugin's fields (70 in 18 groups); the build fails if the header cannot be parsed |
| `Tests/SurfaceTests.cjs` (new, part of `npm test`) | For both products: every host control emits `param` with its id (40), every module card switches off and on and locks (32), every applicable field emits `set` within its range through its knob, graph node, crossover handle or switch and can be released (124); product-specific modules are hidden |
| `Tests/PluginTests.cpp` `exhaustiveTests` | For every field: set through the bridge, read back from the effective settings and the snapshot, release back to the plan; for every module: bypass holds every field at its bypassed value and is reported, enable releases, lock and unlock; every host parameter driven to its extremes and back; a manual 250 Hz high-pass removes a 60 Hz tone and releasing restores it |
| Preview suite additions | Nudging and dragging an equaliser band (gain and frequency), deepening a dynamic band, moving a crossover, per-product module counts |

## 0.4.2 — 10 November 2026 — card strip and controller box

Interface only; every other contract is unchanged (state schema 6, rules 6, DSP 6, session
protocol 2, UI bridge 4, host parameters 13 / 29). Redesign of the 0.4.1 panel after the host
review: the card grids were dense and the sliders uncomfortable.

| Change | Detail |
|---|---|
| Panel button under the Auto action | In Advanced and Expert the "Advanced controls" / "Expert view" button sits directly under Auto mix / Auto master, full width of the status card, with a one-line summary of what has been steered |
| Two tabs only | Controls and Modules. The Analysis and Decision log tabs are gone (the measurements, log and performance still exist in the bridge state for tests) |
| Card strip | A horizontally scrolling strip of cards with left / right arrows; each module card carries its on/off switch (round power button, top right) and its state (active / not needed / locked / bypassed); control-group cards carry an indicator that lights when a control in the group has been moved. The selected card is highlighted |
| Controller box | Fills the rest of the panel. With nothing selected it reads "Choose an effect to control" (Modules) or "Choose a group to control" (Controls). For a module: name, state text, Lock / Locked, "Automatic" (release every held value), the module's visualisation and every value as a knob (log scale for frequencies) or switch; a moved value turns amber, shows "auto <value>" and returns to automatic on click or double-click. For a control group: its knobs, selectors and switches, "This group to automatic", the reference recording and the profile note where relevant |
| Automatic until moved | Every knob in a controller box shows the value the engine decided from the song's measurements (genre-independent characteristics, never a genre label); moving it holds the value, releasing returns it to the decision |
| Themed selectors | Custom dark dropdowns with an accent chevron, hover and focus states, matching the knobs and switches |
| Tests | `Tests/UiTests.cjs` and `Tests/BridgeTests.cjs` drive the strip and controller box: pick cards, switch modules from the card, lock from the controller, move a field knob by keyboard, release, reference, group reset, no Analysis / log tabs |

## 0.4.1 — 10 November 2026 — the Advanced / Expert panel

Interface only; every other contract is unchanged (state schema 6, rules 6, DSP 6, session
protocol 2, UI bridge 4, host parameters 13 / 29). Found in the Fender Studio Pro 8 host review of
0.4.0: with Advanced or Expert selected, the module rack and the expert panels were crammed under
the main page and unusable at the plugin's window size.

| Change | Detail |
|---|---|
| The main page is identical in every level | Spectrum, status, metrics, the Simple knobs, diagnostics; Advanced and Expert add exactly one button ("Advanced controls" / "Expert view") that summarises what has been steered (controls moved, manual values, locked, bypassed, reference) |
| Full-window panel | Opens over the plugin window with a blurred backdrop; header with tabs, Reset to automatic and Close (Esc or the backdrop also close); the body scrolls inside itself; the page still never scrolls (asserted at six sizes with the panel open) |
| Controls tab | Cards: mixer Character (Focus, Punch, Warmth, Air), Space (Room, Delay), Level and image (Intensity, Width, trims, DC filter), Source (Track role, reference); master Tone (Low, Mid, Mid frequency, High, Presence, Body, Air), Dynamics and loudness (Intensity, Loud, Dynamics, Calm, Thick, band amounts), Image and output (Width, trims, Mono bass, True-peak, Soft clip, Limiter, DC filter, Loudness-matched compare), Direction (Style, Delivery profile, custom targets, reference, profile note) |
| Modules tab | Eighteen module cards packed in columns, each with bypass, lock, state, its fields (label and value above a full-width slider, automatic value shown when held) and a visualisation: equaliser curve (±12 dB, 20 Hz–20 kHz, computed from the fields), dynamic-EQ bands with depth, compressor and glue transfer curves with live gain reduction, saturation curve, multiband crossovers with per-band amounts over the spectrum, stereo image with correlation, limiter goal / ceiling / reduction |
| Analysis tab (Expert) | Measurements, plan and performance, short-term loudness history, spectrum with planned curve and reference |
| Decision log tab (Expert) | Decision log, processing order (bypassed modules struck through), findings |
| Tests | `Tests/UiTests.cjs` and `Tests/BridgeTests.cjs` exercise the panel: open/close, tabs, cards, module interactions through the panel, reference, reset, screenshots of every tab |

## 0.4.0 — 10 November 2026 — steerable autonomy: the complete control surface

The prompt's body (§10, §21, §26, §27, §37–§40) specifies a control surface; its final critical
update forbids one. 0.3.0 followed the update. 0.4.0 implements the controls as the user asked, as a
**steering layer on top of the autonomous engine**: the audio still decides everything by default,
every control starts neutral, and each control is a bounded, deterministic, explained transformation
of the automatic plan. With neutral controls the effective settings equal the automatic plan byte
for byte (asserted by `Tests/CoreTests.cpp`). Market reference for the surface: the macro-plus-rack
pattern of current mastering and mixing tools (see `docs/IMPLEMENTATION.md`, "UI research used").

### Added — control layer (rules 6, `Types.h::Controls`, `Brain.h::applyControls`)

| Control | Product | Range → effect (bounded by the field ranges in `Fields.h`) |
|---|---|---|
| Intensity | both | 0–2× scales every corrective amount (EQ gains, dynamic depths, ratio − 1, de-ess, expansion, riding, transient, saturation, room, delay, width/pan deviation, high-pass above 20 Hz); the level decision is untouched |
| Input trim / Output trim | both | ±12 dB (master output ≤ 0 dB, after the limiter, so the ceiling holds) |
| Width | both | −1…1 → image × 0.5…1.5 |
| Air | both | −1…1 → ±4 dB shelf at 12 kHz |
| DC filter | both | 5 Hz high-pass |
| Focus | mixer | −1…1 → ±3 dB presence bell at 3 kHz |
| Punch | mixer | −1…1 → ±4 dB transient attack gain and ±50 % compressor attack time |
| Warmth | mixer | −1…1 → ±3 dB low shelf, up to +2 dB harmonics |
| Room / Delay | mixer | −1…1 → ±25 % room, ±20 % tempo delay (eighth note at the measured tempo), ducked |
| Track role | mixer | Auto / Vocal / Drums / Bass / Guitar / Keys / Strings / Percussion / Texture / Effects / Full mix: replaces the inferred hypothesis, never the measurements; re-decides instantly from the stored analysis |
| Style | master | Auto / Transparent / Balanced / Warm / Punchy / Wide / Dynamic / Loud: constrained target changes (goal ±2 LU, ratio caps, shelves ±1 dB, +1 dB harmonics, +10 % width within correlation, soft clip) |
| Delivery profile | master | Auto / Streaming / Video / Apple Music / Club / Radio / Dynamic acoustic / Classical / Film–broadcast / Short-form / Custom (LUFS −30…−5, ceiling −3…0 dBTP): replaces the derived goal and ceiling, caps compression; still subject to the 8 dB increase limit and the limiter budget, with the achieved loudness reported |
| Loud | master | ±6 dB drive into the limiter |
| Low / Mid / High | master | ±6 / ±6 (own bell, 100 Hz–8 kHz) / ±8 dB |
| Presence / Body | master | −1…1 → ±4 dB bells at 3 kHz / the body frequency |
| Calm | master | 0–1 → up to 6 dB of dynamic control on the measured harshest band (1.5–9 kHz) |
| Dynamics | master | −1…1 → less / more compression, glue and low-band stabilisation |
| Low / Mid / High band | master | 0–2× per-band multiband amount |
| Thick | master | 0–1 → up to 3 dB harmonics |
| Mono bass, True-peak limiting, Soft clip, Limiter | master | Auto/On/Off; sample-peak limiting at the base rate when true-peak is off; the limiter can be switched off |
| Loudness-matched compare (Unity) | master | the A/B original is gain-matched to the processed loudness (measured), so the comparison is not biased by level |
| Reference recording | both | file chooser → long-term measurement on the worker → bounded tonal match (60 % of each region difference, ≤ 3 dB per region), loudness goal follows the reference within the quality limits, width guidance; persisted with the project |
| Snapshots A / B / C | both | three control sets, switchable |
| Manual fields and module locks | both | every processing value (Advanced / Expert) can be set by hand and held; a locked module is held at its current values across new analysis passes; a bypassed module is held at neutral; Undo and new passes never touch held fields |
| Reset to automatic | both | clears controls and manual values |

### Added — interface (bridge 4)

Simple / Advanced / Expert levels editing one processing state (§37): Simple shows the knobs listed
above for each product plus Style and Delivery profile on the master; Advanced adds the remaining
knobs, switches, Track role, the reference recording, Reset, and the module rack (eighteen modules in
processing order, each with bypass, lock, state and its fields with the automatic value shown when
held); Expert adds every field, the measurements table, the decision log, the processing order,
performance (latency, engine rate and block, load, dropped frames, limiter and match gain) and the
short-term loudness history. Spectrum shows input, processed, planned tonal curve and the reference
curve; the master shows compressor and limiter gain-reduction meters. SVG knobs: drag, wheel, arrow
keys, Home/End, double-click reset, Shift for fine steps; all controls carry ARIA roles. Nothing is
shown before the first native state. The layout still fills the window and never scrolls as a page
(asserted at six sizes in every mode).

### Added — DSP revision 6

DC filter (5 Hz), body bell (automatic low-mid control now lives here, at the measured peak band),
presence bell (3 kHz), air shelf (12 kHz), a fourth dynamic band ("calm") placed on the measured
harshest region, per-band multiband amounts, output trim, sample-peak limiter path, loudness-matched
comparison gain. `Biquad::magnitudeDb` / `eqResponseDb` compute the planned tonal curve for display.

### Changed

| Change | Version impact |
|---|---|
| `decideTrack` / `decideMaster` / `loudnessGoal` take a `Context` (host tempo, role, style, profile, custom targets, reference); tempo-only overloads remain | Rules 6 |
| `Settings` gains `presenceDb`, `bodyDb`, `bodyHz`, `airDb`, `bandRatio[3]`, `outputDb`, `matchDb`, `dcFilter`, `truePeak`, `limiterOn`; dynamic bands 3 → 4; the master's low mono is a plan value (default on) instead of a hard-wired engine rule | DSP 6, state schema 6, session protocol 2 |
| State stores the controls, the three snapshots, the manual mask and values, the interface level, the reference measurement and the analysis features (so role / style changes re-decide after reload without new audio) | State schema 6 (schemas 1–5 still load; controls neutral) |
| Host parameters: Bypass plus 12 (mixer) / 28 (master) automatable controls with neutral defaults | Host parameters |
| The processing-value table (`Fields.h`) is the single source for state serialisation, Advanced/Expert editing, locks and the interface | — |
| Session commands carry the revision-6 `Settings` | Session protocol 2 |

### Fixed

| Change | Found by |
|---|---|
| Worker results were handled while holding the node mutex; the new effective-settings publication takes the same mutex and deadlocked the complete-file path | Auto Master integration suite |
| A bypassed module must switch its "on" flags off rather than hold them at their (on) defaults | Processor integration suite |
| Editor re-applies the WebView bounds 120 ms after each resize (two distinct rectangles) as a safeguard against a stale WebView2 scale/bounds pair on DPI-scaled displays; the host-resize case itself is listed as not verified in `docs/VALIDATION.md` | Standalone capture on a 125 % display |

### Verification performed for this release

See `docs/VALIDATION.md`: portable core suite (685 924 checks), both browser suites, both processor
integration suites, MSVC build of both bundles, Windows standalone capture.

### Still outside this build

Convolution reverb with external impulse responses, linear-phase EQ, key/raga inference, section
automation, album batching, codec audition, installers and signing, listening evaluation.

## 0.3.0 — 9 November 2026 — complete mixing and mastering rack

Completes the processing rack and mastering chain of the master prompt (Part C §11–14, Part E
§22–25) inside the autonomous framework. Every new stage is enabled only by a measurement and is
explained from that measurement.

### Added — measurements (DSP revision 5)

| Measurement | Field | Used by |
|---|---|---|
| Loudness range (EBU R128) | `Features::lra` | Master loudness goal, compression cap, glue decision, report |
| Decay 100 ms after onsets | `decayDb` | Dryness (ambience), transient shaping |
| Low-band-only bursts | `plosiveRate` | Plosive control |
| Impulsive discontinuities | `clickRate` | De-click, repair verification |
| Flat-topped / full-scale runs and their level | `clipRuns`, `clipLevel` | De-clip |
| Mains hum (50/60 Hz, ≥ 3 steady harmonics, ±2-bin contrast, < 4 dB frame-to-frame deviation) | `humHz`, `humDb` | Hum notches |

### Added — processing stages (DSP revision 5)

| Stage | Block | Rule (rules 5) |
|---|---|---|
| De-click / de-clip with 2 ms lookahead, cubic Hermite reconstruction | `Repair` | clickRate > 0.5/s; ≥ 20 flat-topped runs → threshold at 99.5 % of the measured top |
| Mains-hum notch bank (fundamental + 3 harmonics, Q 30) | `HumFilter` | humDb ≥ 10 |
| Low-pass | `Biquad::Lowpass` in `Engine` | low-dominant, SNR < 40 dB, top octaves > 35 dB down → 9 kHz |
| Plosive control | existing `DynamicBell` at 90 Hz | voice-like, plosiveRate > 0.3/s, ≤ 4 dB only during bursts |
| Transient shaper (fast/slow envelope difference) | `TransientShaper` | percussive with decay < 8 dB per 100 ms, ≤ 4 dB |
| Multiband on tracks with separate low-band ratio | `Multiband` (adaptive crossovers) | low-dominant, level spread > 8 dB |
| Harmonic saturation (unity small-signal tanh) | `saturate` | dark (< −16 dB treble balance), clean (SNR > 45 dB), peak < −3 dBFS, ≤ 3 dB |
| Algorithmic reverb (pre-delay, 4 damped combs, 2 all-passes) | `Reverb` | dry (decay ≥ 12 dB/100 ms), centred, not low-dominant, activity < 70 %, ≤ 20 % |
| Tempo delay (eighth note, damped feedback) | `TempoDelay` | voice-like, tempo known, activity < 50 %, 10 % |
| Reverb/delay ducking by the dry signal | `Engine` | 8 dB with any ambience |
| Frequency-dependent width (side above 2 kHz) | `Engine` | master: correlation > 0.85, side/mid < 0.04, mix-like → +10 % |
| Adaptive multiband crossovers at spectral valleys (90–300 Hz, 2.5–6.5 kHz) | `Multiband::setCrossovers` | master always |
| Dynamic low-end stabilisation (low-band ratio) | `Multiband` | master: bass ≥ −10 dB of energy, level spread > 6 dB |
| Broadband glue (1.3:1, 30/300 ms) | `Engine::glue` | master: level spread > 12 dB, crest > 10 dB, LRA ≤ 12 LU |
| Soft clipping ahead of the limiter | `softClip(·, .85)` | master: crest < 9 dB, density ≥ 0.6 |
| Output protection soft clip | `softClip(·, .95)` | tracks, always (transparent below −0.45 dBFS) |
| Master compression cap | `decideMaster` | LRA > 12 LU → ratio ≤ 1.2 |
| Encoded-peak risk report | `verify`, snapshot `codecRisk` | true peak > −1.5 dBTP |

### Added — verification gates (rules 5)

Saturation brightening (> 1.5 dB) halves drive; ambience lowering correlation (> 0.08) halves room and delay; shaping raising the crest factor by > 6 dB halves attack gain; widening lowering correlation (> 0.05) reverts; repair that adds discontinuities (> 0.5/s) is disabled.

### Changed

| Change | Version impact |
|---|---|
| Both products report the repair lookahead as latency (2 ms); bypass comparison stays sample-aligned | Latency row above |
| Plans persist 19 new settings; 0.2.0 (schema 4) projects load with those stages off | State schema 5 |
| Interface shows loudness range, latency and the encoded-peak flag; `ready` reports bridge 3 | UI bridge 3 |
| Loudness goal weights: crest 45 %, level spread 30 %, LRA 25 % | Rules 5 |

### Fixed during the first Windows build and host test (same day)

| Change | Found by |
|---|---|
| `libebur128` needs `_USE_MATH_DEFINES` under MSVC | MSVC compile |
| `std::vector<std::byte> data(size_t(...))` in the editor was parsed by MSVC as a function declaration | MSVC compile |
| JUCE's `FindWebView2` expects a NuGet-style parent folder containing `Microsoft.Web.WebView2.<version>`; the build script extracted the SDK elsewhere | CMake configure |
| Integration-test executables need `juce::juce_webview2` on Windows | Ninja build |
| The editor sized itself before creating the WebView, leaving WebView2 a 0×0 host window and an invisible page | Standalone window enumeration |
| `runVerification` returned early when nothing needed adjusting, leaving `verified` false | Processor integration suite |
| The click detector counted hundreds of "clicks" per second on noise-based hi-hats; it now merges spikes within 32 samples into one event and counts only events ≤ 16 samples, against both a slow and a fast local estimate | Complete-file analysis of the demo song |
| New: native fallback editor appears if the page does not report ready within 8 s or reports a script error; `AUTOAUDIO_UI_LOG=<file>` logs interface lifecycle events | Robustness requirement |
| `scripts/build-windows.ps1 -IntegrationTests` builds and runs the processor suites | — |
| Interface made viewport-filling: the layout reflows with the plugin window and never shows a page scrollbar (asserted at six window sizes); footer (engine, sample rate, buffer, latency, bridge), header badge, help overlay, eyebrow lines, "How it works" text and progress notes removed; nothing is displayed before the first native state arrives | Host review in Fender Studio Pro |

### Still outside this build

Convolution reverb with external impulse responses, linear-phase EQ, key/raga inference, section
automation, album batching, codec audition, installers and signing, listening evaluation.

## 0.2.0 — 9 November 2026 — fully autonomous mixing and mastering

Implements the "Critical requirement update — fully autonomous mixing and mastering" of the
master development prompt. The audio is the only source of musical and sonic decisions.

### Removed (breaking)

| Change | Version impact |
|---|---|
| All configuration parameters: Amount, Tone, Punch, Width, Genre, Loudness target, Ceiling, Headroom, Lock, stage switches, dynamic-band and expert sliders, Peak reserve | Host parameters 41 → 1; state schema 4; bridge 2 |
| Instrument and genre tables (`Instrument`, `genres()`) and the label-based `decide()` | Rules 4 |
| Mixing-mode selector (Individual Track / Whole Song) and the separate bus instance | Session protocol 1 |
| User-named session groups | Session protocol 1 |
| Reference-track import and file pickers in the interface | Bridge 2 |
| Details / expert panel, target pills, knobs | Bridge 2 |

### Added

| Change | Version impact |
|---|---|
| Autonomous operation: listening starts when audio arrives, commits after 20 active seconds, verifies the output, holds the result; Auto re-runs, Undo restores and pauses | Rules 4, bridge 2 |
| Two-stage analysis: fast commit at 20 s, one refinement from full-song analysis at 60 s when materially different | Rules 4 |
| Verification gates (`Brain.h::verify`): transient loss, brightness, low loss, correlation, dynamic collapse, noise floor, true peak, limiter budget, clipping; attenuate or revert | Rules 4 |
| Automatic loudness goal for Auto Master (`loudnessGoal`): −18…−9 LUFS from crest factor, level spread, density and tempo strength, with a limiter gain-reduction budget; never a user target | Rules 4 |
| Trait inference (`traits`, `describe`): low-dominant, percussive, sustained, wide/centred, mono-unsafe, noisy/tonal, voice-like score, dense-mix detection | Rules 4 |
| Session registry with transport-aligned automatic grouping, deterministic coordinator election, configuration hashing and versioned commands | Session protocol 1 |
| Cross-track balance (`balanceSession`): lead inference, lead-weighted masking relief, bounded placement, conservative bus headroom | Rules 4, session protocol 1 |
| New measurements: low-frequency correlation, transient density, noise floor | DSP 4 |
| New DSP stages: downward expander, balance-law pan, ramped low-frequency mono for tracks, limiter gain-reduction statistics | DSP 4 |
| Seqlock-published immutable settings snapshot for the audio thread (`Published<T>`) | — |
| Persisted undo history and `analysis`/`previous` plans; migration of 0.1.0 parameter states (schemas 1–3) into a committed plan | State schema 4 |
| Zero-configuration interface: name, spectrum before/after, progress, status, one Auto action, diagnostics, verification note, informational co-playing track list, Bypass, Undo | Bridge 2 |
| CMake: vendored `sys/queue.h` include for Windows toolchains | — |

### Fixed

| Change |
|---|
| Browser tests used Chromium's `--single-process`, which crashes on Windows; now Linux-only |
| Windows builds of libebur128 lacked the vendored `queue/sys/queue.h` include path |

### Verification performed for this release

See `docs/VALIDATION.md`. Portable core suite and both browser suites were executed on Windows
11; the JUCE-dependent sources were syntax-checked against JUCE 8.0.12 headers; the VST3 bundles
were **not** compiled on this machine (no MSVC toolchain available).

## 0.1.0 — 8 November 2026 — DSP revision 3

Initial alpha: two VST3 products, 41 host parameters, named session groups, genre direction,
loudness targets, adaptive EQ, level riding, tempo-aware dynamics, complete-file master analysis.
