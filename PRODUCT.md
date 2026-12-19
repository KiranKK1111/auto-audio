# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

(The interfaces are web pages shown inside the plugins' own windows through an embedded WebView2; the installer is a native Windows program.)

## Users

Confirmed by the owner on 7 December 2026: producers and mix engineers equally. Producers and composers working in a DAW want a finished-sounding result without learning mixing; engineers want a fast first pass they can take over. Simple is the default level; Advanced and Expert carry what an engineer wants.

## Product Purpose

Auto Audio is a suite of three VST3 plugins for Windows:

- **Auto Mixer**: listens to one track and mixes it by itself. A track is either a voice or an instrument, chosen on the landing page (vocal mixing / instrument mixing).
- **Auto Master**: does the same for the final stereo mix.
- **Auto Mixer** also stands on a bus (from 3.0.0, asked for by the owner on 18 December 2026 "when we intend to do final mixing"): the user says whether the instance is on one track, on a group of voices or of instruments, or on the whole song, and on a bus the sum that arrives is mixed.
- **Auto Compose** (called Note Bend until 2.4.0; an effect that sent MIDI until 2.6.0): from 3.0.0 an instrument, by the owner's brief of 18 December 2026 (kept beside this file as `Redesign Auto Compose Instrument VST.html`). A piano roll in which every note carries its own drawn pitch line (bends, glides, Bezier curves, an LFO for vibrato) and its pressure, slide and pan, all edited on the note itself after the model of MIDISketch. It makes its own sound: a piano of its own when nothing else is loaded, and a rack of VST3 instruments of the user's (the owner named Omnisphere, Kontakt, Serum, Vital, Nexus, Massive), several at once, each bending by its pitch wheel, by MPE or as one copy per note. Its notes live in parts (a lead, a bass line, chords): the owner's measure is that it is "not only for generating chords but leads or any pattern as well". A chord wheel builds any chord, says which chords one, two or three chosen notes can become, suggests what comes next and writes a progression by rule; chords are dragged from the wheel into the roll. What is made is dragged into the DAW as real MIDI: the clip, a part, or the selected notes. The owner asked on 9 December 2026 for few options: there is no inspector, and a tool has at most two choices; the brief of 18 December adds that it be "simple to use and very understandable" and that nothing unnecessary be built.
- **Auto Compose 3.1.0** (19 December 2026, the owner: "implement all the above mentioned gaps"): what the check of 3.0.0 against that brief had found missing. A pause and a start marker; a bend heard while it is pulled; the parts as blocks in time; time signatures; an output of its own for each instrument; an instrument listened to for whether it bends note by note, so that the user need not know; scales and chords of the user's own; a drawn LFO shape and a lane for one more controller; swing and small differences between notes; and settings for the size of the page and for its keys. Decision kept from 3.0.0: what is set once stays one click away, not on the page (the new editors are popovers and menu rows; the page itself gained six controls).
- **Auto Compose 3.2.0** (19 December 2026, after the owner's first try of 3.0.0 in Fender Studio Pro, with screenshots and seven observations): what is seen is what plays, and nothing is written that was not placed. Notes are dragged to the DAW themselves and arrive as they stand; a glide into the next note is one note; the chord panel is a palette (a press plays, a drag places) and the chord line names what the roll holds; the list of instruments shows instruments; a layer says in one plain line how it bends. The owner's rule for this product, in their words: "the UI should ultimately be simple to use and simple to understand". What is complicated stays behind a link or is decided by the plugin (the bend range, the MIDI format).

Success: the user gets the result without confusion, and many instances do not weigh on the DAW.

## Positioning

Everything is decided from measurements of the user's own audio by fixed rules, with the reason for every decision available in words. No AI models.

## Operating Context

Used inside a DAW (the owner works in Fender Studio Pro 8 on Windows 11), on many tracks at once, in plugin windows of about 980 by 720 px at 100 to 125 % display scaling. Auto Compose is loaded as an instrument on an instrument track and loads the user's instruments inside itself (the owner named Omnisphere first); it must work with almost every instrument, which means ordinary pitch bend on one MIDI channel has to be the dependable path, with MPE and one copy of the instrument per note as the ways to bend the notes of a chord apart. Its window opens at 1280 by 780 px.

## Capabilities and Constraints

- Interfaces are single self-contained HTML files (React, hand-written CSS on the shared design system in `AutoAudio/UI/src/system`) embedded in the plugin binaries. No network, no web fonts loaded at run time.
- Auto Compose hosts VST3 instruments (the JUCE hosting classes). Whether an instrument supports MPE cannot be asked of it; the user says so. Its MIDI reaches the host as a dragged MIDI file, and live where the host takes MIDI from an instrument.
- Nobody has listened to the built-in piano or to an instrument loaded in the rack: both were verified as numbers.
- The name MIDI Sketch belongs to another product and is not used.

## Brand Commitments

- Names: Auto Audio (suite), Auto Mixer, Auto Master, Auto Compose (the owner renamed Note Bend to Auto Compose on 8 December 2026). The plugin's host identifiers keep the old name internally so earlier projects load.
- The look is the graphite system recorded in `DESIGN.md` (tokens in `AutoAudio/UI/src/system/tokens.css`), asked for by the owner on 8 December 2026: charcoal and graphite surfaces, one accent per product, a consistent identity across the three plugins and the installer. The owner's standing requests still hold: clean, calm, aligned, responsive; nothing that moves while audio plays except the meters; no lists of text or tracks on the main page.

## Evidence on Hand

- Test and validation record: `AutoAudio/docs/VALIDATION.md`. Nothing has been listened to or measured inside the DAW by the developer; claims of sound quality must not be made.
- No customer quotes, prices or licence terms exist.

## Product Principles

1. The audio decides; the user steers. Every control is neutral until moved.
2. One clear state at a time, said once, in plain words.
3. Segregate rather than combine: a voice and an instrument are two tools, not one tool with a switch buried in it.
4. Detail is one step away, never in the way.
5. An instance that is not being looked at should cost almost nothing.
