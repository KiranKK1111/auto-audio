# Validation record

## 3.2.1 — notes and the rack redrawn (19 December 2026)

| Check | Result |
|---|---|
| Build as 3.2.1; `ctest` (core 691,555 checks, AutoComposeIntegration 176) | **PASS** 4 of 4 |
| `UiTests`, `BridgeTests`, `SurfaceTests`, `ComposeUiTests` (new: groups by maker, one box to a row of one size, version, date and file; the tube; a note growing in, folding away with sparks, gone afterwards, back by undo; a clip from the plugin without motion) | **PASS** |
| Motion slowed to 8 % with the browser's animation controls and captured frame by frame | As designed (see the status file) |
| `--list` on the development machine | 21 instruments with version and date |
| Design detector | No findings |
| Installer into a scratch folder and out again | Exit code 0 twice, identical binaries, nothing left |

Not executed: listening; a DAW; the motion looked at by eye at full speed on the owner's screen (step 29).

## 3.2.0 — Auto Compose after the owner's first try in the DAW (19 December 2026)

Windows 11 (display scaling 125 %), Visual Studio Build Tools 2022, Ninja, Node 18, Playwright Chromium.
Every line below was run on the final build, the one packed into `AutoAudio_3.2.0.exe`.

| Check | Result |
|---|---|
| Build: `AutoMixer`, `AutoMaster`, `AutoCompose` (VST3 and standalone), the three integration executables, `auto_core_tests` | **PASS**, 0 errors; file properties read 3.2.0 |
| `ctest`: core (691,555 checks), AutoMixerIntegration, AutoMasterIntegration, AutoComposeIntegration (176 checks) | **PASS** 4 of 4 |
| Core, new (18 checks). Legato: a glide into the next note joins the two; a plain note repeated does not; a note held level before the next does not; a chain of three; notes apart, more than two octaves from the start, or both with an LFO do not; pressure is carried over. The speed of an LFO: the area under its line, and the swing at a time. The pitch-wheel range heard from four made-up instruments: one that keeps to what it is told, one fixed at two semitones, one at twelve, one without a wheel. A further controller of the clip reaches a layer on its one channel; a controller the clip does not draw does not | **PASS** |
| AutoComposeIntegration, new (22 checks). Legato read from a clip (three notes of five, the range 12, switched off, a clip that names its range) and played (three attacks, RPN 12). A clip set to one channel per note written as a file: one track, channel 2 only, three notes. Listen: three notes on three channels, moved, off. The stretch that repeats: the second and third round begin on samples 72,000 and 120,000. A layer's range: Auto follows the clip, a number holds, "auto" again. A part in further places, with its repeats; chosen notes written once. Two controllers at once along their own lines. A signature that changes: the bars, chosen notes from a later bar, the metronome's high tick on beats 0, 2 and 5 of a bar of two followed by bars of three, two signature events in the file at ticks 0 and 1,920. A file read over a clip with changes drops them | **PASS** |
| `UiTests.cjs`, `BridgeTests.cjs`, `SurfaceTests.cjs` (product 3.2.0; nothing else changed in what they assert) | **PASS** |
| `ComposeUiTests.cjs`, parts 1 to 3, 5 and 6 with expectations changed on purpose (eight tools with Listen second; six quick buttons; the MIDI panel in place of the output panel; drag-out in place of the chip; layer cards and instrument cards; nineteen keys; a controller that holds lines is marked) | **PASS** |
| `ComposeUiTests.cjs`, part 4 written anew: the chord palette | **PASS** |
| `ComposeUiTests.cjs`, part 7: the model (legato chains and the range they need, the speed of an LFO, a note carried on, the chords the roll holds, a part in further places, the lane turned between controllers, bars under a changing signature) and the page against a mocked plugin (the Listen tool, ties, the arrow, a chord's length set together, the vibrato's ends and strip, points selected together, the stretch that repeats, a middle-click, Ctrl + R, a new clip, a signature from the marker's bar and its removal, a part stood once more, moved and taken away) | **PASS** |
| Instruments on the machine: `AutoComposeIntegrationTests --list` | 21 instruments, no effects; 28 s first, 0.3 s after |
| Real instruments: `AutoComposeIntegrationTests --host` with Nexus, Sonic Atlas, MIDISketch, Massive XL, Omnisphere, Kontakt 8, SwarPlug | All loaded and saved. Peaks 0.57, 0.45, 0.32 at once; Massive XL 0.11 after eight seconds; the other three silent. Wheel range heard: MIDISketch as told, Nexus 2 semitones (its own), the rest no answer. Note by note: no for the four that sounded |
| Design detector on the built page | No findings |
| Installer: compiled; `--silent --dest <scratch> --no-register`; `--uninstall --silent --dest <scratch> --no-register` | Exit code 0 twice; the three installed binaries identical to the built ones (SHA-256), version 3.2.0; nothing left |

Not executed: listening to anything; loading in a DAW (see the procedure at the end, steps 22 to 28);
dragging notes out of the real window by hand; `pluginval`; a trackpad; Linux and macOS.

## 3.1.0 — Auto Compose: what 3.0.0 left open (19 December 2026)

Windows 11 (display scaling 125 %), Visual Studio Build Tools 2022, Ninja, Node 18, Playwright Chromium.
Every line below was run on the final build, the one packed into `AutoAudio_3.1.0.exe`.

| Check | Result |
|---|---|
| Build: `AutoMixer`, `AutoMaster`, `AutoCompose` (VST3 and standalone), the three integration executables, `auto_core_tests` | **PASS**, 0 errors; file properties read 3.1.0 after the generated resource files were removed and built again (they had kept 3.0.0) |
| `ctest`: core (691,537 checks), AutoMixerIntegration, AutoMasterIntegration, AutoComposeIntegration (154 checks) | **PASS** 4 of 4 |
| Core, new (27 checks). A drawn LFO follows its values with straight lines between them, joins its last to its first, and is silent with nothing drawn. The controller lane: a note that draws it starts on its line before the note and follows it; a note that does not finds it at rest (expression full up, the modulation wheel at zero); no other controller is touched; stopping puts it back. The feeds: a layer on its wheel is passed the controller on its one channel, a layer on MPE on the note's channel; with nothing sounding a bend still reaches the instrument and goes back; a feed told to start again tells the instrument its range again; stopping rests the controller on the instrument. Listening for MPE, on made-up instruments: one that bends each channel by itself (a sine, and a tone with eight overtones): yes, and afterwards its notes are ended, its wheels centred, the zone taken back; one wheel for all: no; a bend range of two semitones whatever it is told: no; a range of 24 kept on the note channels: told apart, with the number 24; silent on the note channels but playing on the first: "first"; one that finds its voice while it is listened to: asked again, yes; silent: no answer; noise: no answer; the measure of one frequency reads a tone's level | **PASS** |
| AutoComposeIntegration, new (40 checks). Transport: play from the start; pause ends what sounds, holds the position and reports it; play goes on from there and does not strike a held note again; stop; the start marker and play from it; the marker moved while playing sends the clip there at once (the sounding note ends, the next starts); play told once where to begin, the marker staying; the next play from the marker again. A bend heard: the note with its pitch wheel before it, in the plugin (level) and for the host (channel and value); pulling on moves the wheel without a new note; letting go ends the note and centres the wheel a third of a second later; nothing while the clip plays. Signatures: 3/4, 7/8, a note value that is none, none at all; chosen notes written from their bar; the metronome in 3/4 (tick pitch at beats 0 to 3 by zero crossings); the MIDI file says 3/4; a file in 6/8 read with its signature and a length of whole bars. The controller lane as MIDI (first value, rising, count), a controller that is taken refused; a drawn wave read and clamped; a part repeating from `at` to `end`, what lies before it once, a repeat cut at the end, no end. Outputs: eight buses, seven off; a mono layout refused; with the third switched on a layer plays on the main one, then on the third and not on the main one, and stays on the main one when sent to one that is off; the state names the outputs that are on. The settings file written, sent with the clip, a text that is no object refused | **PASS** |
| The same suite, the loaded instrument (this build's own bundle): listened to when added: yes, set to MPE; memory measured; the piano says yes; listened to on request in use: yes, and it plays on within a quarter of its level; through its wheel again; the rest as in 3.0.0 | **PASS** |
| `UiTests.cjs`, `BridgeTests.cjs`, `SurfaceTests.cjs` (product 3.1.0; nothing else changed in what they assert) | **PASS** |
| `ComposeUiTests.cjs`, parts 1 to 5 as in 3.0.0 with five expectations changed on purpose (a note carries a `cc` line; an LFO shape that is none becomes the fifth; nine note tools; five lanes; up to 60 controls on the page, 56 before; 35 buttons in the chord list view, 30 before) | **PASS** |
| `ComposeUiTests.cjs`, part 6, the model: the drawn LFO; bars, units, the bar grid and the position in 3/4, 7/8 and 4/4, a progression growing the clip by bars of three; a block's span, a block moved (not before the beginning, the clip growing), repeated by its edge, a repeat cut at the end of the block, pulled back, moved with its repeats, written out, cut in two (same colour, repeats written out first, nothing when one side is empty), joined either way, a part of 3.0.0 repeating as it did; chords that say inversion, voicing and octave, laid that way, a change of inversion rewriting that chord alone, a chord changed by hand losing it; a scale of the user's own counted from the key note, with seven notes making its own chords, with fewer borrowing them; chords of the user's own named, found from notes, carried by the clip, forgotten and brought back by the clip; the controller line kept through a cut; swing, and quantizing twice changing nothing; Vary the same for the same seed, within its limits, only on the notes asked for; the settings read, sanitised, written and read back, keys changing hands and back | **PASS** |
| `ComposeUiTests.cjs`, part 6, the page against a mocked plugin: everything named in the status file's row | **PASS** |
| Click positions with the page drawn at 90, 100, 125 and 150 % (a measuring script, the same click at each size) | The same beat and key at every size |
| Real instruments, MPE and memory (`AutoComposeIntegrationTests --host`; Massive XL, Nexus, Sonic Atlas and MIDISketch in a run after the last change of the listening, Omnisphere and Kontakt 8 in the run before it) | As in the status file: Nexus, Sonic Atlas, MIDISketch "no"; Massive XL no answer, then "no" by itself; Omnisphere and Kontakt 8 no answer (silent). All that sounded played on after being listened to |
| Design detector on the built page | No findings |
| Installer: compiled; `--silent --dest <scratch> --no-register`; `--uninstall --silent --dest <scratch>` | Exit code 0 twice; the three installed binaries identical to the built ones (SHA-256); nothing left |

Not executed: listening to anything; loading in a DAW (see the procedure at the end, steps 15 to 21);
`pluginval`; the page at 110 %; Linux and macOS.

## 3.0.0 — Auto Compose as an instrument, the rack, parts, the chord wheel; Auto Mixer on a bus (19 December 2026)

Windows 11 (display scaling 125 %), Visual Studio Build Tools 2022, Ninja, Node 18, Playwright Chromium.
Every line below was run on the final build, the one packed into `AutoAudio_3.0.0.exe`.

| Check | Result |
|---|---|
| Build: `AutoMixer`, `AutoMaster`, `AutoCompose` (VST3 and standalone), the three integration executables, `auto_core_tests` | **PASS**, 0 errors |
| `ctest`: core (691,510 checks), AutoMixerIntegration, AutoMasterIntegration, AutoComposeIntegration (114 checks) | **PASS** 4 of 4 |
| Core, new (64 checks). The piano: silent until played; A4 at 440 Hz and not beside it; a held note dies away and its upper partials first; letting go damps it and frees the voice; a hard note louder and brighter than a soft one; a bend of an octave moves one note and leaves its neighbour; a name played again lets its first note go; 44 keys take the 32 voices and stay finite; the top octave rings on; a note bent beyond the sample rate stays finite. The rack's feeds: bends carried as semitones and written for the instrument's range; MPE (the zone, 48 semitones a channel, the bend before its note, the same channel to the end); one wheel (range, bend, note on one channel; the newest note brings its bend; an earlier note's bend is not sent; bend, pressure and slide of the newest; the note that is left gets its own back; a bend beyond the range stops there; stop ends and centres); copies (three notes to three copies, each its bend, each told its range; a fourth takes the copy of the oldest; a free copy takes the next; fewer copies end what sounds); keys, velocities, transposition, routing, and what is played from outside; a player and two feeds: each part on its own instrument, the lead's bend not reaching the bass, the host still sent the clip on its one channel. The mixer on a bus: see below | **PASS** |
| AutoComposeIntegration, rewritten for an instrument: a stereo output and no input, two parameters; the piano sounds with the plugin's own transport and falls silent; a key played in sounds and ends; the rack as the page sees it; a layer's level in decibels, its side, mute, keys, velocities; the plugin's volume as a parameter and from the page; the metronome on the plugin's own transport and not on the host's; parts (a muted part left out, a repeating part written out, routing on the notes, solo, a part and chosen notes asked for by name); a part as a MIDI file with name and time signature; a file with two tracks read as two parts | **PASS** |
| The same suite, a VST3 instrument loaded inside the plugin (this build's own Auto Compose bundle): shown as loading while the piano goes on; ready under its own name; a piano never touched steps aside and comes back, a piano the user set is left alone; the clip sounds through the instrument; two layers add up; solo; three copies made while the instrument goes on playing, a chord through them; saved and restored with copies, level and transposition; a project whose instrument is not there (shown as missing, its state kept byte for byte); a file that is no plugin; removal; the list of VST3 files without the suite's own plugins and without known effects | **PASS** |
| AutoMixerIntegration, new: the whole song chosen before any audio (instrument mixing with it), mixed as a sum with nothing of a single track, not in the session's registry and not counted; a group of instruments and of voices decided again without listening; the scope saved and restored; one track again and back in the registry; Auto Master without a scope | **PASS** |
| Core, the bus rules: 6 dB of headroom on the song and 3 dB on a group; one compressor between 1.15 and 1.7 to 1; the low end of the song mono, loudness and ceiling untouched; nothing of a single track applied; drums and bass (a band at 90 Hz, 1.5 to 3 dB, only with onsets); a low-mid build-up eased by at most 2.5 dB; a heavy low end eased, a dark sum opened, a thin song lifted and a thin group left; sides that cancel narrowed; a group of voices filtered under its lowest voice, de-essed, without phrase riding, click repair or breath control; the whole song never a group of voices; one track decided exactly as before; a bus without audio waits | **PASS** |
| `UiTests.cjs`: as before, plus the scope on the landing page and beside the tabs (a group names its tabs as groups, the whole song has no tabs and shows in the card), no overflow with it. One existing assertion (the graph's hover readout) failed once in about ten runs under load and passed when repeated; it now waits for the next frame | **PASS** |
| `BridgeTests.cjs`: bridge 7; `{type:'scope'}` from the landing page and from the header; a group of voices keeps the vocal deck, the whole song has the deck of an instrument | **PASS** |
| `SurfaceTests.cjs` (unchanged in what it asserts) | **PASS** |
| `ComposeUiTests.cjs`. The model: everything of 2.6.0, plus parts (reading, what sounds, repeats, patching, adding, copying, removing, an arpeggio staying in its part), 33 kinds named and recognised, the chords a few notes can be (fewer with every note, the roots that cannot hold them, what is still needed, inversions, the key first), what comes next in three ways and from three pools (the fifths that lead somewhere, a borrowed fifth resolving), phrases by rule, voicings. The preview page at nine sizes from 1600×1000 to 760×480 with the chord panel on its wheel, on its list and closed: nothing leaves the window, the wheel never under 300 px. Against a mocked plugin: everything of 2.6.0 adapted (the menu behind the last button, repeat, metronome and tempo in the toolbar, the chord line in place of the slots), and a new part: a right-click deletes and a right-drag erases, each one step back; parts (new, dimmed, press to edit, name, mute, solo, repeat, routing, colour, the part's MIDI clicked and dragged, copy, removal and undo); the selected notes dragged as MIDI; the rack (what the plugin reports and not what was asked, level, the list of files and its search, loading, the instrument's window, levels without messages, copies, transposition, a key typed by name, range, replace, missing, remove, volume); the wheel (root, kind, three turns of the ring, inversion, bass, open, octave, the keyboard, add, next in three ways, the key only, by rule, length); the chord line (choose, replace from the wheel, move with its mark, lengthen, remove); chords from notes by the dots (one, two, three notes; dim roots and kinds; what is needed) and from the selection (the missing note written); a chord carried into the roll, onto the ruler and onto the chord line, and let go elsewhere; the panel moved, folded, docked with its two tabs, floating again in a narrow window | **PASS** |
| Instruments installed on the development machine, each loaded into the rack by `AutoComposeIntegrationTests --host-window <file>` in a process of its own: a three-note phrase with a bend, the instrument's own window opened and closed, the project state written | Omnisphere, Nexus, Kontakt 8, SwarPlug, Massive XL, Battery 4, Sonic Atlas, MIDISketch: **all loaded**, all showed and closed their window, all saved. Peaks of the phrase: Nexus 0.58, Sonic Atlas 0.45, MIDISketch 0.32 at once; Massive XL 0.15 eight seconds later; Omnisphere 0.24 after its window had been opened (silent before); Kontakt 8, Battery 4 and SwarPlug silent (nothing loaded in them). Auto-Tune Pro: refused as an effect |
| Auto Compose opened as a real window (standalone, WebView2), captured, closed | The page with the piano in its rack; exit code 0 |
| VST3 metadata of the built bundles against the installed 2.6.0 bundles (`moduleinfo.json`) | Class ids identical for all three; version 3.0.0; Auto Compose's sub-category `Instrument` (was `Fx`, `Tools`) |
| Installer: compiled; `--silent --dest <scratch> --no-register`; `--uninstall --silent` | Exit code 0 twice; the three installed binaries identical to the built ones (SHA-256); no bundle left |
| Design: the changed stylesheets and pages through the detector of the design skill (`impeccable detect`) | No findings |
| The version resource of the three binaries renewed (it had read 2.5.0 since 9 December); all targets built again; `ctest` and `npm test` once more | **PASS** 4 of 4 and 4 of 4; file properties read 3.0.0 |
| Three instruments of other makers in one rack (`--host-together`): Nexus, Sonic Atlas, MIDISketch | All ready; peaks 0.51, 0.45, 0.35 alone, 0.76 together |
| Installed into the system VST3 folder at the owner's request; the installed Auto Compose loaded by a VST3 host (`--host`) | Exit code 0; binaries identical to the tested ones; loaded as an instrument, its piano sounded (peak 0.075) |

Not executed: listening to anything; loading in a DAW (the instrument on an instrument track, a
project that held the effect, a bounce, the drop of MIDI on a track); `pluginval`; processor and
memory with several loaded instruments; an install into the system VST3 folder.

## 2.6.0 — Auto Compose edited on the note, any chord, review fixes (9 December 2026)

Windows 11 (display scaling 125 %), Visual Studio Build Tools 2022, Ninja, Node 18, Playwright Chromium.
Every line below was run on the final build, the one packed into `AutoAudio_2.6.0.exe`.

| Check | Result |
|---|---|
| Build: `AutoMixer`, `AutoMaster`, `AutoCompose` (VST3 and standalone), the three integration executables, `auto_core_tests` | **PASS**, 0 errors |
| `ctest`: core (691,446 checks, with the new Bezier, LFO shape / end / depth-point, slide, pan and channel-rest checks), AutoMixerIntegration, AutoMasterIntegration, AutoComposeIntegration (34 checks, with chord audition, the new clip fields and the saved-progressions file) | **PASS** 4 of 4 |
| `UiTests.cjs` (as before, plus: no page scrolling at 640×520 and 720×560 for both products; the loudness scale shown, inside the card and not cut, in Simple, Advanced and Expert at 980×720 and 900×600; its history at 1280×800) | **PASS** |
| `BridgeTests.cjs`, `SurfaceTests.cjs` (unchanged in what they assert) | **PASS**, **PASS** |
| `ComposeUiTests.cjs`, rewritten: the model alone (segments, LFO, the eight note tools, brush stroke, stamp chords, every one of the 22 chord kinds recognised from its own notes on three roots, suggestions for six scales and every preceding chord, completion, voice leading, writing only what changed, chords changed by hand, reading chords from notes); the page fitting from 760×480 to 1600×1000 with the chord panel open and closed; every gesture, tool, lane and key against a mocked plugin, read back as the clip the page sends, with the five bend buttons, the Bend tool, the automatic bend range and the MIDI chip (a drag sends `dragMidi`, a click `export`); the chord panel, including a seven-chord passage with extended and borrowed chords and chords of unequal length loaded from the saved list | **PASS** |
| VST3 metadata of the three built bundles against the 2.4.0 bundles installed on the machine (`moduleinfo.json`) | **PASS**: names `Auto Mixer`, `Auto Master`, `Auto Compose`, version 2.6.0; class ids identical to 2.4.0 for all three |
| Each plugin opened as a real window (standalone build, WebView2, 1500×980 physical pixels), captured and closed | **PASS**: all three showed their page; every process closed with exit code 0 |
| A real drag out of the plugin window: the MIDI chip of the standalone Auto Compose pressed, dragged onto an Explorer window showing an empty folder and released (synthetic mouse input, 125 % scaling) | **PASS**: one `.mid` file arrived in the folder; the plugin closed with exit code 0. A drop on a DAW track was not tried |
| Installer: compile; silent install into a scratch folder over a copy of the installed `Note Bend.vst3`; reinstall; uninstall | **PASS**: exit code 0 each time; installed binaries byte-identical to the built ones; the legacy bundle removed; nothing left after uninstall |
| Mixer / Master layout sweep: 522 window sizes from 640×520 to 1920×1080 in six states (page scroll, overlap, anything off-screen, cut labels, text under 10 px, knobs touching) | 0 problems. Run before the last three cosmetic edits to those pages (z-order and offset of the loudness line, floor of the peak-hold mark); the named sizes are covered by `UiTests.cjs` on the final build |
| The new `UiTests.cjs` assertions checked against three deliberately broken builds (deck too tall on a narrow window, scale hidden when short, history hidden) | Each broken build failed the suite |

NOT executed: the plugins inside a DAW; listening (Auto Compose's bends, slide, pan and chord
audition are verified as MIDI messages only); pluginval (not installed); CPU or memory profiling;
an install into the system VST3 folder; the Windows permission prompt (the session was elevated);
the installer's five window states (unchanged since 2.5.0); any build on macOS or Linux; a second
verdict from an independent design reviewer.

## 2.5.0 — Auto Compose, chords, one design system (9 December 2026)

Windows 11 (display scaling 125 %), Visual Studio Build Tools 2022, Ninja, Node 18, Playwright Chromium.

| Check | Result |
|---|---|
| Fresh configure and build: `AutoMixer`, `AutoMaster`, `AutoCompose` (VST3 and standalone), the three integration executables, `auto_core_tests` | **PASS**, 0 errors |
| `ctest`: core, AutoMixerIntegration, AutoMasterIntegration, AutoComposeIntegration | **PASS** 4 of 4 on each of three builds; the last is the build packed into the installer |
| `UiTests.cjs` (preview page: both products, three levels, workspace, no scrolling and no card over another at 900×600, 1100×700, 1280×800, 1440×900, 1600×1000) | **PASS** |
| `BridgeTests.cjs` (mocked plugin: every command, live meters, layout held through a pass) | **PASS** |
| `SurfaceTests.cjs` (51 host controls, 46 module passes, 203 field edits) | **PASS** |
| `ComposeUiTests.cjs` (the piano roll as before, plus: chord names and pitches for C major and A minor, every chord tone inside its scale for all seven-note scales in all twelve keys, replace and keep rules, three tabs, chords and progressions written and undone on the page, the panel fitting from 760×480 to 1600×1000) | **PASS** |
| VST3 metadata of the three built bundles against the 2.4.0 bundles installed on the machine (`moduleinfo.json`) | **PASS**: names `Auto Mixer`, `Auto Master`, `Auto Compose`, version 2.5.0; class ids identical to 2.4.0 for all three, so `Auto Compose` is `Note Bend` to a host |
| Each plugin opened as a real window (standalone build, WebView2), captured at its default size, at 1750×1150 and at 820×700 physical pixels | **PASS**: all three showed their page; Mixer and Master logged `ready: bridge 6`; every process closed with exit code 0 |
| Installer: compile; the five states rendered to pictures and inspected | **PASS** |
| Installer in a scratch folder: install over a copy of the installed `Note Bend.vst3`; reinstall; install while a plugin file is held open; a folder on a drive that does not exist; `--pick 001`; the window flow (`--go`); uninstall | **PASS**: legacy bundle replaced, installed binaries byte-identical to the built ones, the failure exits 1 and leaves the old copy and no leftovers, the bad folder exits 1, uninstall leaves nothing; the system VST3 folder and the registry were not touched |

NOT executed: the plugins inside a DAW; listening; pluginval (not installed); CPU or memory
profiling; an install into the system VST3 folder; the Windows permission prompt (the session was
elevated); any build on macOS or Linux.

## 2.4.0 — vocal and instrument mixing, Note Bend, installer (7 December 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 691 434 checks; rules 17, session protocol 7. New: without a choice the plan is bit for bit the plan of 2.3.0; vocal mixing gives a voice its treatments also where the audio does not measure like one; instrument mixing applies none to a track that measures like a voice, and a name that says voice does not undo it; the session takes the vocal track as the lead; De-ess control. Note Bend: segment shapes, pitch and pressure lines, vibrato in Hz and per beat, bend scaling, the player on one channel (bend range first, bend before note, monotonic rise, centred on stop), MPE (a channel per note, zone announced, a sixteenth note takes the oldest channel), loop seam, transport jump, replaced clip |
| Auto Mixer integration tests | **PASS (two runs of the final code)** | 14 host parameters, De-ess last. New: the kind chosen before any audio applies to the first pass; switching decides again without listening and drops every voice treatment; De-ess up and down; saved and restored; a project without a kind opens on the tab its plan belongs to, shown and not chosen, plan untouched; the landing page's hint from the track name. The reopened-project test of 2.3.0 failed once here: applying the inferred kind on load made the session balance again; the kind is now only shown |
| Auto Master integration tests | **PASS** | No kinds of mixing on the master |
| Note Bend processor tests (`Tests/BendTests.cpp`) | **PASS** | 26 checks with a stand-in transport: nothing sent while stopped; both notes per round; the first note on its beat within 4 samples, its bend sent first; vibrato swings around the note; the clip loops; stopping ends the note; incoming MIDI passes through in time; own transport; built-in tone audible only when asked for; the switch; a preview key; Esc sends all notes off on 16 channels; state; MIDI file written at 960 ticks with notes and bends, and read back |
| Interface suites (`UiTests`, `BridgeTests`, `SurfaceTests`) | **PASS** | Landing page: one question, two choices of identical size with identical buttons, no tabs, no suggestion line, no deck preview, no module list; V and I choose; no scrolling at five sizes. Two tabs of identical width and height. Vocal and instrument decks, control groups and module cards; the kind of instrument no longer offers Vocal and the keyboard steps over it. Bridge 6: `kind` command, `mixKind`. 51 host controls, 46 module passes, 203 field edits across instrument mixing, vocal mixing and the master |
| Note Bend page (`Tests/BendUiTests.cjs`) | **PASS** | Pencil click and drag; the end as a handle for length and pitch; double-click breaks a note with a point; start handle; Ctrl between the notes; Alt and a drag curves a stretch; point and cut tools; join; L; ready-made lines; Shift and a drag copies; right-click menu; velocity lane; wheel, zoom, fit; ruler; undo and redo; box select; empty clip; the toolbar fits from 760 to 1400 px; against a mocked plugin: clip in and out in the form the processor reads, playhead, host status, play, export, import, preview, panic. Three defects were found by these tests while they were written and fixed: a double-click did not reach a point while the roll held the pointer; pressing a freshly added point again removed it; tool keys were dead while a slider had the focus |
| Installer | **PASS (scratch folders)** | Built with the three real plugins (6.4 MB). Silent install: every file identical to the build by hash. A second run replaces the copies and leaves no temporary folder. `--pick 001` installs Note Bend alone. Silent removal empties the folder. The window was run for real (`--go` into a scratch folder): three rows ticked, captured. Not run: the permission prompt (this session is elevated), the entry under Installed apps and its removal (`--no-register` was used so the machine's registry was left alone), a locked plugin while a DAW is open |
| Pages in the real WebView2 | **PASS (standalone)** | Auto Mixer: landing page at 1228×972, ready on bridge 6, no page error. Note Bend: the piano roll with the processor's empty clip at 1478×972 |
| Design review | **DONE** | impeccable detector over the changed interface files: one finding (a font named but not shipped), fixed. An independent reviewer looked at nine captures; see the changelog for what was changed after it |
| Installed bundles | **PASS** | The three bundles were installed into the VST3 folder by the installer itself, run silently |
| In Fender Studio Pro | **NOT RUN by me** | Whether the host offers Note Bend's MIDI output as the input of an instrument track, and whether it passes the pitch-bend and RPN messages a VST3 effect sends, has not been observed. The MIDI file export is the path that does not depend on it. Vocal and instrument mixing have not been listened to |

## 2.3.0 — a page that holds still, one figure for the session, lighter instances (7 December 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 691 392 checks; rules 16, DSP revision 17, session protocol 6 (unchanged). The screen in front of the related-track correlation keeps the inverted, late, early, unrelated and silent cases of 2.2.0 |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Every card, the Auto button, the listening switch and the header centre are measured ten times a second from waiting through listening to the verified result: one position and size throughout. No card lies over another and the page does not scroll at 900×600, 1100×700, 1280×800, 1440×900 and 1600×1000, with and without the workspace, both products. The facts of the automatic card start level with the meter strip and the card ends level with it. No findings list, no track list; three facts; chips without figures; the reason on the chip. The stability check found one defect while it was written (the Auto button was 2 px taller with the Cancel icon), which was fixed |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | Bridge 5. A live state before the first full state is ignored; a live state keeps the controls and moves the meters and chips; while a pass is verified the readouts and spectra keep the last measurement, the title and pill stay, and nothing moves; standing by and being followed are shown; the session is one figure |
| Surface suite (`Tests/SurfaceTests.cjs`) | **PASS** | 40 host controls, 32 module passes, 135 field edits |
| Auto Mixer integration tests | **PASS (two runs of the final build)** | New: the session as two figures and the live state; a third track joins and the tracks the new balance leaves alone are not committed again; a track that becomes 12 dB louder is refined inside the session without the balance ever being dropped on either track; a saved and reopened pair keeps its balance with no new pass; two instances on one channel (the second stands by, never listens, commits nothing, counts once, the first is not aligned against its own copy, Auto does nothing on the second, the second works once the first is gone). Polarity, alignment and the rest as in 2.2.0. The refinement test failed on the first run: the "session has gone" fallback reacted to one tick in which the tracks' positions disagreed; it now needs three seconds of that |
| Auto Master integration tests | **PASS** | Unchanged behaviour; meters always on, encoder-cut measurement kept |
| Page in the real WebView2 | **PASS (standalone)** | The standalone Auto Mixer was started: the page reported ready on bridge 5 with no page error and was captured at 1228×972, the size of the user's screenshots: no overlap, facts level with the meter strip |
| Timings of the changed parts | **MEASURED** | See the table in `CHANGELOG.md`: analysis worker 55 → 8.6 ms per second of audio on a settled track; pair checks of 30 tracks 14.5% → 0.2% of the interface thread; session bookkeeping 30 → 0.6 ms per second. Micro-benchmarks on synthetic material, not a profile in a host |
| Installed bundles | **PASS** | Both copied to the VST3 folder and compared by hash |
| In Fender Studio Pro: two instances on one channel, many tracks, host CPU meter, listening | **NOT RUN by me** | The same-channel detection relies on the host handing the second insert exactly the samples the first one wrote; that is how insert chains work and it holds in the integration test, but it has not been observed in Studio Pro. If the host put anything between the two inserts, the second one would not stand by and the two would be treated as two tracks, as before |
| Windows narrower than 720 px or lower than 520 px | **LOOKED AT, not in the suites** | The stage stacks and the page scrolls; screenshots at 640×520, 700×900 and 760×700 were checked by eye |

## 2.2.0 — master and tracks linked, alignment, breaths, encoded peak, result page (12 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 691 392 checks; rules 16, DSP revision 17, session protocol 6 |
| Master-to-track link | **PASS (one module)** | Request, freshness, song position and stop conditions; a track that carries a band takes the whole asked cut, a small contributor almost none. **Not run across the two real plugins in a host**: the shared memory between the Auto Master and Auto Mixer modules has only been exercised inside one test program |
| Delay alignment | **PASS (synthetic and two plugin instances)** | A 2 ms early instance is delayed by 2.0 ms within 0.12 ms, the late one is untouched, the pair stays stable, no polarity is turned, the delay is restored from saved state |
| Polarity | **PASS** | As in 2.1.0, now with the finer tap; an inverted pair is not mistaken for half a period of delay |
| Breath control | **PASS (synthetic)** | Noise after a phrase is lowered by 4.5 to 6.3 dB at 6 dB set; a 120 ms sibilant and a quiet sung note keep their level. No recorded voice has been tested |
| Drum hits | **PASS (synthetic)** | A low hit keeps its emphasis, a high-frequency burst gets none |
| Bass notes | **PASS (synthetic)** | A note 6 dB louder than the others is found within 8 Hz and 1.5 dB; a note played four times as often is not flagged; the cut is narrow |
| Encoded peak | **PASS (synthetic)** | A sine gains nothing, a square wave overshoots; the output is lowered by the excess and never by more than 1.5 dB |
| Dither | **PASS (rule only)** | Off by default, master only. The noise itself was not measured |
| Result page | **PASS** | Written by both products in the integration tests; names the product, carries the decisions, contains no script |
| Balance targets against real mixes | **MEASURED** | 144 songs: drums -3.3, bass -4.5, instrumental +2.2 dB against the vocal (medians); targets changed to match. Seven-second excerpts of the most active part of each song |
| Album mode on four real excerpts | **PARTLY** | Tonal distance to the anchor fell for all three other songs (worst 4.8 to 3.3 dB rms). Two songs landed within 0.05 LU of the anchor. **One moved away, from -16.5 to -18.4 LUFS against an anchor at -13.9**; not investigated. Excerpts of 7 s are shorter than the material the mastering is built for |
| Auto Mixer and Auto Master integration tests, interface suites | **PASS** | 30 host parameters on Auto Master |
| Installed bundles | **PASS** | Copied to the VST3 folder and compared byte for byte |
| In Fender Studio Pro, listening | **NOT RUN by me** | |

## 2.1.0 — balance by part, unmasking, sections, polarity, room, limiter (12 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 691 365 checks; rules 15, DSP revision 16, session protocol 5 |
| Track names, balance by part | **PASS (synthetic)** | Names in many spellings; a name that the audio contradicts is ignored; a five-track session is placed inside every part's range; relations hold without a voice; no lift past peak headroom |
| Unmasking | **PASS (synthetic)** | The dip reaches its depth in the covered band only, never beyond 4 dB, not without co-playing tracks, not on the lead, not in the master |
| Sections | **PASS (synthetic)** | Verse, chorus and break told apart from the summed energy of two tracks; level, width follow the set amounts |
| Polarity | **PASS (synthetic and two plugin instances)** | Opposite polarity found, a late copy found with its delay, unrelated tracks do not correlate; in the Auto Mixer integration test exactly one of two cancelling instances turns over, a third unrelated one does not, the pair stays stable and the polarity is restored from saved state |
| Room | **PASS (synthetic)** | Decay times, pre-delay, different answers left and right, bounded |
| Limiter ramp | **PASS** | No gain step above 0.4 % per sample; a peak leaves exactly at the ceiling; random peaks never exceed it |
| Saturation at twice the rate | **MEASURED** | 9 kHz tone driven by 6 dB: 30 dB less fold-back; flat pass band at 15 kHz; exact 23-sample delay without drive |
| De-esser | **MEASURED** | 3.3 dB mean reduction of a 5.5 to 8.5 kHz noise burst at 5 dB set depth, identical for a burst 26 dB quieter; a vowel is unchanged |
| Auto Mixer and Auto Master integration tests | **PASS** | Including the changed latency |
| Interface suites (three) | **PASS** | No interface change in this release |
| Installed bundles | **PASS** | Copied to the VST3 folder and compared byte for byte |
| Real music | **NOT RUN** | The project's material folder no longer exists; no real recording has passed through 2.1.0 |
| In Fender Studio Pro | **NOT RUN by me** | The session features need several Auto Mixer instances in one project. Whether the host reports the sample position and the track names the features rely on is unconfirmed |
| Listening | **NOT RUN by me** | |

## 2.0.0 — two products only (12 November 2026)

| Check | Result | Detail |
|---|---|---|
| Build of Auto Mixer and Auto Master | **PASS** | Ninja, one job; the withdrawn third plugin has no target, source or installed file left |
| Core suite | **PASS** | 686 492 checks, rules 11, DSP revision 11 |
| Auto Mixer and Auto Master integration tests | **PASS** | Unchanged scope |
| Interface suites (three) | **PASS** | Unchanged scope |
| Installed bundles | **PASS** | Both copied to the VST3 folder and compared byte for byte |
| In Fender Studio Pro, listening | **NOT RUN by me** | |

## 1.2.0 — live link, mouth-click remover, stems against the full export (11 November 2026)

| Check | Result | Detail |
|---|---|---|
| Stems against `Teliyadhe Final.mp3` (`--stem-check`) | **PASS** | Correlation 0.997, residual −22 dB, stem-to-stem correlation at most 0.08: the stems add up to the song (they were later found to come from a separation tool, not from the original recording) |
| Vocal scan, raw against `Material/run17/Vocal.wav` | **PASS with residuals** | Short ticks 397 → 96 (audible ones 146 → 33), impulsive clicks 26 → 6, phrase spread 8.4 → 4.9 dB |
| Automatic master against the user's export | **MEASURED** | −14.0 LUFS / −1.16 dBTP against −10.6 LUFS / +1.05 dBTP; tone within 1.3 dB RMS, the automatic master has 3.3 dB less at 8 kHz and about 2 dB more at 70–90 Hz |
| Damaged stems (`Material/bad` → `Material/rescue4`) against the clean result (`Material/run17`) | **PASS with the 1.1.0 limits** | Master tone 3.9 → 0.9 dB, loudness 1.7 → 0.0 LU, balance 1.1 → 0.1 dB |
| Core suite | **PASS** | 686 492 checks, rules 11, DSP 11, with the live-stage and click-remover tests |
| Processor integration suites, browser suites | **PASS** | Latency expectation now 8 ms |
| Live link inside a real host | **NOT RUN** | Exercised by the harness (instances in one process, block by block). A host that isolates every plugin in its own process would leave the link idle |
| Listening | **NOT RUN by me** | `Material/run17/master.wav`, `Material/run17/Vocal.wav` |

## 1.1.0 (first built as 0.11.0) — rescue of damaged stems (11 November 2026)

| Check | Result | Detail |
|---|---|---|
| Damaged stems (`Material/bad`) mixed and mastered unattended (`Material/rescue2`) against the clean result (`Material/run13`) | **PASS with limits** | Master tonal distance 3.7 → 0.9 dB, loudness error 1.6 → 0.3 LU, balance error 1.1 → 0.1 dB; all four stems classified as on the clean run; vocal balance 6.2 → 0.4 dB, tail 330 → 90 ms; track level errors at most 1.8 dB |
| Equaliser faults inside single instruments | **NOT RECOVERED** | Bass boom, drum boxiness, ensemble harsh bell: 0–9 % of the tonal distance recovered on the stem; the difference is corrected only in the sum |
| Clean stems, same rules | **PASS (no regression)** | No rescue stage engaged; mix −18.9 LUFS, master −14.0 LUFS, −1.13 dBTP as in 0.10.0; vocal phrase spread 6.3 dB |
| Core suite | **PASS** | 686 479 checks, rules 10, DSP 10, including the new balance, tail, muffled-voice, level and closed-loop tests |
| Processor integration suites, browser suites | **PASS** | Unchanged scope |
| Listening | **NOT RUN by me** | `Material/rescue2/master.wav` against `Material/run13/master.wav`, and `Material/rescue2/Vocal.wav` against `Material/bad/Vocal - damaged.wav`, for the user |

## 1.0.0 (released as 0.10.0) — the voice on real material (11 November 2026)

| Check | Result | Detail |
|---|---|---|
| Vocal scan, raw stem vs processed (`Material/run12/Vocal.wav`) | **PASS with residuals** | Phrase spread 8.4 → 6.3 dB; 400 ms spread 12.2 → 9.3 dB; clicks 26 → 8, every residual 5–15 dB quieter than the original; mouth bursts 461 → 316, almost all under 3 ms and below −40 dBFS |
| Session mix and master | **PASS** | Mix −18.8 LUFS, peak −4.1 dBFS; master −14.0 LUFS on a −14.0 goal, −1.13 dBTP, crest 16.7 → 15.0 dB, LRA 5.7 LU, limiter ≤ 1.8 dB |
| Core suite | **PASS** | Rules 9, DSP 9; rider bound expectation updated (6 dB at half strength) |
| Processor integration suites, browser suites | **PASS** | Unchanged scope |
| Listening | **NOT RUN by me** | `Material/run12/master.wav` and `Material/run12/Vocal.wav` for the user; the eight residual clicks sit at 66.5, 80.5, 217.0, 217.1, 224.6, 225.9, 227.2 and 236.2 s |

## 0.9.0 — real material: Teliyadhe stems (11 November 2026)

Four stems (Bass, Drums, Ensemble, Vocal; 271 s, 44.1 kHz MP3; the "Instrumental" stem is the
sub-mix of the other three, correlation 0.88, and is excluded). `--mix-session` with the four
instances listening together, then `--master-file` on the summed mix. Renders and scorecards are in
`Material/out180` (first run, old rules, quick listening) and `Material/run5` (final).

| Measure | First run (0.8.0 rules, 20 s decisions) | Final (rules 8, whole-song listening) |
|---|---|---|
| Vocal classified as | Low-register foundation | Voice-like lead (inferred lead element) |
| Drums classified as | Low-register foundation | Percussive |
| Ensemble classified as | Percussive | Mixed character |
| Bass classified as | Low-register foundation | Low-register foundation |
| Shared headroom trim | −14.9 dB | −0.9 dB |
| Mix bus | −32.4 LUFS, peak −18.6 dBFS | −18.4 LUFS, peak −4.9 dBFS, crest 15.6 dB |
| Master | −24.4 LUFS (gain capped), TP −10.7 dBTP | −14.0 LUFS (goal −13.7), TP −1.12 dBTP, limiter ≤ 0.8 dB, crest 15.6 → 15.0 dB, LRA 5.9 LU |
| Verification | Transient shaping raised the crest by 8–11 dB on three tracks | Every track verified; drums confirmed over 274 s |

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | Rules 8; two synthetic expectations updated to the new attack amount and trait definitions |
| Auto Mixer / Auto Master processor integration suites | **PASS** | Quick listening in the timed tests; whole-song mode exercised by the harness |
| Interface preview, bridge and exhaustive surface suites | **PASS** | Listening-mode switch; `listenMode` echoed in the mock states |
| Technical criteria on this song | **PASS** | No clipping, true peak under the ceiling, loudness on goal, crest and loudness range preserved, every stem verified |
| Listening evaluation | **NOT RUN by me** | `Material/run5/master.wav` and the processed stems are ready for the user to audition |

## 0.8.0 — sidechain keying, level panels (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 686 456 checks, DSP revision 8, rules 7 |
| Auto Mixer / Auto Master processor integration suites | **PASS** | New `sidechainTests` on the mixer (bus layout, keyed reduction capped by the duck depth, reported level, key amount 0); 77 fields round-trip |
| Interface preview, bridge and exhaustive surface suites | **PASS** | Off filters activate on click; level panel rows; sidechain values hidden on the master |
| Captures | **PASS** | Compressor in two-knob rows with the key chip; gain and limiter level panels; equaliser with the low-pass off and on |
| MSVC build and install at 0.8.0 | **PASS** | See the install note below |
| Sidechain routing inside Fender Studio Pro 8 | **NOT RUN by me** | Route a track to Auto Mixer's sidechain input and confirm the key chip and ducking |

## 0.7.2 — edge-to-edge bands, stereo field, LED meters (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview, bridge and exhaustive surface suites | **PASS** | Unchanged scope on the rebuilt page (the free threshold handle still emits `set` for threshold and ratio) |
| Captures | **PASS** | Equaliser fills to the borders; equaliser matrices intact at 960×640; stereo field; compressor with a dragged threshold point and the LED reduction bar; gain module LED bars; limiter bars |
| Core and processor suites; MSVC build and install at 0.7.2 | **PASS** | Unchanged engine; see the install note below |

## 0.7.1 — matrix spacing (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview suite, bridge and surface suites | **PASS** | Unchanged scope on the rebuilt page |
| Captures with held values | **PASS** | Equaliser matrices at 1280×800 and 1100×700 and the dynamic EQ matrix at 1100×700: pills apart, both equaliser blocks side by side, no inner scrolling |
| MSVC build and install at 0.7.1 | **PASS** | See the install note below |

## 0.7.0 — movable shelves, release-on-return, smooth curves (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 686 222 checks, DSP revision 7 |
| Auto Mixer / Auto Master processor integration suites | **PASS** | 74 fields round-trip through set / release; a hand-set value reads manual and is released when brought back; locks and bypasses per module; Auto re-decides tweaks |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Air node moves in frequency; a knob nudged and nudged back is released by itself; equaliser matrices; everything from 0.6.0 |
| Native bridge and exhaustive surface suites | **PASS** | 40 host controls, 32 module passes, 132 field edits |
| Captures | **PASS** | Smooth curves, aligned pills, two equaliser matrices, movable shelves; inner scrolling only for the two sixteen-knob modules at 900×600 |
| MSVC build of both bundles and standalones at 0.7.0; bundles installed | **PASS** | See the install note below |
| Review inside Fender Studio Pro 8 | **NOT RUN by me** | The user's screenshots drove this release |

## 0.6.0 — explicit locks and bypasses, pro-grade graphs (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite | **PASS** | 685 924 checks (unchanged contracts) |
| Auto Mixer / Auto Master processor integration suites | **PASS** | New: a pressed Auto releases plain tweaks and keeps the locked compressor; a value set by hand to its neutral reads `manual`, not `off` or `locked`; module bypass / lock still round-trip for every module |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Manual chip instead of locked after a tweak; auto pills on untouched workspace values; dynamic EQ matrix of sixteen knobs; filters reachable from the Tone group; everything from 0.5.2 |
| Native bridge and exhaustive surface suites | **PASS** | 40 host controls, 32 module passes, 124 field edits |
| Captures | **PASS** | Equaliser with per-band curves, dynamic EQ with matrix, compressor with live marker, Tone group with direct filters, deck and header close-ups at 2×; no inner scrolling at 1100×700 and above |
| MSVC build of both bundles and standalones at 0.6.0; bundles installed | **PASS** | See the install note below |
| Review inside Fender Studio Pro 8 | **NOT RUN by me** | The user's screenshots drove this release |

## 0.5.2 — centred labels, editable main graph, steady deck (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Main graph nudges a band in Advanced and the band is held, double-click releases it; the deck reserves its reset slot; everything from 0.5.1 |
| Native bridge and exhaustive surface suites | **PASS** | Unchanged scope on the rebuilt bundle |
| Close-up captures (2× scale) | **PASS** | Header tabs and pills centred; deck identical in height with and without a moved knob; moved knob shows one ring with a single value arc |
| Core and processor integration suites; MSVC build and install at 0.5.2 | **PASS** | See the install note below |
| Review inside Fender Studio Pro 8 | **NOT RUN by me** | The user's screenshots drove this release |

## 0.5.1 — card strip and controller box (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | 0.5.0 checks re-targeted: four centred group cards without arrows; sixteen module cards five at a time with Previous / Next paging one card; card switch bypasses and marks the card; module lock marks the card; controller box with graph left and all values right; output module level meters; custom targets in the Direction card; no page scrolling at the five sizes with and without the workspace |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | Commands through the card strip and controller box; live reduction in the controller head |
| Exhaustive surface suite (`Tests/SurfaceTests.cjs`) | **PASS** | 40 host controls, 32 module passes, 124 field edits through the card strip (cards in processing order, hidden modules absent from the strip) |
| Core and processor integration suites | **PASS** | Unchanged code; re-run on the 0.5.1 binaries |
| Screenshot validation | **PASS** | Both products, main page, Controls and every module captured at 900×600 … 1600×1000; single knob ring, compact release pill, themed scrollbars, controller box without inner scrolling except the dynamic EQ at 900×600 |
| MSVC build of both bundles and standalones at 0.5.1; bundles installed | **PASS** | See the install note below |
| Review inside Fender Studio Pro 8 | **NOT RUN by me** | The 0.5.0 review screenshot drove this release; the fixes are verified in the browser suites only |

## 0.5.0 — the premium interface (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Core suite (`auto_core_tests`, MSVC x64 Release) | **PASS** | 685 924 checks (unchanged contracts) |
| Auto Mixer / Auto Master processor integration suites | **PASS** | Everything from 0.4.3; the snapshot now carries the meter exports (`expanderDb`, `riderDb`, `glueDb`, `deesserDb`, `dynamicGr`, `bandGr`, `peaks`) |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Neutral knobs with `auto` hints; placeholders until measured; the automatic pass reaches a verified result; chain chips with live reduction; four track cards; output meters with peak hold; hover readout (frequency, input level, EQ gain); rotary knob: wheel ignored unless focused, arrow and Shift fine steps, Release button, drag, Backspace reset, numeric entry by double-click, Alt+double-click reset; Advanced: workspace button under Auto, node click opens the equaliser, Controls / Modules and the secondary tab strips, role dropdown (list, keyboard, Escape closes only the list), reference, group reset; Modules: 16 track modules, bypass from the module card with the tab dot, threshold and ratio handles on the transfer curve, eight EQ nodes (keyboard, drag, double-click), four dynamic bands, crossover order and spacing, band click selects its amount, lock / unlock, release, module reset, repair switch, stereo tools, output levels, All to automatic; snapshots; Expert; undo / cancel / bypass; Auto Master: deck labels, goal / ceiling / range readouts, style and profile dropdowns, Custom targets, master control groups, switches, limiter display, glue curve, per-band GR bars. No page scrolling at 900×600, 1100×700, 1280×800, 1440×900 and 1600×1000 with and without the workspace; no runtime errors |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | All commands through the new workspace, numeric entry sends the typed value, progress bar, live reduction shown in the module side panel and the compressor graph, chain chips, output meters follow `peaks`, track cards, state pill, master dropdowns and metrics, custom targets on the deck, track-only modules hidden on the master, no page scrolling at the five sizes |
| Exhaustive surface suite (`Tests/SurfaceTests.cjs`) | **PASS** | Both products: 40 host controls emit `param`, 32 module switch / lock passes, 124 field edits emit `set` within range and `release` (knobs, graph nodes, crossover handles, band areas, switches, values under *More values*) |
| Screenshot validation | **PASS** | Both products, main page and every workspace tab, captured at the five sizes of the brief (`AUTO_SCREENSHOTS`); inspected: no clipped text, no overlapping cards, graphs fill their boxes, nodes and labels pixel-accurate |
| MSVC build of both bundles and standalones at 0.5.0; bundles installed | **PASS** | See the install note below |
| Workspace, knobs, dropdowns and meters inside Fender Studio Pro 8 | **NOT RUN by me** | Open Advanced, drag an EQ node and a crossover, and watch the output meters while playing |
| Host window resize inside the DAW | **NOT RUN by me** | The page reflows between 900×600 and 1600×1000 in the browser suites; the DAW's own resize handling is untested |

## 0.4.3 — graph editors and exhaustive surface tests (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Exhaustive surface suite (`Tests/SurfaceTests.cjs`, mocked backend built from the generated field table) | **PASS** | Both products: 40 host controls emit `param` with their id from the main page or their controls card (knobs by keyboard, selectors, switches; custom targets after choosing the Custom profile); 32 module cards switch off (reported as bypassed when echoed) and on, pick and lock; 124 field edits emit `set` within range through knobs, equaliser nodes, dynamic-EQ nodes, crossover handles or switches, and each held field offers and sends `release`; Room / Tempo delay hidden on the master, Limiter / Glue hidden on the mixer, Pan / Three bands hidden on the master, Soft clip hidden on the mixer |
| Processor exhaustive check (`exhaustiveTests` in `Tests/PluginTests.cpp`, both products) | **PASS** | All 70 fields set through the bridge, read back from the effective settings and the snapshot as held, released to the plan value; all 18 modules bypassed (every field at its bypassed value, reported), re-enabled, locked, unlocked; every host parameter driven to its maximum, minimum and default and read back; effective settings neutral field by field afterwards; a manual 250 Hz high-pass removes > 75 % of a 60 Hz tone's energy and releasing it restores > 80 % |
| Auto Mixer / Auto Master processor integration suites (complete) | **PASS** | Everything from 0.4.0 plus the exhaustive check |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | 0.4.2 checks plus: equaliser editor with eight nodes; nudging a band by keyboard holds it and raises its gain; dragging a band up and right raises gain and frequency; double-click returns it to automatic; dynamic EQ shows four bands and arrow-down deepens one; arrow-right moves a crossover; 16 module cards per product |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | Equaliser graph rendered from native fields; all panel commands |
| Design preview captures | **PASS** | Equaliser, dynamic EQ, multiband and compressor controllers of both products captured at 1180×900; graphs pixel-accurate (no stretched text or circles) |
| MSVC build of both bundles and standalones; bundles installed | **PASS** | Interface and tests only; see the install note below |
| Graph editors inside Fender Studio Pro 8 | **NOT RUN by me** | Open a module card and drag a node; verify the knobs follow and the held value turns amber |

## 0.4.2 — card strip and controller box (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Panel button in the status card; only Controls and Modules tabs; empty controller messages; mixer control cards (4) and their controller knobs, Source controller with the role selector and reference load / clear; a controller knob edits the same control as the main page and the card shows "1 moved"; "This group to automatic"; 18 module cards each with an on/off switch; bypass from the card; Equaliser controller with its curve and ≥ 8 knobs; Lock / Unlock from the controller; a field knob moved by keyboard is held, offers "auto" and releases; Reset; Esc; Expert shows the repair module's de-click switch; master control cards (4) with Image and output switches, Mono bass, Direction with style / profile and custom targets; Limiter controller visualisation; no page scrolling at six window sizes with the panel open on both tabs; no JavaScript errors |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | All commands issued through the strip and controller box (`param` from the Source controller, `module` from a card switch, `lock` from the controller, `set` from a field knob with the real value, `release`, `reference`, `clearReference`, `reset`); held / locked rendering and the equaliser curve from native fields; Expert tabs limited to Controls and Modules |
| MSVC build of both bundles and standalones; bundles installed | **PASS** | Interface-only change; processor suites unchanged from 0.4.0 |
| Panel inside Fender Studio Pro 8 | **NOT RUN by me** | Open Advanced or Expert, press the button under Auto; pick a card; the controller box should fill the panel |

## 0.4.1 — the Advanced / Expert panel (10 November 2026)

| Check | Result | Detail |
|---|---|---|
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Main page identical in every level (six Simple knobs, no rack, one panel button in Advanced / Expert); panel opens with Controls cards (role selector and options, extra knobs), Modules tab with 18 cards and ≥ 6 visualisations, bypass / lock / manual field / release through the panel, reference load and clear in the Controls tab, panel knobs and main-page knobs are the same controls, Reset from the panel head, Esc closes; Expert panel: Analysis (measurements, plan and performance, loudness history, spectrum), Decision log (log, processing order, findings), every flag field in Modules; master panel: True-peak and Limiter on, Mono bass, Direction card with style and profile; no page scrolling at six window sizes with the panel open on every tab; no JavaScript errors |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | All commands issued through the panel (`param` from the role selector, `module`, `lock`, `set`, `release`, `reference`, `clearReference`, `reset`), held / locked rendering and visualisations from native fields, Expert tabs rendering native log and measurements |
| MSVC build of both bundles and standalones; bundles installed | **PASS** | See the 0.4.0 table for the unchanged processor checks; the processor suites were not rerun (interface-only change, bridge contract unchanged) |
| Panel inside Fender Studio Pro 8 | **NOT RUN by me** | Open the plugin, choose Advanced or Expert, press the button; the panel should fill the plugin window and scroll inside itself |

## 0.4.0 — the control layer (10 November 2026)

Run date: **10 November 2026** (0.3.0 results from 9 November are kept below where they still apply).
Environment: Windows 11 Pro 10.0.26200 x64, 15.7 GB RAM (the 9 November runs were made with 0.5 GB
free because of a cryptominer infection that was removed that night; the 0.4.0 runs had 7 GB free);
Visual Studio 2022 Build Tools 17 (MSVC 14.44, Windows SDK); CMake 4.4.4 and Ninja via pip; JUCE 8.0.12
(SHA-256 verified); WebView2 SDK 1.0.2903.40 and runtime 157.0.4341.42; Zig 0.17.1 clang for the
portable suite; Node.js 18.20.5; Playwright 1.51.1 Chromium; Fender Studio Pro 8 (PreSonus engine
5.2.0) installed on the machine; display scale 125 %. This record describes executed checks only.

## 0.4.0 — control layer, bridge 4, DSP 6

| Check | Result | Detail |
|---|---|---|
| Portable core suite (`Tests/CoreTests.cpp`, zig clang `-O2`, Windows x64) | **PASS** — 685 924 checks | Everything from 0.3.0 plus rules 6: field table (unique ids, every group listed, clamping, lookup); neutral controls reproduce the master and track plans byte for byte; Intensity 0 removes corrective amounts and keeps the level, Intensity 2 stays within the field ranges; mixer macros (Focus +3 dB presence, Punch +4 dB attack gain and slower attack, Warmth +3 dB shelf and harmonics, Width −1 halves the image, Air, Room, Delay, trims); master macros (Loud, Calm 6 dB, Dynamics, per-band amounts, Mono bass / limiter / true-peak switches, Thick, Mid bell with its own frequency, output trim never above 0 dB); styles (Warm, Dynamic, Loud +2 LU with soft clip, Transparent, Wide); delivery profiles (Classical −23 / −3 / no compression, Custom honoured, Club bounded by the 8 dB increase limit); roles (declared bass keeps its low end, explained); reference matching (brighter reference raises treble by ≤ 3 dB, loudness follows within the limit, explained); manual fields and module locks (held field overrides only itself, lock holds the group across new automatic values, unlock releases); harshness detection and the automatic calm band; DSP 6: DC filter removes a constant offset, presence / air / body bands measured at their frequencies, `eqResponseDb` neutral and +6 dB cases, per-band amount 0 exempts a band from multiband compression |
| MSVC x64 Release build of both VST3 bundles, both Standalone apps and both integration executables | **PASS** | Ninja, `-j 3`; bundles 5.5 MB each |
| Auto Mixer processor integration suite | **PASS** | 0.3.0 checks plus: 13 host parameters (Bypass first, all controls neutral); Intensity changes the effective settings without a new pass; Input trim adds to the gain stage; Track role Bass re-decides instantly (hpf 20 Hz) as an undoable pass; manual gain field overrides the plan; module lock holds every field of the compressor across a complete re-analysis; module bypass holds the equaliser at neutral (switches off) and enable releases it; releasing a field returns it to the plan; snapshots A/B keep separate control sets; schema 6 round trip restores controls, manual fields, interface level and the plan; reference WAV measured by the worker, matched and explained, reported to the interface, cleared, missing file reports an error |
| Auto Master processor integration suite | **PASS** | Same plus: 29 host parameters; Style Warm is a new undoable pass whose plan names the style; Delivery profile Classical constrains goal (−23 LUFS) and ceiling (−3 dBTP); Undo restores and holds; Loud adds drive; Calm, limiter and true-peak switches reach the engine; after a state reload a style change re-decides from the restored analysis features without new audio; complete-file analysis: 6 s 997 Hz fixture −24.45 → −16.45 LUFS at the derived −16.45 LUFS goal; export measurement; invalid file |
| Interface preview suite (`Tests/UiTests.cjs`) | **PASS** | Simple shows six neutral knobs and no rack; the automatic pass runs without touching a control; knob keyboard, pointer drag and double-click reset; Advanced: more knobs, 18 module cards, Track role options, module bypass and lock, manual field set and release, reference load / clear, snapshot B, Reset returns every knob to neutral; Expert: measurements, decision log, processing order, performance; Undo / pause, cancel, Bypass toggle; Auto Master: Style and Delivery profile option lists, Simple knob set (Intensity, Loud, Low, Mid, High, Dynamics, Width), goal and ceiling metrics, gain-reduction meters, Custom profile reveals loudness and ceiling knobs, True-peak and Limiter switches on, Mono bass selector; no page scrolling at 1180×900, 980×720, 760×560, 640×520, 1600×1000 and 900×620 in every level and both products; no JavaScript errors |
| Native bridge suite (`Tests/BridgeTests.cjs`) | **PASS** | `ready{bridge:4}`; nothing claimed and no controls before the first native state; `auto`, `undo`, `bypass`, `param` (knob and selectors carry real values, the echoed state is displayed), `mode`, `slot`, `module`, `lock`, `set`, `release`, `reference`, `clearReference`, `reset` commands; held field and locked module rendering; session list with placement in Advanced; Expert decision log and measurements; master metrics, selectors and GR meters; no page scrolling |
| Standalone apps open; embedded WebView2 page loads and reports ready on bridge 4; live state renders the controls | **PASS** | Both products at their default window: title row with level tabs and snapshots, spectrum, status card (Style / Delivery profile on the master), metrics, knob row, diagnostics; a page-side diagnostic (removed again) confirmed every section inside the 980×720 viewport |
| Complete-file analysis of the 32 s demo song (`Examples/make_demo.py`) with the 0.4.0 binaries | **PASS** (see below) | Identical decisions and measurements to 0.3.0: the automatic path is unchanged |
| Interface after a host-driven window resize on a 125 % display | **NOT VERIFIED** | Moving the standalone window from an external, non-DPI-aware script produced inconsistent window geometry and a page viewport larger than the visible area; dragging the standalone's corner with synthetic mouse input did not resize it. The page itself lays out correctly for any viewport (browser suites). A deferred re-application of the WebView bounds after each resize was added as a safeguard; verify by resizing the plugin window inside the DAW |
| Fender Studio Pro 8 scan and insert | **PASS for 0.3.0 bundles**; 0.4.0 bundles installed, not yet reopened in the host by me | `VSTPlugInScanner.log` listed both bundles on 9 November; the 0.4.0 bundles replaced them in `C:\Program Files\Common Files\VST3` on 10 November at 01:08; rescan or restart the host |
| pluginval | **NOT RUN** | Running the downloaded binary was blocked by this session's permission policy; run `pluginval --strictness-level 5 --validate "<bundle>"` manually |
| Playback through the inserted plugin in Studio Pro with real material; steering with the controls while listening | **NOT RUN by me** | The processor suites cover the same paths synthetically |
| Listening evaluation, ITU/EBU conformance, CPU profile | **NOT RUN** | As before |

### Measured demo song (`AutoMasterIntegrationTests --file-report Pre-master.wav`, 0.4.0 binaries, neutral controls)

| Quantity | Input | Output |
|---|---|---|
| Integrated loudness | −16.90 LUFS | −14.86 LUFS (derived goal −14.03) |
| True peak | −0.56 dBTP | −1.02 dBTP (ceiling −1.0, within tolerance) |
| Crest factor | 17.5 dB | 15.4 dB |
| Limiter peak reduction | — | 4.7 dB (budget 5.3 dB) |

Decisions reported: gain +2.9 dB; −1.2 dB body bell near 300 Hz (11 dB low-mid excess); −0.6 dB low
shelf (heavy low end); three-band control 1.6:1 with crossovers at the measured valleys 159 Hz and
2569 Hz; low band 2.0:1; release timed to the measured 60 BPM onset period; 0.68 dB measured output
reserve; three candidate renders; achieved −14.9 LUFS against the −14.0 goal with quality constraints
taking precedence. No calm band engaged (no harshness ≥ 6 dB above its neighbours), no repair.

## 0.3.0 — Windows build and host results (9 November 2026)

| Check | Result | Detail |
|---|---|---|
| MSVC x64 Release build of `Auto Mixer.vst3`, `Auto Master.vst3`, both Standalone apps, core and integration test executables | **PASS** | Ninja generator (the Visual Studio generator's MSBuild crashed with an out-of-memory exception on the then 0.5 GB-free machine); `-j 1`/`-j 2` |
| Core suite, MSVC build | **PASS** — 683 252 checks | Identical results to the clang build |
| Auto Mixer / Auto Master processor integration suites | **PASS** | Bypass as the only parameter; autonomous commit; verification; fixed settings during playback; Undo + hold; Auto/cancel; identical re-analysis; schema 5 round trip; schema 3 migration; session discovery, coordinator election, one pass per configuration, isolation of a differently positioned instance; mono/stereo at 44.1/48/96 kHz; 8193-sample blocks; zero audio-thread allocations; latency-aligned bypass; offline rendering never analyses; complete-file analysis |
| Standalone apps open with the live page | **PASS** | Compositor captures of both products |
| Fender Studio Pro 8 scan | **PASS** | `VSTPlugInScanner.log` lists both bundles; `Plugins-en.settings` records `Auto Mixer` and `Auto Master`, vendor Auto Audio, category AudioEffect; blocklist empty |
| Fender Studio Pro 8 insert | **PASS** | Both products render their full interface inside the host window (screen captures); status "Waiting for audio" with no input |
| Viewport-filling interface after the host review | **PASS** | No page scrolling at six window sizes; footer and explanatory text removed |

## Measured examples from the executed suites (rules 5 and 6)

| Fixture | Rule | Result |
|---|---|---|
| Noise + 60/120/180/240 Hz series, 6 s | Hum detection | humHz 60, contrast ≥ 10 dB; lone 60 Hz tone → none; gated bass → none |
| 1 kHz tone + 8 single-sample spikes in 4 s | Click rate / de-click | 2 per second; output second-difference < 0.05 vs 1.4 in |
| 1.5× sine clipped at ±0.9 | Flat tops / de-clip | > 1000 runs, level 0.90; plan threshold 0.895; reconstruction peak > 0.85 |
| 6 s at −20 dB then 6 s at −40 dB | LRA | 10–30 LU; steady tone < 1 LU |
| Dense mix (crest 7), narrow and correlated | Master rules | soft clip on, high-band width 1.1, LRA 15 → ratio ≤ 1.2 |
| Flat spectrum with a +12 dB band near 3.5 kHz | Harshness / calm band | excess ≥ 6 dB located; automatic calm depth > 0 at that band |
| Dynamic mix plan with neutral `Controls` | Control layer | identical `Settings` bytes |
| Voice-like plan, Focus / Punch / Warmth / Width −1 / Air 0.5 | Control layer | presence +3 dB, attack gain +4 dB and attack ×1.5, low shelf +3 dB with ≥ 2 dB harmonics, width ×0.5, air +2 dB |
| Dynamic mix, Style Loud | Styles | goal +2 LU, soft clipping on |
| Quiet mix (−30 LUFS), Club profile | Profiles | goal bounded to −22 LUFS by the 8 dB increase limit |
| 1 kHz tone, Role Bass | Roles | high-pass 20 Hz instead of 90 Hz |
| Reference 10 dB brighter above 6 kHz | Reference | treble raised by ≤ 3 dB, explained |

## Reproducing the checks

Core (any C++20 compiler):

```sh
cmake -S . -B build-core -DAUTO_BUILD_PLUGINS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core && ctest --test-dir build-core --output-on-failure
```

Interface:

```sh
cd UI && npm ci && npm run build && npx playwright install chromium && npm test
```

Plugins and processor suites (machine with Visual Studio 2022):

```powershell
.\scripts\build-windows.ps1 -IntegrationTests
```

An instrument of yours inside Auto Compose's rack, without a DAW (loads it, plays a phrase, opens and closes its window, prints what happened):

```powershell
.\build\AutoComposeIntegrationTests.exe --host-window "C:\Program Files\Common Files\VST3\Nexus.vst3"
```

## Host acceptance procedure (pending)

1. Build and install both bundles; scan and open them in the DAW; confirm the reported latency (2 ms on tracks) is compensated and A/B stays aligned; resize the plugin window and confirm the page reflows without clipping on a scaled display.
2. Insert Auto Mixer on a mono vocal with a plosive, a hummy DI bass, a clipped drum loop and a dense stereo loop; play. Confirm each commits after about 20 active seconds with the expected repair reasons, verifies, then holds; confirm the "Playing together" list and a single session balance.
3. Steer: turn Focus and Punch on the vocal, set the drum loop's role to Drums, lock the bass's equaliser, run Auto again and confirm the locked module is untouched; switch snapshots A/B/C.
4. Press Undo on one track: it reverts and pauses; the others keep their balance. Press Auto: a fresh pass runs.
5. Insert Auto Master last; play the complete song; compare the reported goal, achieved loudness, loudness range and true peak with an independent meter on the export (`ffmpeg -af ebur128=peak=true`); try Style Warm and Loud, the Streaming and Classical profiles, a reference recording, and the loudness-matched compare; check the encoded-peak flag against an AAC/MP3 encode.
6. Save, reopen, freeze/unfreeze, change block size and sample rate, bounce offline; confirm settings, controls, locks and sound are unchanged and analysis never runs during the bounce.
7. Conduct blind, loudness-matched listening on real multi-genre material, with particular attention to the automatic room, delay, saturation, transient and calm decisions and to each style, before treating a technically passing result as a good mix.
8. Auto Compose 3.0.0, on an instrument track: draw a few notes and confirm the piano is heard at once and sounds like a piano; play it from a keyboard; right-click a note, right-drag across several; bend a note with the buttons under it and with Alt + drag and confirm the piano follows.
9. Instruments: add Omnisphere (open its window once: it was silent in tests until then), confirm the clip plays through it and the piano has stepped aside; add a second instrument and confirm both sound; set one to Copies with three copies, draw a chord whose notes bend apart and confirm they do; set an MPE instrument to MPE and confirm the same; watch the host's processor meter with the copies running.
10. Parts: add a part for a bass line, send it to one instrument only, let it repeat every bar; mute and solo parts while the clip plays.
11. Chords: open the wheel; select one note, then two, then three in the roll and confirm the list narrows and names the chord; drag the middle of the wheel into the roll and onto the chord line; let four chords be written by rule and listen to them.
12. MIDI (replaced by step 22 from 3.2.0; the chip is gone): drag the MIDI chip, a part and a selection of notes onto tracks of the host and confirm editable clips arrive with their bends (the drop itself was never tried in a DAW); where the host takes MIDI from an instrument, record its live output.
13. Save and reopen the project and confirm the instruments come back with their sounds; open a project that held Auto Compose as an effect and note what the host does; bounce offline and compare with what was heard.
14. Auto Mixer on a bus: one instance on a drum-and-bass group set to A group, one on the mix bus set to The whole song, before Auto Master; confirm by ear that the low end holds when kick and bass hit together and that nothing pumps; confirm the instances on the tracks still balance among themselves and take no notice of the bus instances.
15. Auto Compose 3.1.0, transport: press Play, then Space (pause), Space again (it goes on from there), Shift + Space (stop). Click in the ruler and press Play: it starts there. Drag the flag at the end of the ruler and confirm the clip ends there.
16. A bend heard: with the clip stopped, pull the end of a note up and down and confirm the note sounds and follows the hand, through the piano and through a loaded instrument; switch it off under ? > Settings and keys and confirm it is silent.
17. Parts lane: with two parts, drag a block to another bar and confirm its notes went with it; pull its right edge out and confirm the part repeats up to there; take the Cut tool and click a block; join the two halves again from the part's menu.
18. Time signature: set 3/4 and 6/8; confirm the bar lines, the position readout and the metronome (a higher tick on the first of every three, or of every six eighths); drag the MIDI chip onto a track and confirm the DAW shows the signature.
19. Outputs: set an instrument to Out 2; in the DAW's mixer switch that output of Auto Compose on and confirm the instrument arrives there and no longer on the main output. Reopen a project saved with 3.0.0 and note whether the host says anything about the plugin's outputs.
20. Listening for MPE: add an instrument that has MPE (switched on) and one that has not, and compare what each layer says with what is known of the instrument; with MPE switched off in the first, press Listen again and confirm the answer changes. Note what the layer says of the memory an instrument took against what the system's task manager shows.
21. Settings: set the size of the page to 125 % and 150 % in the DAW's plugin window and work in the roll (place, bend, the chord wheel, a dropdown); give the Pencil another key and confirm it; close and reopen the plugin window, then the DAW, and confirm both are kept. Make a scale and a chord of your own and find them again in another project.
22. Auto Compose 3.2.0, notes into the DAW: select a few notes with bends (Ctrl + A for all of the part) and drag them out of the plugin window onto an instrument track. Confirm one clip arrives, on one track, with the same notes, lengths and bends as in the roll. Do the same with a part, by its chip or its block, and with Shift held (every part). Note what the DAW shows for a chord whose notes bend differently (in one channel they share a bend).
23. Legato: draw two notes a tone apart, one after the other, and slide the first into the second with the "slide out" button under it. Confirm a tie appears, and that Omnisphere, then two other instruments, play it as one note without a new attack. Switch "Glides join notes" off in the MIDI panel and hear the difference. Try a bass drop of an octave and a glide through three notes.
24. Bend range: on the layer of each instrument read the line under "Notes bend". Where it says the instrument bends less than the clip needs, raise the bend range inside the instrument, press Listen, and confirm the line changes and the glide lands on pitch.
25. Instruments: press "Add an instrument"; confirm the cards show instruments only, two to a row, and that the Waves instruments appear one by one. Open a layer and judge the card.
26. Vibrato: put a vibrato on a long note (L). Pull the dot at its start down and hear it grow; double-click in the strip over it, drag the point up and hear it speed up. Drag the arrow after a note to another pitch and hear the note go on.
27. Chords: open the chord panel. Press several chords (nothing may be written); drag one into the roll, then another after it; select one note in the roll and scroll through every chord that holds it; drag a chord onto a chord of the chord line. Judge whether the wheel reads well.
28. Listen tool (H): press in the roll over a chord and confirm it sounds and is named; drag along the clip; press a single note. Then: a drag in the ruler, Play (the stretch repeats); set the start marker in bar 3 and choose 3/4 in the signature list; Ctrl + drag a block in the Parts lane.

29. Auto Compose 3.2.1: draw a few notes and delete some, one at a time and by a right-drag across several; judge whether the growing in and the folding away feel quick and quiet enough to work with all day. Open "Add an instrument", open Waves and another maker, and judge the boxes.

This alpha is suitable for development and controlled evaluation. The gates marked NOT RUN or NOT VERIFIED must be completed before calling it a production-ready product.
