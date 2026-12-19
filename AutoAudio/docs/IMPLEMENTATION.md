# Implementation and architecture decisions — 2.4.0

Baseline: the supplied 90-page **Auto Mix & Master Plugin — Architecture (Ableton, Windows)** and the
master development prompt. The prompt's body (§10, §21, §26, §27, §37–§40) specifies a control
surface; its final *Critical requirement update* forbids one. 0.3.0 followed the update. 0.4.0
implements the surface at the user's request as a **steering layer over the autonomous engine**:
the audio decides everything by default, every control is neutral until moved, and each control is a
bounded, deterministic, explained transformation of the automatic plan. Review date: 10 November
2026. Versions: product 2.4.0, state schema 6, decision rules 17, DSP revision 17, session protocol 7,
UI bridge 6 (see `CHANGELOG.md`).

## Requirements matrix (prompt → implementation)

| Prompt requirement | Status | Where |
|---|---|---|
| Two independently installable VST3 products sharing C++ libraries | Done | `CMakeLists.txt`: `AutoMixer`, `AutoMaster`, shared `auto_core` |
| No AI models, classifiers, embeddings, cloud, downloads | Done | No such dependency exists; all rules in `Source/Core/Brain.h` |
| Listening begins automatically; commit when enough audio; stable snapshot | Done | `PluginProcessor::timerCallback` stage machine Idle → Listening → Applied → Stable |
| Two-stage analysis (fast / full) with coverage and confidence | Done | 20 s fast commit, one refinement at 60 s; `Plan::coverageSeconds`, `confidence` |
| Verify before/after; attenuate or roll back regressions | Done | `Brain.h::verify`, applied in `runVerification` after 8 processed seconds |
| Automatic loudness determination, never −14 for everything | Done | `Brain.h::loudnessGoal` (−18…−9 LUFS from crest, spread, density, tempo strength, +8 dB cap, limiter budget); a profile or reference replaces the figure within the same limits |
| §10 Track Mode: role Auto, one action, Intensity, A/B, summary | Done | `Controls::role`, `intensity`; Simple level |
| §11 rack with bypass, locking, manual controls, reasons | Done | `Fields.h` table; `module` / `lock` / `set` / `release` commands; module rack in Advanced |
| §13 compressor intelligence; §21 styles alter constrained targets | Done | `decideTrack` / `decideMaster`; `Style` switch in `decideMaster` and `loudnessGoal` |
| §26 delivery profiles incl. custom LUFS / true-peak / dynamics; technically correct metering regardless | Done | `deliveryRule` (typical figures, documented as constraints, never guarantees); meters independent of the profile |
| §27 reference mastering: conservative perceptual match, loudness-matched monitoring | Done (bounded) | `measureFile`, `matchReference` (60 % of region differences, ≤ 3 dB), `Controls::unity` loudness-matched A/B |
| §37 Simple / Advanced / Expert manipulating one state; switching never alters sound | Done | `uiMode` is display only; all levels send the same commands |
| §38 / §39 main screens: before/after spectrum, target spectrum, stereo/correlation, loudness history, gain-reduction meter, results summary, controls | Done | `App.jsx`: `targetSpectrum` (planned curve), correlation metric, `history`, `GainReduction`, metrics row, knobs |
| §40 variants (Clean / Warm / Punchy) and loudness-matched A/B | Done | Styles Transparent / Warm / Punchy; Unity |
| Whole-song coordination from measured features and versioned commands | Done | `Source/Session/Session.h`, `PluginProcessor::coordinate`, `Brain.h::balanceSession` |
| Avoid double processing when both products are used | Done | Dense-mix detection on tracks (headroom only); already-loud masters get limiter safety only unless steered |
| Real-time safety: no locks/allocations/UI on the audio thread | Done | Seqlock snapshot (`Published<T>`), SPSC ring, fixed buffers; allocation counter test |
| Offline rendering deterministic without a background worker | Done | Analysis suspended when `isNonRealtime()`; committed snapshot continues |
| Project save/reload; undo | Done | State schema 6; migration of schemas 1–5 |
| Explanations tied to actual calculations | Done | Every reason string is built from the measured values it depends on; control effects are named |
| Rack §11 modules | Done | `Dsp.h::Engine`; convolution reverb with external impulse responses is the one §11 item not built |
| Mastering chain §22 | Done | `decideMaster`, `Engine`, `PluginProcessor`; linear-phase EQ is not built |
| Constant-Q, YIN, chroma, key/raga inference, section segmentation | Not implemented | Decisions use spectral/dynamic/stereo measurements that do not depend on these labels |
| Album batching (§28), codec audition, installers, signing | Not implemented | Release qualification pending |

## Control architecture

```
measurements ──► decide(features, Context) ──► automatic Plan ──► applyControls(plan, Controls, features)
                 role · style · profile ·                                   │
                 custom targets · reference                                 ▼
                                                            applyManual(…, Manual) ──► effective Settings ──► seqlock ──► Engine
```

- **Context** (`Types.h`): host tempo, `Role`, `Style`, `Profile` with custom LUFS / ceiling, `Reference`.
  Changing a context value re-decides from the stored analysis features at once (`redecide`), as a
  new, undoable pass; no new listening is required. The features are persisted so this also works
  after reload.
- **Controls** (`Types.h::Controls`, host parameters): neutral by default. `applyControls` is pure and
  bounded by the field ranges; with neutral controls it returns its input unchanged (byte-for-byte test).
- **Manual** (`Fields.h`): a `Settings` image plus a 128-bit mask of held fields. A held field wins
  over the plan and the controls. *Lock module* copies the group's current effective values into the
  mask; *bypass module* holds the group at its bypassed values (switches off, other values neutral);
  *release* clears a bit. Automatic passes, verification, session commands and Undo never touch held
  fields (§K.11: "no silent parameter changes after explicit user locks").
- **Snapshots**: three `Controls` sets; switching writes the slot to the host parameters.
- **Unity**: the A/B original is multiplied by the measured processed-minus-input loudness
  difference, so the comparison is level-matched while the export stays untouched.
- **Field table** (`Fields.h`): id, group (= processing order), label, unit, range, getter, setter for
  every processing value. It drives state serialisation, the Advanced/Expert editors, locks and the
  interface's `fields` list, so a new processing value is added in one place.

## Product boundary

| Document / earlier alpha | 0.4.x | Reason |
|---|---|---|
| One VST3 with Agent and Master roles | Two VST3 products | Requested split |
| Named session groups typed by the user | Transport-aligned automatic grouping | Separate projects in one process stay apart because their transports differ |
| Separate "Whole Song" bus instance | Every Auto Mixer is a track instance; the smallest id coordinates | The host still sums the bus |
| Genre selector | Not provided | Rules work from measured characteristics (§9 genre-independent adaptation); styles and profiles cover direction and delivery without a genre label |
| 0.1.0's 41 parameters as the processing itself | Processing is a committed plan; the 13 / 29 parameters are neutral steering controls | The plan remains the audio's decision; controls are bounded transformations of it |
| Reference import | File chooser in the editor; measurement on the worker; bounded match | §27, with the waveform never copied |

## Data flow

```mermaid
flowchart TD
  H["DAW audio callback"] --> D["Fixed DSP chain (Engine + limiter)"]
  H --> Q["SPSC audio ring"]
  Q --> W["Analysis worker: meters, FFT, histograms, reference files"]
  W --> F["Feature snapshot (input / output / analysis / reference)"]
  F --> B["Rules 6: decideTrack / decideMaster (Context)"]
  B --> P["Versioned Plan"]
  P --> K["applyControls + applyManual → effective Settings"]
  X["Host parameters (Controls), manual fields, locks, snapshots"] --> K
  K --> S["Seqlock snapshot"]
  S --> D
  F --> V["verify(before, after)"]
  V --> P
  P --> R["Session registry (snapshots)"]
  R --> C["Coordinator: balanceSession → commands"]
  C --> P
  K --> U["Interface (bridge 5)"]
  F --> U
```

Audio never leaves the host callback except as compact measurements. Commands carry settings and
reasons, never samples.

## Threads and ownership

| Thread | Owns | Boundaries |
|---|---|---|
| Host audio thread | Engine filters/dynamics/limiter, delay lines, fixed work buffers, FIFO production, seqlock reads, gain-reduction and load counters | No mutex, allocation, I/O, UI or waiting in `processBlock` |
| Analysis worker (one per instance) | Three `Analysis` meters (input, output, current pass), complete-file jobs, reference measurements | Locks only the `Node` snapshot; never touches DSP state |
| Message thread | Stage machine, rules, controls, manual values, verification, session registry, commits (seqlock writes), interface snapshot, decision log | Worker results are copied out under the node mutex and acted on after releasing it |
| Host state callbacks | Serialise/restore plans, controls, snapshots, manual values, reference, features | Validated and clamped on restore |

## Interface hosting

The editor embeds the bundled page in a JUCE `WebBrowserComponent` (WebView2 on Windows) and lays it
out immediately after creation. The page reports `ready{bridge}` on load and forwards page errors as
`error` commands. If no ready signal arrives within 8 s, or a page error arrives first, the editor
builds the native fallback (Auto, Undo, Bypass, Reference, status, diagnostic summary) over the same
processor commands; the knobs remain available as host parameters. The editor also owns the file
chooser for reference recordings (`reference` command), since the page cannot open native dialogs.
Setting `AUTOAUDIO_UI_LOG` to a file path appends lifecycle events to it.

`Published<T>` is a sequence lock over a trivially copyable `Settings`: the writer never blocks, the
reader retries at most four times and otherwise keeps its previous copy.

## Interface design (0.5.0 – 0.8.0)

The page (`UI/src`) is split into a typed bridge (`bridge.js`: the `State`, `Control`, `Field` and
`Meter` shapes and the formatting helpers), the component library (`components.jsx`: rotary knob,
dropdown, toggle, segmented tabs, level and gain-reduction meters, history, readout), the graph
editors (`editors.jsx`) and the application (`App.jsx`). Design tokens live at the top of
`style.css`; the mixer and the master differ only in their accent colour.

Nothing is simulated in the plugin. The equaliser curve is the magnitude response of the same eight
RBJ biquads the engine runs (`biquadDb` mirrors `Dsp.h`), evaluated at the field values the plugin
reports. The dynamic EQ draws the static bell of each band and, inside it, the live reduction from
`Engine::adaptiveReduction`; the multiband bars read `Engine::bandReduction`; the compressor, glue,
expander, de-esser, rider and limiter meters read the engine's counters; the output meters read the
worker's per-batch peaks. The transfer curve uses the field values (threshold, ratio) with the
engine's soft knee. There is no goniometer because the page receives measurements, not samples.

The main page is a three-row grid (2.3.0): header, stage, macro deck. The stage is itself a grid of
two columns and two rows: the graph over the metering strip on the left, and on the right the
automatic card, which takes both rows as a subgrid so that its three facts stand level with the
strip. The stage row is `minmax(min-content, 1fr)`: it takes the height that is left and is never
smaller than what it holds, which is what keeps one card from lying over another (before 2.3.0 the
row had a fixed minimum smaller than the automatic card, and the metering strip covered the foot of
both cards in a short window). Every part that comes and goes has a place that is kept for it: the
progress bar, the two-line status text, the legend entries, the third line of each readout, the
reset button of the deck. Chips of the modules at work carry no figures, so they never change size.
While a pass is verified the plugin's meters start afresh; the page keeps the last measurement on
screen until the new one is valid. The title and the state pill treat a committed pass that is being
verified as settled and say "Checking the result" in the status line only. The findings list and the
track list of earlier versions are gone from the page: the reasons are on the result page, on each
chip (hover) and in each module of the workspace; the session is one figure.
The workspace is a modal over the page: Controls | Modules, a card strip (five cards centred, arrows
page the rest one card at a time, module cards carry the round on / off switch) and one controller
box for the picked card: modules with a graph split it into the graph on the left and every value
of the module as centred knob rows on the right; the head holds the module switch, state, live
reduction, Lock and reset; the foot lists the decisions that mention the module (0.10.0). Graphs measure their box with a `ResizeObserver` and fill it, so
the SVG is drawn at pixel size and nodes never stretch. The layout holds without clipping from
900×600 to 1600×1000; below 1000 px wide the workspace columns stack.

## Master and tracks linked, alignment, result page (2.2.0)

**MasterLink.** `session::MasterBlock` holds ten cuts, a transport position and two time stamps. On
Windows `MasterLink::block` maps memory named `Local\AutoAudio.MasterLink.6.<process id>`, which
both modules of one host open; elsewhere it falls back to a block inside the module. Both sides use
one steady clock. Auto Master's timer writes `masterRequest(plan.settings)`; `delegated()` halves
its own negative shelves and bells while `tracksPresent`. In `Engine` the asked cut joins the
unmasking dip of the same band, scaled by twice the track's share of the band and capped at 6 dB.

**Alignment.** `LowTap::relation` returns the nearest local peak that comes within a tenth of the
strongest correlation, and its position between the values from the three points around it. The
delay is a ring in the processor ahead of the tap, so a delayed track is seen as aligned.

**Breaths, hits, notes.** `Engine` follows the phrase level with a 3 s fall and three envelopes
(whole signal, above 1.5 kHz, 5 to 9.5 kHz). `Settings::hitAware` scales the transient shaper by the
share of the hit above 6 kHz. `Analysis` keeps `noteLevel` / `noteCount` per bin from 35 to 260 Hz.

**Encoded peak.** An eighth-order Butterworth low-pass at 16 kHz in `Analysis`; `codecPeak` is the
true peak plus the overshoot of the filtered sample peak over the unfiltered one.

**Result page.** `PluginProcessor::writeReport` builds one HTML page without scripts.

## The tracks judge each other (2.1.0)

**Parts.** `partFromName` reads the host's track name into a `Part`; `nameFits` checks it against
the measurements; `partFor` orders the evidence (user role, fitting name, traits). `partLevel`
holds each part's place relative to the lead and `partPriority` its rank on the live link.
`balanceSession` step 1b solves the levels: the anchor is the lead's level, or without a lead the
mean of every track's level minus its offset.

**Live link.** `session::LiveSlot` gained ten band powers and a priority; `LiveBus::view` sums the
bands of the co-playing tracks of higher priority. In `Engine` a bank of ten band-pass filters
measures the track ahead of its dynamics (these powers are what it publishes) and ten bells
(Q 1.4) carry the dips, recalculated every 64 samples and skipped while at rest.

**Song map.** `session::SongMap` is a table of 64 tracks by 900 cells of two seconds. The audio
thread of each track writes the mean power of its output into the cell at its transport position;
the message thread reads `SongMap::intensity` twice a second (level of the cell and its neighbours
against the median of the known cells, 6 dB to full scale) and hands it to `Engine::section`, which
glides over 1.5 s. The map is rebuilt while the song plays and is not saved with the project.

**Low-band taps.** `session::LowTap` holds about three seconds of each track's signal below 350 Hz
at 1400 values a second, indexed by the host's sample position so that all tracks agree on the
index. `LowTap::relation` returns the strongest correlation within eight values of lag. A track
compares itself only with tracks that claimed a slot before it, so two tracks never both turn.

**Room.** `Reverb` is an eight-line feedback delay network with a Hadamard matrix; `configure`
takes decay, pre-delay and the cut of the return. `Reverb::clear` empties it after it stood still.

**Limiter.** `PeakLimiter` averages its envelope over the look-ahead. Each averaged value already
protects the sample that is leaving the delay, so the mean does too.

**Saturation.** `Saturator` is the half-band pair; its 23 samples are part of `Engine::latency`.

## Tracks that react to each other (1.2.0)

`session::LiveBus` is a fixed table of 64 slots of atomics shared by the audio threads of the Auto
Mixer instances in one process. After its chain each instance publishes the envelope of its output
between 1 and 4 kHz, the envelope below 120 Hz, its 3 s power, `Settings::liveKind` (other, lead
voice, bass, drums) and its transport position; before its chain it reads the slots that are fresh
(400 ms), playing and within one second of its own transport, and hands the result to
`Engine::live`. Three stages use it: a dip around 2.5 kHz under a lead voice (`voiceDuckDb`), a dip
below 150 Hz under a drum hit (`kickDuckDb`), and a ±3 dB ride of the lead voice against the power
of the other tracks (`leadRideDb`). The rules set the kind and the depths from the track's own
traits; the stages are idle without a matching peer. One block of delay between instances is the
only timing error. The mouth-click remover (`MouthDeclick`) separates the range above 2 kHz with a
linear-phase FIR low-pass and its complement, looks 5 ms ahead and dips only bursts that end within
4 ms. Automatic-only settings are saved as optional plan properties.

## Rescue of a careless first mix (1.1.0)

Rules 10 add corrections that engage only on measured faults. `Features::balanceDb` (left minus
right power) drives a balance correction through the existing pan stage, which is a balance law
(only the louder side is turned down) and now runs on the master too. `Features::tailMs` (median
time for a phrase ending to fall from 10 to 25 dB below the phrase, 20 ms resolution) drives
`Settings::sustainDb`, a tail stage inside the transient shaper: while the fast envelope sits below
a 600 ms-release envelope the gain falls, fully at 10 dB of distance. A muffled voice is detected
by the 2–6 kHz region against its body. Gain ranges are ±24 dB on tracks and +20 dB on the master
(noise floor permitting); the master takes peaks up with soft clipping and band compression before
lowering the drive, and verification closes the loop on the measured loudness. `--degrade` and
`--features` in the mixer test program produce and score damaged stems. Equaliser faults inside one
instrument are outside what the rules can know and are not corrected on the stem.

## The voice (1.0.0)

Rules 9 level a voice-like lead with the rider (long-term reference, asymmetric: cuts in 20 ms,
lifts over 300 ms, lifts ≤ 2 + 4·strength dB, cuts ≤ 2 + 8·strength dB, never lifts silence) and a
ratio of at least 2.5:1 when its phrase spread exceeds 10 dB. The repair stage triggers from
−44 dBFS, repairs 8 samples before to 24 after a spike, and erases clicks in quiet gaps with a
raised-cosine dip; a new mouth-noise reducer after it dips the band above 4 kHz by 18 dB during
short bursts between words. Both are armed for every voice-like lead. Measured on the user's vocal
stem with `--vocal-scan` (see the validation record).

## Whole-song listening (0.9.0)

Analysis accumulates for the whole song. In *whole* mode the first decision waits for the song to
end (transport stop or 3 s of silence after at least 20 active seconds; 12 minutes at most) and uses
everything heard; in *quick* mode it is made after 20 active seconds. In both modes the committed
decision is refined after every further 60 active seconds and once more at the end of the song,
only when the new decision is materially different (`refinedSeconds` tracks the coverage of the
decision that plays; Undo sets it to never). Rules 8 were calibrated on the user's stems with the
evaluation harness described in the validation record.

## Module locks, bypasses and manual values (0.6.0)

Three states per module. A **manual** value is one field held by hand (`Manual.mask`); the module
reports `manual`. A **locked** module (explicit Lock, `lockMask`) holds every field at its current
value. A **bypassed** module (explicit switch, `offMask`) holds every field at its bypassed value.
A pressed Auto releases manual values and re-decides them, and keeps locked and bypassed modules;
a tweak on a bypassed module brings it back; releasing a field of a locked module drops the lock.
The masks persist as `lockGroups` / `offGroups` (space-separated group ids); older states derive
them once from the held values.

## Processing chain (DSP revision 9)

Revision 7 added the four EQ frequencies (`lowHz`, `presenceHz`, `highHz`, `airHz`) to `Settings`. Revision 8 adds the sidechain key on tracks: Auto Mixer declares an optional stereo input bus; the processor follows the key level (1.5 s decay) on the audio thread, feeds the engine the per-sample key peak, and the compressor's detector blends track and key by `scAmount` with its reduction capped by `scDepth`. `Features::sidechainDb` carries the level into the decision (rules 7). Revision 9 widens the repair (trigger −44 dBFS, span −8 … +24 samples, raised-cosine erase in quiet gaps), adds the mouth-noise reducer after it and makes the level rider long-term and asymmetric.

```
repair (de-click / de-clip, 2 ms lookahead) → mouth-click remover (6 ms) → hum notches → DC filter → gain → high-pass · low shelf ·
body bell · mid bell · presence bell · high shelf · air shelf · low-pass → four adaptive cuts
(resonances, masking relief, plosives, calm band on the measured harshest region) → expander →
level rider → transient shaper and tail reduction → compression (broadband; three bands with adaptive crossovers,
a low-band ratio and per-band amounts on the master or when justified) → master glue → saturation →
de-esser → [tracks] reverb + tempo delay, ducked by the dry signal → mid/side: width, low mono,
high-band width → balance / pan → output trim → soft clip (master, when enabled) / output protection
(tracks, always) → [processor, master] 4× oversampled true-peak limiter, or sample-peak limiter at the
base rate, or none → output trim (≤ 0 dB) → loudness-matched comparison gain on the A/B original
```

Repair stages come first so later gain and dynamics do not magnify damage; dynamics precede
saturation so drive stays bounded; imaging follows tonal processing so width decisions see the final
balance. Both products report the repair lookahead as latency; the bypass path is delayed by the same
amount so A/B stays sample-aligned.

## Decision rules 9 (summary; rules 6 plus the 0.8.0 sidechain rule, the 0.9.0 corrections and the 0.10.0 voice rules)

- **Traits** (`traits`, `traitsWithRole`): low-dominant, percussive, sustained, wide/centred, mono-unsafe, noisy/tonal, voice-like score, dense-mix likelihood; a declared role replaces the hypothesis fields only.
- **Track plan** (`decideTrack`): unchanged amounts from rules 5 (reference loudness by trait with a 6 dB peak-headroom cap, high-pass at 0.7 × lowest active band unless low-dominant, low-mid body bell at the measured peak band, treble shelf only beyond −3 / −24 dB brightness, ratio from crest excess, expansion when SNR < 35 dB, de-essing for voice-like excess, plosive cut, low-pass for noisy low sources, transient gain, low-band stabilisation, saturation for dark clean sources, ducked room and eighth-note delay for dry sparse material), plus the calm band and the DC filter when a DC offset is measured, plus reference matching.
- **Master plan** (`decideMaster`): loudness goal as above (or profile / reference figure, style ±2 LU), drive capped by the limiter budget, slope and low-end corrections, three-band ratio up to the profile's cap (1.8:1 by default), glue, saturation, soft clipping, high-band width, calm band, reference matching, then the style's constrained modifications (Transparent, Warm, Punchy, Wide, Dynamic, Loud).
- **Delivery profiles** (`deliveryRule`): Streaming −14 / −1, Video −14 / −1, Apple Music −16 / −1, Club −8 / −0.3, Radio −11 / −1, Dynamic acoustic −18 / −2 (ratio ≤ 1.2), Classical −23 / −3 (no compression), Film / broadcast −24 / −2 (ratio ≤ 1.3), Short-form −14 / −1, Custom. Typical figures the user chose; the 8 dB increase limit and the limiter budget still apply.
- **Reference** (`matchReference`): region means (low, low-mid, presence, high, air) of the level-normalised spectra; 60 % of each difference, at most 3 dB, mapped to the low shelf, body bell (350 Hz), presence bell, high shelf and air shelf; width guidance when the reference is clearly wider (and the source is mono-compatible) or narrower.
- **Control layer** (`applyControls`): see `CHANGELOG.md` for the mapping table; all results clamped to the field ranges.
- **Session** (`balanceSession`) and **verification** (`verify`): unchanged from rules 5.

Rules are inspectable, deterministic and covered by `Tests/CoreTests.cpp`. They are engineering
heuristics calibrated on synthetic fixtures, then on the user's stems (rules 8 and 9) with the
measurement harness; the listening evaluation in `docs/VALIDATION.md` is still the user's.

## State schema 6

```xml
<AutoAudio schema="6" product="2.2.0" bypass="0" hold="0" analysisVersion="2" trackName="…" uiMode="simple" slot="0">
  <plan …every field id from Fields.h… version rules coverage confidence committed verified fromSession limited reasons/>
  <analysis …/>          <!-- this instance's own analysis result, the base for session balance -->
  <previous …/>          <!-- optional: the plan Undo restores -->
  <controls intensity inputDb outputDb width air focus punch warmth reverb delay role style profile
            targetLufs ceilingDb loud low mid high midHz presence body calm dynamics lowComp midComp highComp
            thick monoBass truePeak dcFilter unity softClipOn limiter/>
  <slot0 …/> <slot1 …/> <slot2 …/>   <!-- snapshots A / B / C -->
  <manual gainDb="3" …/>             <!-- held fields only -->
  <reference name lufs lra crest correlation sideRatio spectrum/>   <!-- optional -->
  <features valid seconds activeSeconds lufs peak truePeak … spectrum resonanceHz resonanceDb/>
</AutoAudio>
```

Schemas 1–3 (0.1.0 parameter lists) are read into a committed plan with a migration reason. Schemas
4–5 (0.2.0 / 0.3.0) load with the revision-6 fields at their neutral defaults, three dynamic bands
from their comma lists, and neutral controls.

## Not implemented (honest gaps against the prompt)

Convolution reverb with external impulse responses, linear-phase EQ, constant-Q / YIN / chroma / key
inference, section segmentation and section automation, manual track priorities beyond the inferred
lead, shared-memory transport for sandboxed hosts, album batching, codec audition, installers and
signing, blind listening evaluation. The code never claims these; the interface never shows them.

## UI research used

The surface follows the pattern current mastering and mixing tools converge on: a few musically named
macro knobs (loudness drive, tone, width, calm/harshness control, thickness, dynamics, per-band
amounts, true-peak and mono-bass switches, loudness-matched comparison, A/B/C snapshots) over a
transparent rack with per-module bypass and lock, plus a reference import — as seen in Musik Hack
Master Plan 2 (Loud, Low/Mid/High, Calm, Wide, Thick, Unity, TP, snapshots), iZotope Ozone's
assistant with target and reference, and sonible's smart series. Only the interaction pattern was
studied; no visual design, source, asset, logo or proprietary control was copied. Layout, typography,
colours, copy and the control mappings are original, and every mapping is a documented bounded rule.

## One instance per track, and what it costs (2.3.0)

**Why not one Auto Mixer for all instruments.** An insert effect hears the channel it sits on and
nothing else. One instance for the whole song would have to be fed every track through sends or
multi-channel routing set up by the user, could not sit before each track's fader, and would turn
the host's mixer into a second mixer inside the plugin. So the design stays one instance per track.
What the user asked for with "one for all" is delivered differently: the instances find each other
by the host's transport and agree on levels without any routing, the user never has to look at more
than the track in front of them (the page shows the session as one figure), and an instance costs
little enough that many of them do not weigh on the host.

**Two on one channel.** At the end of every block an instance leaves the first sample it put out
and the song position of the block in its `LiveSlot`. An instance whose input block begins with
exactly that sample at that position, on a channel of the same name, is fed by it. After 150 such
blocks in a row it stands by: it does not listen, takes no part in the session, in polarity and
alignment checks, in the song map or in the live levels, keeps the settings it had (so the sound of
an existing project is not changed behind the user's back) and says so; the first instance says
that it is followed. 50 blocks that differ end it. The comparison is bit-exact, so it cannot be
fooled by tracks that merely sound alike; a bus fed by a single track is excluded by the name.
Before 2.3.0 two instances on one channel were balanced against each other as if they were two
tracks, the second one re-analysed whatever the first one changed, and the first one was delayed to
"align" with its own copy.

**What an instance does while nothing changes** (track settled, window closed):

| Where | Before 2.3.0 | 2.3.0 |
|---|---|---|
| Audio thread | Engine, one FIFO publication per sample | Engine, one FIFO publication per block, two stores for the block signature |
| Analysis worker | Three full analyses (input meter, output meter, long listen), each with the 16 kHz encoder-cut filters; all measurements turned into figures after every 512 samples; woken 100 times a second | The long listen only (the two meters run while the window is open, a pass is verified or the loudness-matched comparison is on); no encoder-cut filters on tracks; figures ten times a second; woken 50 times a second |
| Interface thread, 20 times a second | Full session snapshot (measurements, plan, reasons) built and stored; the whole group copied to see whether anything changed | Five values written in place; the group read in place (`Registry::beat`, `Registry::summary`) |
| Interface thread, every 2 s while playing | Polarity against every earlier track and alignment against every other track, a 69-lag correlation over 4096 values each | One correlation per pair for both; a screen over every eighth value ends unrelated pairs early; pairs unrelated three times running are looked at every 16 s |
| Interface thread, twice a second | Song map: 64 rows of 900 cells summed, per instance | Rows in use only; worked out once per half second for the whole process |
| Window open | Full state (77 fields, every control, reasons, log) built and sent 15 times a second | Full state when something changed and 4 times a second; in between a small live state with the meters. Nothing is built while the window is not on screen |

**A calmer session.** A session is balanced again whenever one of its tracks changes. Before 2.3.0
every track then committed the answer as a new pass, emptied its meters and verified for eight
seconds, also when the answer was what it already played, and a track whose analysis was refined
first fell back to its own level until the session answered. Now an answer within a tenth of a dB
of the last one (every value within a five-hundredth of its range) is not applied again; an answer
equal to what plays is only noted; a refined analysis is handed to the session and the balance
keeps playing until the answer arrives (30 s at most); and what the session last asked is saved
with the project, so opening a project does not start a pass on every track.

## Vocal and instrument mixing (2.4.0)

`MixKind` (Types.h) is `Unset`, `Vocal` or `Instrument` and travels in the `Context` the rules
receive and in the session snapshot. `roleFor` and `traitsFor` (Brain.h) put it above both the role
and the inference: vocal mixing is the role Vocal; instrument mixing drops a role of Vocal and caps
the voice-likeness at 0.4, under every threshold a voice treatment uses. `partFor`, `leadScore`,
`describe` and `adapt` take the kind, so the session, the description and the shared repair rules
agree with the decision. With `Unset` every function returns what it returned before 2.4.0 (a core
test compares the plans bit for bit).

The processor keeps the kind in `context.kind`, saves it as `mixKind` and takes it from the `kind`
command. A plan made without a choice (an older project, or an instance whose window was never
opened) is shown on the tab of what it treated the track as (`mixKind` in the state, with
`mixKindChosen` false) but the kind stays `Unset` in the engine: setting it on load made the session
re-balance every reopened project, which the reopened-project test caught.

## Auto Compose (2.5.0; added as Note Bend in 2.4.0)

`Source/Core/Bend.h` holds the whole model and has no host in it: `Note` (start, length, pitch,
velocity, pitch-line points, pressure points, vibrato), `Clip`, the curve functions and `Player`.
A point belongs to the segment that ends at it and carries that segment's shape: `bow` (arrive late
or early) and `smooth` (ease in and out). The pitch line starts on the note unless a point sits at
0 beats, and holds its last value. `Player::render` turns a stretch of beats into messages through a
sink: note off for what ends, bend and pressure for what sounds (every `control` samples, only when
the 14-bit value changed), then note on for what starts, each preceded by the bend it starts with.
One channel: the note that started last sets the channel's bend. MPE: fifteen member channels, the
slot free the longest is taken, the oldest note gives way to a sixteenth. A looping clip reads the
beats modulo its length and ends every note at the seam. A jump in the beats or a stop ends every
note and centres every bend. `orphan()` detaches sounding notes from a clip that was replaced.

`BendProcessor` keeps the clip as the JSON text the page sends (`clip` command), parses it on the
message thread and hands the audio thread a `Clip` through one atomic pointer; the clip in use is
put aside in a ring of 32 for the timer to delete, so nothing is freed on the audio thread. The same
`Player` writes the MIDI file at 960 ticks a quarter note. The page (`UI/src/bend`) mirrors the
curve functions in `model.js` so that what is drawn is what is sent; it owns editing and undo.

The page follows one rule: the note is the line. The ribbon is the hit target for moving; the two
ends and the points are handles; an end that is pulled gets a point of its own and `tidy` drops an
end point that says nothing when the gesture ends. A press counts as the second half of a
double-click only when the first half neither created nor moved anything.

## Auto Compose as an instrument (3.0.0)

Until 2.6.0 Auto Compose was an effect that passed audio through and sent MIDI. From 3.0.0 it is an
instrument: `IS_SYNTH TRUE`, VST3 category `Instrument`, one stereo output, no input
(`BendProcessor::isBusesLayoutSupported`). The plugin code, the bundle id and the state tag are
unchanged.

**One clip, two players.** The clip is still one JSON document that the page edits and sends whole.
`BendProcessor::parse` turns it into a `bend::Clip` for the audio thread and now also lays out the
parts: a part that is muted (or not on solo while another is) is left out, a part that repeats is
written out to the end of the clip, and every note carries the instruments its part is routed to
(`Note::route`, one bit per layer; 0 = all). Two `bend::Player`s read the same clip in the same
block. The first sends the host what the clip says (one channel and the pitch wheel, or MPE), as
before. The second always plays "as" MPE at 48 semitones (`Player::playAs`), whatever the clip
says: that single form is what the rack hears. A player tells its sink which note a channel is
about to play (`sink.source`, called only when the sink has it), which is how routing reaches the rack.

**The rack** (`Source/Bend/InstrumentRack.*`). A layer is the piano or one VST3 instrument in one
or more copies. `Source/Core/Rack.h` holds the part that knows no host: a `Feed` per layer turns
the one-channel-per-note stream into what the instrument takes.

| Way of bending | What the feed sends |
|---|---|
| MPE | The stream as it is, after the zone (fifteen member channels) and a bend range of 48 on each |
| Wheel | Everything on one channel. Bend, pressure, slide and pan of the note that started last; when it ends, those of the note that is left. The range is told to the instrument (RPN 0) |
| Copies | One note to a copy, each on its first channel with its own bend. The copy that has been free longest takes the next note; with none free, the note that started first gives way |

A feed also keeps to the layer's keys and velocities, transposes (a note ends as the key it was
played as, whatever the transposition is by then) and lets through only notes routed to its layer.
What is played into the plugin from outside (the host's MIDI, a key of the page, an auditioned
chord) goes through `Feed::live` to the first copy.

**Threads.** The message thread owns the layers: it opens files, makes and destroys instruments,
shows their windows and saves them. The audio thread gets the list of layers as one immutable
object (`InstrumentRack::Live`) through an atomic pointer and hands the list it had back the same
way; a timer on the message thread deletes it. Nothing is locked or allocated in `processBlock`.
A layer whose set of instruments changes (it finished loading, it needs more copies) is a new
object that takes the old one's place; the old one plays until then. Settings of a layer are
atomics read once per block; a change of level or side is spread over the block.

**Loading.** `addPlugin` shows the layer as loading at once, then (60 ms later, so the page can show
it) asks the VST3 format for the instruments in the file and creates the instance asynchronously,
one copy after another, each started with the state of the first. A job that finishes after its
layer was removed or replaced is dropped. An effect, or a file that is not a plugin, leaves the
layer as failed with a sentence; an instrument that is not on the computer leaves it as missing
with its saved state kept.

**The piano** (`Source/Core/Piano.h`) is additive: up to twelve partials per note at
`k·f0·√(1 + B·k²)`, with `B` from 6·10⁻⁵ in the bass to about 0.02 at the top; starting levels
`k^-slope` shaped by a strike an eighth of the way along the string, the slope steeper for soft
notes and high keys; each partial with its own decay (the fundamental rings 14 s at C2 and under a
second at the top, the upper partials shorter); a louder first moment that dies away fast; from
G♯2 up a second string 0.55 to 0.9 cents away for the first three partials; a low-passed noise
burst for the hammer; a damper on release except from F♯6 up. A voice has its own pitch ratio
(glided over 2 ms), so the piano follows every pitch line. Events are placed at their sample.

**Sound and time.** Each instrument is run with its own buffer and MIDI, summed with the layer's
level and side, then the plugin's volume (a host parameter). A copy that has been silent for three
seconds and is sent nothing is not run. The instruments get a play head of the plugin's own that
reports the transport that is running (the host's, or the clip's own), and are told when the host
renders offline. An instrument's latency is not compensated.

**State.** `<NoteBend schema="2" clip="…" volume="…"><Rack><Layer …><PLUGIN …/></Layer></Rack></NoteBend>`:
per layer its settings, the plugin description and the instrument's state (base64). Instruments are
asked for their state on the message thread; a host that saves from another thread gets the rack as
the timer last saved it (about a second after the last change). A state of schema 1 has no rack:
the piano alone.

**The page.** `Compose.jsx` keeps the roll and adds the active part, the rack's state as the plugin
reports it (levels go to the rack's meters without redrawing the roll), and the chord panel's
place. `parts.jsx`: the strip of parts and the chord line. `rack.jsx`: the rack and the list of
instruments. `wheel.jsx`: the chord wheel and its panel. `model.js` gained the parts, eleven kinds
of chord, `candidates` (every root and kind whose notes include the given ones, ranked by notes
still needed, the key, the bass note, plainness), `explore` (the chords of the key, of the key of
the same name and the fifths of the chords of the key, weighed by the usual step, by how little
the voices move, or by distance from the key), `compose` (a phrase by rule) and `voice`
(inversion, close / open / spread, octave, bass).

| Bridge (Auto Compose) | |
|---|---|
| State, about 30 times a second | as before, plus `instrument`, `rack` (every layer: id, kind, name, maker, status, error, mute, solo, gain, pan, lo, hi, vlo, vhi, transpose, bend, range, copies, running, peakL, peakR, load, open), `volume`, `peak`, and `plugins` once after it was asked for |
| Commands | as before, plus `{type:'rack', op:'piano' \| 'add' \| 'remove' \| 'set' \| 'edit', id, path, key, value}`, `{type:'plugins', rescan}`, `{type:'volume', value}`; `export` and `dragMidi` take `part` or `ids` |

## Auto Compose 3.1.0: what was added, and where

**Transport** (`BendProcessor::processBlock`). Three atomics beside `internalPlay`: `paused`,
`startBeat` (the start marker) and `seekTo` (a place to go to, -1 for none). Stopped, the clip's own
position is the start marker; playing, a pending `seekTo` is taken once; paused, the position is
kept and `playing` is false, so both players end their notes as for any stop and go on from the
kept position afterwards (a note that was sounding is not struck again: only notes that start are
started). The page shows the kept position (`beat`) with `paused`.

**A bend heard while it is pulled.** The page sends the pitch and the offset in semitones; the
audio thread sounds the note on the last channel of the stream the rack hears (channel 16, the
fifteenth note slot), which the clip's player cannot be using because the note is only sounded
while the clip does not play, and as note and pitch wheel on the channel previews use for the host.
The wheel goes back 0.35 s after the note is let go (so the release is not bent back), or at once
when the clip starts. A note the page never lets go ends after eight seconds.

**A wheel that is not left bent** (`rack::Feed::midi`). A layer on its pitch wheel only followed
the bend of the note that leads. With no note sounding, a bend, pressure, slide or pan message of
the clip now reaches the instrument, so the player's "everything back to rest" at a stop arrives.

**Time signature.** `Settings::sigNum`, `sigDen`, `bar` (beats to a bar: `num * 4 / den`) are read
from the clip's `sig`. The metronome ticks every `4 / den` beats and marks every `num`-th; `Head`
(what the loaded instruments are told) reports the signature; the MIDI file writes it; chosen notes
are written from the bar they are in as the signature counts; a MIDI file's first signature becomes
the clip's. The page counts bars the same way (`barOf`, `unitOf`, `fmtBeat` in `model.js`).

**A controller lane, a drawn LFO** (`Core/Bend.h`). `Note::cc` is one more line (0..1), sent as
`Clip::ccNumber`. A note that draws it starts on its line before the note; one that does not puts
the controller back to rest (`Player::restOf`: full up for volume and expression, the middle for
balance and pan, zero otherwise) when an earlier note left it elsewhere; a stop does the same. The
rack's feeds pass it like slide (`Spec::extra`). `Vibrato::shape` 4 reads `Vibrato::wave`: one
cycle as evenly spaced values joined by straight lines, the last back to the first.

**Parts as blocks.** A part's repeat is the `rep` beats from `at`, up to `end` (0: the end of the
clip); `BendProcessor::parse` writes the repeats out as before and shortens one that would run past
`end`. The page's block of a part is computed, not stored (`partSpan`): from the bar of its first
note to the bar its last note ends in. Moving a block shifts its notes (`movePart`); cutting one
moves the notes from the cut on into a new part (`splitPart`, repeats written out first); joining
moves the notes of one part into another (`joinParts`); the right edge sets `rep`, `at`, `end`
(`loopPart`).

**Separate outputs.** The processor declares eight stereo output buses, the further seven disabled
by default. Each block, `processBlock` finds where each enabled bus starts in the buffer and hands
that to `InstrumentRack::render`; a layer whose bus is not enabled is added to the main one. The
volume parameter applies to every bus; the metronome and the output meter are of the main one.

**Listening for MPE** (`Core/MpeProbe.h`, `InstrumentRack::listen`). The VST3 hosting classes of
JUCE cannot ask an instrument whether it has MPE on, so the question is put to its output. In a
buffer nobody hears: an MPE zone and a 48-semitone range on two note channels; then A3 on the first
of them, and its sound is kept as a picture (61 levels a semitone apart, from 110 Hz up, each one
bin of a Fourier transform over 0.3 s); then A3 on both, the second bent up by what is sixteen
semitones at a range of 48. What sounds then is fitted, by least squares, as so much of the picture
where it was and so much of it raised: by sixteen semitones (the instrument bends note by note and
keeps to the range: "yes"), or by eight, four or thirty-two (it bends note by note but keeps a
range of 24, 12 or 96: "range", with the number), or neither (one wheel for all: "no"). A first
version looked for 220 Hz and 330 Hz only and gave no answer for Nexus, Sonic Atlas and Massive XL,
whose first sounds are not a plain tone on A3; the picture does not care which sound it is, as long
as it has a pitch. A sound whose picture looks the same when raised (noise, drums) gives "unknown";
so does silence, unless the instrument plays the note on its first channel, which means it has no
MPE on ("first"). Afterwards the notes are ended, the wheels centred, the zone taken back, what
still rings is let die away unheard, and the layer's feed is told to configure the instrument
again. It runs once when an instrument is added (not when
a project is restored: the answer is saved with the layer) and on request; on request the
instrument is in use, so the message thread holds the instrument's callback lock for the second it
takes and the audio thread, which now only tries that lock, passes the instrument by.

**Memory.** `ProcessMemory.cpp` asks Windows what the process holds for itself. Loading jobs are
queued (`InstrumentRack::pump`), one at a time; the figure of a layer is what the process held after
its job less what it held before, taken again four seconds later when no other job ran in between
(a sampler goes on loading). It is a figure of the whole process, so what the host does in those
seconds is in it: the page says "about".

**The page's settings** live in `settings.json` beside the saved progressions and the list of
instruments, written whole by `{type:'settings', json}` and sent with the clip. The page scales
itself with CSS zoom; see DESIGN.md for what that asks of pointer positions and breakpoints.

## Auto Compose 3.2.0: what was added, and where

| Thing | Where | How |
|---|---|---|
| Legato | `Core/Bend.h` `joinGlides`, `neededRange`; `BendProcessor::parse`; page `model.js` `legatoChains`, `glidesInto` | After the clip is flattened, notes of one part and route are joined when B starts where A ends, at the pitch A has reached, with the pitch moving at the junction. The joined note takes B's lines shifted by A's length. `Clip::needed` is the range the widest chain needs. The page computes the same chains for the ties and for the range it shows |
| One track, one channel | `BendProcessor::exportMidi` | Always rendered offline as `Mode::Single` on the clip's channel with `max(range, needed)`; the reason is in the changelog |
| Notes dragged out | page `Compose.jsx` `dragOut`, `outside`; `parts.jsx`; `BendEditor.cpp` `dragMidi` | A move drag that leaves the window is cancelled in the page and becomes `{type:'dragMidi', ids}`; the editor writes the file and starts the system's drag of a file |
| Listen | page `listenNow`; `BendProcessor` `listen` command | Up to eight (pitch, offset) pairs, packed into atomics; played on channels 15 downward through the rack and for the host, each with its own bend |
| The stretch that repeats | `BendProcessor::processBlock` (`loop`), page ruler | A block that reaches the end of the stretch is rendered in two pieces; the first stops a hair short so that a note on the turn is not played early |
| Bend range of a layer | `InstrumentRack` `autoRange`, `wheel`, `setNeeded`; `Core/MpeProbe.h` phase 0 | Auto: the instrument's own range where one was heard, else what the clip needs. The probe sets RPN 0 to seven semitones, bends the wheel fully and compares the sound with the same note a fifth, two and twelve semitones up |
| Instruments only | `Bend/VstKind.cpp`; `InstrumentRack` `Scan`, `Known` | The module is loaded, `GetPluginFactory` asked for `IPluginFactory2` class info (declared by hand, under `__try`), the sub-categories read; bundles with `moduleinfo.json` are read from that. Done on a thread of its own; kept in `instruments.json` (version 3) by path and modification time |
| LFO speed over time | `Core/Bend.h` `Vibrato::speed`, `areaUnder`; page `speedArea`, `speedAt` | The phase of the LFO is the area under its speed line; points are factors from a quarter to four |
| The arrow, point selection, depth ends | page `Compose.jsx` (`extend`, `nodes`, `lfo-depth`), `model.js` `extendNote` | Gestures on existing data: a longer note with a glide; several points moved by one delta; a depth line of two points |
| The chord palette | page `wheel.jsx`, `model.js` `chordsInRoll`, `RING_KINDS` | No state of its own beyond what is shown: candidates from the selection, what follows from the chords before the selection, and a drag that writes notes |
| A part in further places | page `model.js` `placePart`, `movePlace`, `repeatsOf`; `parts.jsx`; `BendProcessor::parse` | `also` of a part: distances in beats. Both sides write the part's notes, and what it repeats, again at each distance |
| Several controllers | page `model.js` `turnLane`, `controllersUsed`, `mapCcx`; `Core/Bend.h` `Note::more`, `Clip::ccMore`; `Core/Rack.h` `Spec::more` | The lane's controller is `cc`; the others are `ccx` per note. The player and the feeds keep a state per controller (four) where they kept one |
| A signature that changes | page `model.js` `sigSegments`, `barAt`, `barLines`, `setSigAt`; `Core/Bend.h` `Clip::sigs`; `BendProcessor` (parse, metronome, export, play head) | `sigs` of the clip are bars; both sides turn them into stretches that begin at a beat. The grid is one SVG pattern per stretch. The metronome counts from where the stretch began |

Limits that follow from how it is built: the MIDI file has one bend per moment (one channel);
legato is decided from the notes alone, not from the instrument; the measurement of the wheel needs
a sound with a pitch; the instrument list trusts what a plugin says about itself.

## Auto Mixer on a bus (3.0.0, rules 18)

`Context::scope` (`MixScope::Track`, `Group`, `Song`). On a track nothing changed. On a bus
`decideTrack` hands over to `decideBus`, which decides from the sum alone:

| Step | Rule |
|---|---|
| Level | No loudness goal. Gain only to keep 6 dB (song) or 3 dB (group) above the true peak |
| Filter | 20 Hz; for a group of voices 0.7 × the lowest frequency that carries energy, at most 90 Hz |
| Tone (not for voices) | Slope and low-end share against the master's limits for the kind of music: a third of what lies beyond the slope limits, a fifth of the low-end excess, each at most 2.5 dB. A thin low end is lifted on the song only |
| Overlap | A low-mid excess above 5 dB is eased by a quarter of it, at most 2.5 dB, near 300 Hz |
| Voices | De-essing from the measured sibilance, as on a voice track, at most 50 % |
| Hold | One compressor: ratio 1.15 to 1.7 (voices 2.0) from the crest factor, threshold 8 dB (voices 10) under the peak, attack 30 ms (15), release 180 ms (120) or timed to the tempo |
| Image | Narrowed by 10 % when left and right cancel; the low end of the song (and of an instrument group that needs it) in mono |
| Drums and bass | With at least one onset a second and a low-end share above -14 dB: a dynamic band at 90 Hz, 1.5 to 3 dB deep, in the first free slot |

Then the shared repair rules (`adapt`: resonances, harshness, hum, DC) and the reference match.
Not applied on a bus: phrase riding, click and mouth-noise repair, breath control, the room, the
live interplay. An instance on a bus is removed from the session registry and neither reads nor
publishes on the live bus (`PluginProcessor::setScope`, `onBus`): the tracks do not see it and it
does not see them. The scope is a state property (`mixScope`), a bridge field and a command
(`{type:'scope', value}`); the whole song chosen before a kind sets instrument mixing, so the page
leaves the landing.

## Installer (2.4.0)

`installer/Installer.cs` is a WPF program compiled by `csc.exe` of .NET Framework 4.x, which is
part of Windows 10 and 11, so the build needs nothing installed and the program runs without a
runtime download. The three bundles travel as one zip in the program's resources. A plugin is
written beside its place and swapped in when complete; the copy that was there is moved aside first,
which fails while a host has it loaded, before anything has changed. The manifest is `asInvoker`:
the program starts without a prompt and starts itself again with `runas` only when the chosen folder
cannot be written. `--shot` draws the window into a PNG for the build's own visual check.
