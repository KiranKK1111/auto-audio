# Auto Mixer and Auto Master: where the next gains are

Written 12 November 2026 against product 2.0.0 (decision rules 11, DSP revision 11). This is an
analysis and a proposed order of work. Nothing in it is implemented yet.

It was written from a reading of `Source/Core/Analysis.h`, `Brain.h`, `Dsp.h`,
`Source/Session/Session.h` and the processor, and from the measurements on the Teliyadhe stems.
It is not based on listening: no listening test has been run by the author of this document.

## Status after 2.2.0 (12 November 2026)

The sections below are the analysis as first written. This table says what has been built since.
"Built" means implemented and covered by automated tests on synthetic signals. Nothing has been
judged by ear and nothing has been confirmed inside Fender Studio Pro.

| Section | Item | Status |
|---|---|---|
| 2.1 | Balance by part, track names as evidence | Built |
| 2.1 | The user's own balance as evidence | Not possible: the plugins sit before the host's faders |
| 2.2 | Ten-band live link, unmasking across all tracks including the low end | Built |
| 2.2 | Complementary static EQ between kick and bass | Not built |
| 2.3 | Sections of the song, section-dependent level, width and room | Built (the map is relearned each time the project is opened) |
| 2.4 | Polarity between related tracks | Built |
| 2.4 | Delay alignment between related tracks | Built in 2.2.0 |
| 2.5 | De-esser by events at the singer's own frequency; backing voices placed left and right | Built |
| 2.5 | Breath control | Built in 2.2.0, tested on synthetic signals only |
| 2.5 | Per-event plosive stage, recognising doubles from the audio, pitch check | Not built |
| 2.6 | Attack emphasis on drum hits but not cymbals; ringing bass notes evened out | Built in 2.2.0 |
| 2.6 | Levelling every drum hit, low-end tuning against the key | Not built |
| 2.7 | One shared room, the new room algorithm, pre-delay and return filter by part | Built |
| 2.7 | Delay throws on phrase endings | Not built |
| 3.1 | The master reports, the tracks fix | Built in 2.2.0 for tonal cuts, through memory shared inside the host process |
| 3.2 | Tone limits by kind of music | Built as limits on the existing corrections, not as full target curves |
| 3.3 | Treble on the sides | Built. Low-end tightening of the sides existed already |
| 3.4 | Limiter gain ramp, oversampled saturation, oversampled soft clipper | Built |
| 3.4 | Release from the material, loudness from the material, four-band linear-phase dynamics | Not built |
| 3.5 | Encoded-peak safety (an estimate, not a real encoder), dither, album mode (command line; reference recording in the plugin) | Built in 2.2.0 |
| 4 | Result page | Built in 2.2.0 |
| 4 | ARA, session character | Not built |
| 5 | Balance targets checked against 144 professional mixes | Done in 2.2.0 for drums, bass and instrumental |
| 5 | Raw multitracks against finished mixes, listening, confirmation in the host | Not done |

## The short version

The plugins measure each track well and repair faults well. What they do not yet do is what a
mix engineer spends most of the time on: **judging every track against all the others, moment by
moment, across the whole song.** Today each track is described by one set of numbers for the whole
pass, the plan is fixed once it is committed, and tracks know very little about each other.

The five changes that would move the result most, in order:

1. A real balance model: every track gets a target level relative to the others by its role.
2. Masking handled across all tracks and over time, not one band on one track.
3. Song sections: verse, chorus and quiet passages are measured and treated separately.
4. The master tells the tracks what is wrong instead of correcting the sum.
5. Phase and timing alignment between related tracks.

Sound-quality upgrades to the reverb, the limiter and the saturation come after these, because
they polish a balance that must first be right.

## 1. What exists today, and its limits

| Area | Today | Limit |
|---|---|---|
| Measurement | One long-term result per track: loudness, 24-band spectrum, crest, width, tails, clicks, hum, resonances | The song is treated as one block. A track that is quiet in the verse and loud in the chorus has one average |
| Track level | Each track is brought to its own target loudness, then the session step lifts the inferred lead until it is 1 dB above the loudest other track | No target for kick against bass, keys against guitars, backing against lead. Only the lead is placed |
| Masking | One band between 250 Hz and 5 kHz on each accompaniment track, eased by up to 2 dB, chosen from long-term spectra | One band, static choice, and nothing below 250 Hz where kick, bass and low keys collide most |
| Live link between tracks | Three numbers per track: voice-band level, low-end level, 3 s power. Used for a voice dip, a kick dip and the lead ride | Too coarse for real unmasking. No track knows the spectrum of the others while playing |
| Panning | Up to six centred mono tracks placed 20–30 % left and right in order of brightness | Not aware of pairs (double-tracked guitars, two backing voices), not balanced by energy per side |
| Space | One reverb per track (four comb filters and two all-pass filters), one tempo delay | Every track sits in its own room. That reverb design rings metallically on drums and voices |
| Master | Tone correction toward a general target, three-band compression, glue, saturation, 4x oversampled true-peak limiter, closed-loop loudness | One tonal target for all music. The limiter gain drops in one step. No mid/side tone work |
| Learning | 20 s for a first plan, 60 s for the refined plan, during playback | The user must play the song. The plan does not follow the song after that |

## 2. Mixing: proposed changes

### 2.1 A balance model by role (largest gain)

A mix is first of all a set of level relations. Engineers work from known ranges: lead voice as the
anchor, kick and snare slightly below it, bass a little under the kick, harmony instruments 6–10 dB
below the voice, backing voices 4–8 dB below the lead, effects lowest.

Proposal:

- Give each role a target level **relative to the lead**, as a range, per genre family.
- Measure level the way a listener hears it in a mix: loudness while the track is active, not
  averaged over its silences. A shaker that plays in one chorus is otherwise set far too loud.
- Solve all tracks together so the relations hold and the sum keeps headroom. Today's step only
  moves the lead and trims the rest by a shared amount.
- Keep the user's own balance as evidence. If the first mix is within the range, move little. If it
  is far outside, move further. This protects deliberate choices and still rescues a bad first mix.

Roles are already inferred (`traits`, `leadScore`). They need to become firmer: the name of the
track should count as strong evidence ("Kick", "Lead Vox", "BGV"), with the measurements as the
check.

### 2.2 Masking across all tracks, over time

Clarity comes from each track owning a part of the spectrum at each moment.

- Extend the live link from three numbers to a short spectrum per track (8 to 12 bands), published
  per block.
- Each track then computes, per band, how much it is covered by the others and how much it covers
  tracks of higher priority.
- Apply small, fast, wide dips (1–3 dB) in the covering track only while both are active in that
  band. Priority follows role: lead voice, then kick and snare, then bass, then the rest.
- Include the low end: the kick-and-bass collision between 50 and 120 Hz, and the low-mid build-up
  between 150 and 400 Hz from several tracks at once, which no single track shows on its own.
- Add the static counterpart: complementary EQ. If the bass is strongest at 80 Hz the kick is
  centred at 55 Hz or 100 Hz, and the reverse.

### 2.3 Song sections

- Detect sections from energy, spectrum and repetition over the timeline, stored against the host
  position. Verse, chorus, breakdown and end do not need names; they need boundaries and levels.
- Hold a small plan offset per section: lead voice ride, reverb amount, width, drum bus level.
- Typical moves an engineer automates by hand and the plugin could do alone: chorus 1–1.5 dB
  fuller and a little wider, voice held steady against a denser backing, longer reverb tail on the
  last word before a break, backing voices wider in the chorus.
- Phrase-level voice riding already exists. Sections add the level above it.

### 2.4 Phase and timing between related tracks

Not present today, and a frequent cause of thin, hollow first mixes.

- For every pair of tracks that share low-frequency content (kick in and kick out, bass DI and amp,
  snare top and bottom, overheads and close microphones), measure the cross-correlation.
- Decide polarity and a delay of up to a few milliseconds that maximises the summed low end.
- This needs a short exchange of low-band audio between instances, which the present link does not
  carry. It is the one item here that needs a new kind of data on the link.

### 2.5 Voice

- **De-esser that finds each sibilant.** Detect "s" and "sh" events by their spectrum and act only
  on them, at the frequency of that singer, instead of a band that acts on level.
- **Breaths.** Detect and lower by 6–9 dB rather than remove. Left alone they are lifted by the
  compressor and the rider.
- **Plosives.** They are already counted. Treat each one with a short low cut at the event only.
- **Doubles and harmonies.** Recognise tracks that follow the lead in time, place them left and
  right in pairs, cut their sibilants harder and keep them below the lead.
- **Pitch.** A check of tuning against the detected key, reported to the user. Correcting pitch is
  a separate product in size and risk, and I would not fold it in.

### 2.6 Drums and bass

- Classify hits on a drum track (kick, snare, hat) by spectrum so the gate, the transient shaping
  and the EQ act per kind of hit.
- Bass: detect the notes played and even them out per note. A bass with one note 5 dB louder than
  the others is a room or instrument resonance and the present resonance finder is too narrow for it.
- Low-end tuning: find the fundamental of the kick and report or correct a clash with the key.

### 2.7 One shared space

- All tracks should sound as if in the same room. Use one reverb character per session (size,
  decay, tone chosen from tempo and density) with per-track amount and pre-delay by role: more
  for backing voices and keys, little for bass and kick, pre-delay 40–80 ms on the lead voice so it
  stays in front.
- Replace the four-comb reverb with a feedback delay network of eight or sixteen lines with slight
  modulation and separate early reflections. This removes the metallic ring.
- Filter the reverb return (low cut near 300 Hz, high cut near 7 kHz) and duck it under the dry
  signal. Ducking exists; the filtering should be decided per track.
- Delay: tempo delay exists. Add throws on phrase endings of the lead voice.

## 3. Mastering: proposed changes

### 3.1 The master should report, the tracks should fix

When the summed mix has too much at 250 Hz, an engineer goes back to the mix. Today Auto Master
corrects the sum, which also changes the tracks that were fine.

- Auto Master measures the sum and the tracks' live spectra, finds which tracks cause a problem
  band, and sends the correction to those Auto Mixer instances through the existing session link.
- The master then needs less EQ and less compression, which is the usual mark of a good mix.

### 3.2 Tonal target by kind of music

- Today there is one general target plus an optional reference file. Add target curves with a
  tolerance band per genre family (acoustic, pop, rock, electronic, hip-hop, film music, Indian
  film song), chosen from tempo, low-end share, crest and density, with the choice shown.
- Correct only what lies outside the band, and slowly toward its edge rather than its centre.

### 3.3 Mid and side

- Tone correction separately for the centre and the sides: tighten low end in the sides, add air
  in the sides rather than in the centre where it sharpens the voice.
- Width per band with a mono check after every decision.

### 3.4 Limiter and loudness

- The limiter is oversampled four times, which is right. Its gain however drops in a single step
  when a peak enters the look-ahead window. Shaping that drop smoothly across the look-ahead
  removes a source of grit on bass and kick.
- Put a soft clipper for the shortest peaks ahead of the limiter by decision, with oversampling.
  The saturation stage is not oversampled today and can alias on bright material.
- Release time from the material: short on sparse transients, longer on sustained bass.
- Choose loudness from the material, not only from the delivery profile. Dense rock tolerates
  −9 LUFS; an acoustic ballad is damaged above −13. Report the peak-to-loudness ratio.
- Four-band dynamics with linear-phase crossovers on the master in place of three bands.

### 3.5 Delivery checks

- Predict the overshoot after AAC and MP3 encoding and set the ceiling from it. A flag exists
  today; it should become a measured decision.
- Dither when the host renders to 16 bit.
- An album mode: several songs brought to matching loudness and tone.

## 4. Automation and ease of use

- **Learning without playing the song.** Fender Studio Pro supports the ARA extension, which lets
  a plugin read the whole audio of a track at once. With it both plugins could analyse the full song
  in seconds, see every section before playback and remove the "play the song once" step. This is
  the largest single improvement in ease of use, and the largest piece of engineering here.
- **One result page.** A plain summary after analysis: what was wrong, what was done, what was
  left alone and why, per track and for the master.
- **Confidence drives depth.** Where the measurements disagree, act less and say so.
- **One "character" choice for the session** (natural, modern, warm, punchy) that shifts the
  targets of both plugins together, instead of settings per track.

## 5. Proof: how to know each step made it better

The weakest point of the project is not a missing feature. It is that results are judged by
numbers the same author chose.

- **A corpus with known good answers.** Free multitrack collections with professional mixes exist
  (Cambridge Music Technology's "Mixing Secrets" library, MedleyDB, MUSDB18-HQ). For each song:
  mix the raw tracks with Auto Mixer, then compare against the engineer's mix by level of each
  track in the sum, tonal balance, dynamics and width.
- **Damage tests** as done for the Teliyadhe stems, on every song of the corpus.
- **Listening.** Level-matched blind comparisons by the user on a handful of songs. No measurement
  replaces this and none has been done yet.
- **In the host.** The live link between tracks, the session link and the interface have still not
  been confirmed inside Fender Studio Pro. This should be closed before new features are built on
  the link.

## 6. Proposed order

| Step | Content | Release |
|---|---|---|
| 1 | Confirm the links in Fender Studio Pro; build the reference corpus and its scorecard | 2.0.x |
| 2 | Balance model by role, track names as evidence, activity-aware loudness | 2.1.0 |
| 3 | Spectrum on the live link; masking across all tracks including the low end | 2.2.0 |
| 4 | Sections and per-section offsets | 2.3.0 |
| 5 | Master reports to tracks; tonal targets by kind of music; mid/side | 2.4.0 |
| 6 | Shared space and the new reverb; limiter gain shaping; oversampled saturation and clipper | 2.5.0 |
| 7 | Voice: sibilant, breath, plosive events; doubles | 2.6.0 |
| 8 | Phase and timing alignment | 2.7.0 |
| 9 | Whole-song reading through ARA | 3.0.0 |

Steps 2 and 3 are where a careless first mix gains most. Step 1 is what makes every later claim
checkable.

## 7. What stays out of reach

- A fault inside one recording that removes information (heavy clipping, a wrong microphone, a
  room that drowns the voice) can be reduced and not undone.
- Taste. The plugins can reach a clean, balanced, conventional mix. A deliberate unusual choice
  has to come from the user, which is what the steering controls are for.
- Rules without trained models will misjudge unusual instruments. Track names and the role
  control are the remedy.
