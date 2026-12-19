# Version numbering

Product versions are `MAJOR.MINOR.PATCH`.

## Roll-over

No part reaches 10.

- `x.y.9` is followed by `x.y+1.0`.
- `x.9.z` is followed by `x+1.0.0`.

So the sequence runs 1.1.0, 1.1.1 … 1.1.9, 1.2.0 … 1.9.9, 2.0.0. A roll-over by itself says
nothing about the size of the change; the internal contract numbers below do.

## What goes where

| Part | Raised when | Examples |
|---|---|---|
| **PATCH** (`x.y.Z`) | The plugin does the same job better or more correctly, and a project saved earlier loads and sounds as intended. No new stage, measurement, control or rule family | A bug fix; a threshold or bound of an existing rule tuned on new material; a fix in the interface layout; performance; documentation; test and harness changes; build fixes |
| **MINOR** (`x.Y.0`) | The plugin can do something it could not do before, without breaking saved projects or host automation | A new processing stage or measurement; a new family of decision rules (for example the voice rules, the rescue rules); a new control, mode or view in the interface; a new bridge command; a new delivery profile or role |
| **MAJOR** (`X.0.0`) | Something a user or a host relies on is broken or replaced, or the tenth minor release is reached | Saved projects need a migration that changes how they sound; host parameters are removed, renumbered or change meaning (automation breaks); the session protocol stops talking to older instances; a redesign of how the product is operated; leaving alpha |

When one release contains several kinds of change, the highest one decides the number. PATCH
returns to 0 on a MINOR release and both return to 0 on a MAJOR release.

## Internal contract numbers

These are independent integers recorded next to the product version in `Source/Core/Types.h` and in
every changelog entry. They only ever count up and never roll over.

| Number | Raised when | Smallest product bump |
|---|---|---|
| Decision rules | Any rule changes what is decided for some input | PATCH for tuning, MINOR for a new rule family |
| DSP revision | The processing chain or a measurement changes the audio or the features | PATCH for a fix, MINOR for a new stage |
| State schema | The saved state layout changes | MINOR when old states load unchanged in sound, MAJOR otherwise |
| Session protocol | The cross-instance format changes | MINOR when older instances are still understood, MAJOR otherwise |
| UI bridge | The page / plugin message contract changes | MINOR |
| Host parameters (13 / 29) | Parameters are added at the end | MINOR; any removal, reorder or change of meaning is MAJOR |

## History under this rule

| First numbered | Number under this rule | Content |
|---|---|---|
| 0.1.0 – 0.9.0 | unchanged | Alpha line up to whole-song listening |
| 0.10.0 | 1.0.0 | The voice: levelling, click repair, mouth noise (tenth minor release) |
| 0.11.0 | 1.1.0 | Rescue of a careless first mix |
| — | 1.2.0 | Live link between tracks, mouth-click remover (MINOR: new stages, nothing broken) |
| — | 2.0.0 | A third plugin (1.3.0 – 1.4.1) withdrawn (MAJOR: a product users could have in a project is gone) |
| — | 2.1.0 | Balance by part, unmasking, sections, polarity, new room, limiter and saturation (MINOR: new stages and rule families) |
| — | 2.2.0 | Master-to-track link, delay alignment, breaths, encoded-peak safety, dither, result page (MINOR: new stages, one parameter added at the end) |
| — | 3.0.0 | Auto Compose becomes an instrument with its own piano and a rack for VST3 instruments; Auto Mixer on a group or on the whole song (MAJOR: a redesign of how Auto Compose is operated; a project that held it as an effect may not reopen it in its place) |
| — | 3.1.0 | Auto Compose: pause and a start marker, parts as blocks in time, time signatures, separate outputs, listening for MPE, scales and chords of the user's own, a drawn LFO, a controller lane, swing, settings for keys and size (MINOR: new functions; the VST3 output layout of Auto Compose grows from one bus to eight) |
| — | 3.2.2 | Auto Compose: a vibrato without limits, speed and pitch points that move alone, MIDI files with every note as drawn (PATCH: corrections) |
| — | 3.2.1 | Auto Compose: notes drawn as tubes that grow in and fold away; the rack and the list of instruments as boxes of one size, grouped by maker (PATCH: the same functions, better) |
| — | 3.2.0 | Auto Compose after the owner's first try in the DAW: notes dragged out as one track, legato, instruments only, the chord palette, the Listen tool, vibrato speed, a part in further places, several controllers, a signature that changes (MINOR: new functions; the chord panel's progression buttons and the MIDI chip were taken away at the owner's request, and projects that used them open and play as before) |
