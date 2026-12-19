# Auto Mixer, Auto Master & Auto Compose

**Three native VST3 plugins: two that mix and master automatically, with a complete steering surface on top, and an instrument with a piano roll that bends notes, a chord wheel and a rack for VST3 instruments. Version 3.1.0 — development alpha (numbering: `docs/VERSIONING.md`). State schema 7 · decision rules 18 · DSP revision 17 · session protocol 7 · UI bridge 7.**

**Install:** run `AutoAudio_3.2.2.exe` (next to `START_HERE.txt`). It installs Auto Mixer, Auto Master and Auto Compose into the VST3 folder and replaces a `Note Bend.vst3` it finds there (Auto Compose is that plugin under its new name; projects made with Note Bend open in it). Build it with `installer/build-installer.ps1` after the plugins. Current status and what was tested: [`../status.md`](../status.md).

**Auto Mixer** opens on a landing page that asks what is on the track: a voice or an instrument. Vocal mixing and instrument mixing are two tabs with their own decks, controls and modules; under instrument mixing no voice treatment is ever applied, whatever the track sounds like.

**3.2.2** lets a vibrato grow without limits, lets a point move alone, and writes MIDI files with every note as drawn. **3.2.1** draws notes as tubes that grow in when added and fold away when deleted, and shows the rack and the list of instruments as boxes of one size, grouped by maker.

**3.2.0 changes Auto Compose** after the owner's first try in the DAW: selected notes and parts are dragged out of the window as MIDI (always one track on one channel; the MIDI chip is gone); a glide into the next note is played as one note (legato); the list of instruments shows instruments only, as cards, and a layer's bend range follows the clip; a Listen tool; a vibrato whose depth is pulled at either end and whose speed is drawn over time; the chord panel is a palette (a press plays, a drag places; the chord line shows the chords the roll holds); a stretch of the ruler that repeats; the same part in further places; up to four controllers at once; a signature that changes at a bar line. The progression buttons of the chord panel were removed. Details: `CHANGELOG.md`.

**3.1.0 added to Auto Compose** what the check of 3.0.0 against the owner's brief found missing: pause and a start marker in the ruler; a bend heard while it is pulled; the parts as blocks in time (moved, repeated, cut, joined); time signatures; eight stereo outputs, an instrument of the rack sent to one; an instrument listened to for whether it bends its notes one by one (`Source/Core/MpeProbe.h`); what loading an instrument took in memory; chords of a progression that keep their inversion and voicing, and a chord heard before it is added; scales and chords of the user's own; a drawn LFO shape, a lane for one more controller, swing, small differences from note to note; settings for the size of the page and for its keys. See `CHANGELOG.md` and `docs/IMPLEMENTATION.md` ("Auto Compose 3.1.0").

**From 3.0.0 Auto Compose is an instrument** (VST3 category Instrument, from 3.1.0 eight stereo outputs of which the first is on, no input). It sounds through its instrument rack (`Source/Bend/InstrumentRack.*`): its own piano (`Source/Core/Piano.h`, an additive model) and up to seven VST3 instruments of the user's loaded inside the plugin, each with level, side, mute, solo, keys, velocities, transposition and one of three ways of bending (pitch wheel, MPE, one copy per note; `Source/Core/Rack.h`). Its notes live in parts; the chord panel has a chord wheel that also says which chords a few notes can become; the clip, a part or the selected notes are dragged into the host as MIDI. Auto Mixer can stand on a group bus or on the bus of the whole song (rules 18). What follows describes the editor as it was built in 2.6.0, which 3.0.0 keeps except where the changelog says otherwise: the Output popover is now "MIDI out", the built-in tone is the rack's piano, the right-click menu is behind the last button under a selected note (a right-click deletes), and the slots of the chord panel are the chord line over the roll.

**Auto Compose** (called Note Bend until 2.4.0) was until 2.6.0 an effect with MIDI output: a piano roll in which a note is a ribbon that follows its pitch, and everything about a note is done on the note (there is no inspector). The simplest way to bend: select a note and press one of the five buttons under it (slide in, bend, slide out, vibrato, straight), or take the Bend tool (P) and drag the note up or down where it should bend. For finer work: double-click a note for a pitch point and drag it; drag the two ends; Alt + drag a stretch of line to curve it, Alt + click a point for Bezier handles. Select a note and pull the rail above it upwards for an LFO (vibrato), then set its depth, number of cycles, shape, run and depth points on the note. Six tools (pencil, point, select, cut, brush, stamp), eight note tools beside the roll (ramp, LFO, strum, join, chop, detune, arp, quantize) and four expression lanes under it (velocity, pressure, slide, pan). The **Chords** panel builds a progression of any length one chord at a time: pick a chord and it suggests what could come next (as triads or sevenths), offers chords borrowed from outside the key, takes any chord at all (22 kinds on any root), or writes the rest. A chord can have a length of its own. Progressions are saved by name and are there in every project; chord notes changed by hand in the roll are recognised as the chord they now make, and notes drawn by hand can be read as a progression. It plays in time with the host and sends notes, pitch bend, pressure, slide (CC 74) and pan (CC 10) to an instrument. By default it uses one channel and the pitch wheel, which works with any instrument, and sets the bend range by itself (the smallest of ±2, ±12, ±24, ±48 that holds the bends, sent to the instrument when playback starts); MPE, one channel per note, is the other choice for instruments that support it. To put the clip on a track, drag the **MIDI** chip from the toolbar onto it (a click saves the file instead); or, in Fender Studio Pro / Studio One, let the instrument track take Auto Compose as its input. The editing model follows MIDISketch (eliotonic.com); what of it is and is not here is listed in `status.md`. Not yet tried in a host.

The user provides audio. The plugins do the engineering. Auto Mixer measures a track while the song plays, decides which processing it needs, applies it, verifies the processed audio against the source and keeps the result stable. Auto Mixer instances playing in the same project find each other and balance the whole song. Auto Master does the same for the final stereo mix, deriving its own loudness goal from the material. Everything runs locally with deterministic signal processing: no AI models.

Since 0.4.0 the automatic result can be steered. Every control starts neutral, so the plugins still work with a single action; moving a control applies a bounded, explained transformation of the automatic plan, and the Advanced and Expert levels expose each processing module with bypass, lock and manual values. Verification results and remaining work are in [docs/VALIDATION.md](docs/VALIDATION.md) and [docs/IMPLEMENTATION.md](docs/IMPLEMENTATION.md). Versions for every change are in [CHANGELOG.md](CHANGELOG.md).

## What the user does

| Goal | Steps |
|---|---|
| Mix a track | Insert **Auto Mixer**, play the song. |
| Mix the whole song | Insert Auto Mixer on each track, play the song. For the final mix, one more on the mix bus set to **The whole song**; on a group bus, **A group**. |
| Master | Insert **Auto Master** last on the mix bus, play the complete song. |
| Steer the result | Turn a knob, pick a style or delivery profile, load a reference, or open Advanced / Expert. |

## The three levels

| Level | Auto Mixer | Auto Master |
|---|---|---|
| **Simple** | Auto mix, Intensity, Focus, Punch, Warmth, Width, Air, A/B, Undo, snapshots A/B/C | Auto master, Style, Delivery profile (Custom reveals loudness and ceiling), Intensity, Loud, Low, Mid, High, Dynamics, Width, A/B, Undo, snapshots |
| **Advanced** | + Room, Delay, Input/Output trim, DC filter, Track role, Reference recording, Reset, module rack | + Air, Presence, Body, Calm, Thick, Mid frequency, Input/Output trim, Low/Mid/High band amounts, Mono bass, True-peak limiting, Soft clip, Limiter, DC filter, Loudness-matched compare, Reference recording, Reset, module rack |
| **Expert** | + every processing value, measurements, decision log, processing order, performance, loudness history | same |

Advanced and Expert add one button under the Auto action that opens the workspace: Controls | Modules navigation, a strip of cards (five centred at a time; arrows page through the rest; module cards carry a round on/off switch and their state) and one controller box for the picked card. Modules with a graph split the box: the graph on the left (equaliser with eight draggable nodes, dynamic EQ with live reduction, multiband with draggable crossovers and per-band reduction, compressor and glue transfer curves with threshold and ratio handles, limiter and stereo displays) and every value of the module as centred knob rows on the right; the head holds the module switch, Lock, Module to automatic and the live reduction meter, and the foot lists the decisions behind the module. The main page (2.3.0) has three rows. Header: product, state, level, snapshots, result page, undo, compare. Stage: on the left the input and output spectra with the real EQ response and a hover readout (editable in place in Advanced and Expert) over the metering strip (integrated, short-term, true peak, range or crest, correlation, L/R output with peak hold); on the right the automatic card with the state in one line, the listening mode, the Auto action, on a track the modules at work (a chip lights while its module acts; its reasons are on hover) and three facts: seconds analysed, confidence, and how many tracks are balanced together. Below: the macro deck. Nothing on the page changes size or place while audio plays, and no card can lie over another at any window size. The reasons behind every decision are on the result page and in each module of the workspace; the main page carries no list of findings and no list of tracks. Modules that exist in only one product (room and tempo delay on tracks, limiter and glue on the master) appear only there. The module list in processing order: repair, hum removal, gain, equaliser, dynamic EQ, expander, level rider, transient shaper, compressor, multiband, glue, saturation, de-esser, room, tempo delay, stereo, output, limiter.

## What the controls do

| Control | Effect on the automatic plan |
|---|---|
| Intensity 0–2× | Scales every corrective amount; the level decision is untouched |
| Focus / Presence, Body, Air, Low, Mid, High | Bounded bells and shelves added to the plan's tonal corrections |
| Punch | Transient attack gain and compressor attack time |
| Warmth / Thick | Low shelf and harmonic saturation (unity small-signal gain) |
| Width | Image × 0.5–1.5 (verification still reverts width that breaks mono compatibility) |
| Room / Delay | Ducked ambience and an eighth-note delay at the measured tempo |
| Loud, Dynamics, band amounts, Calm | Limiter drive, compression and glue amount, per-band multiband amounts, dynamic control of the measured harshest band |
| Track role | Replaces the inferred role hypothesis (vocal, drums, bass, …); the measurements still set every amount; re-decides instantly from the stored analysis |
| Style | Transparent, Balanced, Warm, Punchy, Wide, Dynamic, Loud: constrained target changes, each explained in the findings |
| Delivery profile | Typical loudness and ceiling for streaming, video, Apple Music, club, radio, dynamic acoustic, classical, film/broadcast, short-form, or custom targets; always subject to the 8 dB increase limit and the limiter budget, with the achieved loudness reported |
| Reference recording | Long-term measurement of a legally obtained file; tonal regions matched at 60 % of the difference and at most 3 dB each, loudness goal follows within the limits, width guidance; the waveform is never copied |
| Loudness-matched compare | The A/B original is gain-matched to the processed loudness so level does not bias the comparison |
| Snapshots A / B / C | Three control sets to audition variants |
| Reset to automatic | Clears controls and manual values |

Every control is also a host-automatable parameter with a neutral default (13 on the mixer, 29 on the master, including Bypass).

## What happens inside

1. **Listen.** When audio with signal arrives, analysis starts by itself. Loudness (BS.1770 gated) and loudness range, true peak, crest factor, 24-band long-term spectrum, persistent narrow resonances with harmonic-series protection, level histogram, transient density and post-onset decay, noise floor, clicks, flat-topped peaks, mains hum, plosive-like bursts, tempo by onset autocorrelation, full-band and low-band correlation, side/mid energy and the harshest band are measured over 20 active seconds.
2. **Decide.** `decideTrack` or `decideMaster` (rules 6) turns the measurements, plus the chosen role / style / profile / reference, into a versioned plan covering the whole rack. Every value is a documented rule applied to a measured quantity, and every reason string quotes those measurements.
3. **Steer.** `applyControls` transforms the plan with the control values, `applyManual` overlays held fields, and the effective settings are published to the audio thread as an immutable snapshot; continuous values glide over 50 ms.
4. **Verify.** For the next eight active seconds the processed output is measured next to the source. Gates on transient loss, brightness, low loss, correlation, dynamic collapse, noise floor, true peak and limiter gain reduction attenuate or revert the responsible stage.
5. **Hold.** Settings stay fixed. One refinement is allowed when 60 active seconds of full-song analysis disagree materially with the fast pass. Pressing **Auto** runs a fresh pass; **Undo** restores the previous plan and pauses automation until Auto is pressed. Held fields survive all of this.
6. **Coordinate (Auto Mixer).** Instances whose host transports agree form a session automatically. The instance with the smallest id coordinates: it infers the lead element, lifts it or lowers the accompaniment within bounds, eases masking around the lead, places mono-compatible material slightly by register and reserves bus headroom, then sends versioned commands. A session pass runs once per configuration; every member verifies its result.
7. **Master loudness.** Auto Master derives a goal between −18 and −9 LUFS from crest factor, level spread, spectral density and rhythmic strength (or takes the profile's or reference's figure), limits the loudness increase to 8 dB, caps the drive by a limiter budget tied to the transient character and reports the achieved value.

The automatic rules are unchanged from 0.3.0 (table in `docs/IMPLEMENTATION.md`), with one addition: harshness 6 dB or more above the neighbouring bands between 1.5 and 9 kHz is calmed dynamically by up to 4 dB.

## Build

The compiled interface is included. Node.js is needed only to change it. CMake downloads pinned JUCE 8.0.12 and checks its SHA-256; libebur128 is vendored.

### Windows (primary target)

Install Visual Studio 2022 (or its Build Tools) with **Desktop development with C++**, CMake, Ninja and the Microsoft WebView2 runtime. From any PowerShell (the script loads the compiler's environment itself):

```powershell
.\scripts\build-windows.ps1 -IntegrationTests   # Ninja, 4 jobs, into .\build; runs the test suites
.\installer\build-installer.ps1               # packs the three bundles into ..\AutoAudio_<version>.exe
```

Outputs:

```text
build/AutoMixer_artefacts/Release/VST3/Auto Mixer.vst3
build/AutoMaster_artefacts/Release/VST3/Auto Master.vst3
build/AutoCompose_artefacts/Release/VST3/Auto Compose.vst3
```

Run the installer (or copy the three whole `.vst3` directories to `C:\Program Files\Common Files\VST3`) and rescan. The script uses Ninja; `-Generator VisualStudio` uses MSBuild instead (it needs more memory), `-Jobs` sets the parallel jobs and `-BuildDir` the folder. Dependencies are cached in `build-deps/`: the WebView2 SDK, and the JUCE source when `build-deps/juce-src` exists (otherwise CMake downloads the pinned release), so `build/` can be deleted at any time. The CMake target of Auto Compose is `AutoCompose`; its plugin code (`AuNb`), bundle id and state tag keep the name Note Bend so that hosts and saved projects still recognise it. The 2.2.0 bundles load in Fender Studio Pro 8; see `docs/VALIDATION.md` for exactly what was executed for each release. Set `AUTOAUDIO_UI_LOG=<file>` before starting the host to log interface lifecycle events; if the web page cannot start, the editor falls back to native controls after 8 s (Auto, Undo, Bypass, Reference, status and the diagnostic summary; the knobs are host parameters and remain automatable from the DAW).

### macOS / Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target AutoMixer_VST3 AutoMaster_VST3 AutoCompose_VST3 auto_core_tests -j 4
ctest --test-dir build --output-on-failure
```

Linux needs the development packages listed in `.github/workflows/build.yml`. Use `-DAUTO_WEB_UI=OFF` for the native fallback editor.

### Portable engine tests only

```sh
cmake -S . -B build-core -DAUTO_BUILD_PLUGINS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core && ctest --test-dir build-core --output-on-failure
```

Processor integration tests: configure with `-DAUTO_INTEGRATION_TESTS=ON` and build `AutoMixerIntegrationTests`, `AutoMasterIntegrationTests` and `AutoComposeIntegrationTests`. `AutoMasterIntegrationTests --file-report file.wav` prints the complete-file master analysis as JSON (loudness goal, candidate renders, limiter reduction, reasons).

### Interface

```sh
cd UI && npm ci && npm run build && npm test
```

`UI/dist/index.html` (Auto Mixer and Auto Master) and `UI/dist/compose.html` (Auto Compose) are embedded into the plugins; each is one self-contained file. Opened directly in a browser they are interactive previews with illustrative data. The build is esbuild only (`UI/build.mjs`); there is no CSS framework.

The three pages share one design system in `UI/src/system`: `tokens.css` (colours, type, spacing, motion, the reset), `controls.css` (buttons, tabs, dropdown, switch, slider, number field, knob, chips, meters) and `components.jsx` (the React components and the three product marks). `UI/src/style.css` and `UI/src/compose/compose.css` only lay their page out. The installer carries the same values (`installer/Installer.cs`, class `Theme` and the XAML): change them together. The decisions behind the system are in `../DESIGN.md`.

## Operating boundaries

- Grouping uses the host transport position: instances playing within one second of each other in the same process form a session. Hosts that do not report a position, or sandbox each plugin in its own process, fall back to independent track operation. Audio never travels between instances; only measurements and bounded settings do.
- Auto Master receives the host's summed audio. It does not control Auto Mixer; double processing is avoided by measurement (dense, already-loud material receives only true-peak safety unless a style, profile or reference asks for more).
- A pass uses the audio actually played. Silent or unplayed passages, clipping already in the recording and missing information cannot be analysed or restored.
- Delivery profiles are typical figures for each destination, chosen by the user; platform normalisation practice changes and nothing here is a guarantee. The achieved loudness and limiter reduction are always reported.
- The limiter is 4× oversampled with a −1 dBTP default ceiling and a 0.15 dB internal reserve but has not been certified against the complete ITU/EBU true-peak suite. Switching true-peak detection off limits sample peaks only; switching the limiter off leaves the chain output unlimited.
- Analysis is suspended during offline rendering; the committed snapshot continues, so exports are deterministic.
- Undo holds one previous plan per instance and is persisted with the project, together with the controls, snapshots, manual values, reference measurement and analysis features.
- Both products report a 7 ms latency for the de-click/de-clip and mouth-click lookaheads (plus the limiter and oversampling on the master); hosts compensate it and the bypass comparison stays aligned.
- Stem separation, pitch or timing repair, convolution with external impulse responses, linear-phase EQ, section automation, album batching and codec audition are outside this build.

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for dependency notices.
