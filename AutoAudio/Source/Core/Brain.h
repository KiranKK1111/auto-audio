#pragma once
// Deterministic decision rules (autoaudio::rulesVersion; see CHANGELOG.md for each revision).
// Every number here is a documented engineering rule applied to measured Features. There are no
// learned models. The audio decides by default; the Context (role, style, delivery profile,
// reference recording) and the Controls (Types.h) are optional, bounded, explainable steering of
// those decisions. Each reason string is built from the values that produced the setting.
#include "Fields.h"
#include "Types.h"
#include <cctype>
#include <initializer_list>
#include <iomanip>
#include <numeric>
#include <sstream>
namespace autoaudio {
inline std::string number(float x, int precision = 1) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << x;
  return s.str();
}
inline float energyBetween(const Features &f, float lo, float hi) {
  double s = 0;
  for (int b = 0; b < bands; b++)
    if (bandHz(b) >= lo && bandHz(b) < hi)
      s += std::pow(10., f.spectrum[b] / 10);
  return float(s);
}
inline float bandDb(const Features &f, float lo, float hi) {
  return 10 * std::log10(std::max(1.e-12f, energyBetween(f, lo, hi)));
}
// Treble (4-16 kHz) relative to the presence region (300 Hz-3 kHz), dB. Typical instruments
// sit between about -20 and -5 dB.
inline float brightnessDb(const Features &f) { return bandDb(f, 4000, 16000) - bandDb(f, 300, 3000); }
// Sub/bass (20-120 Hz) relative to everything, dB.
inline float lowRatioDb(const Features &f) { return bandDb(f, 20, 120) - bandDb(f, 20, 20000); }
// Low-mid (100-500 Hz) relative to mid/high-mid (500 Hz-5 kHz), dB.
inline float lowMidExcessDb(const Features &f) { return bandDb(f, 100, 500) - bandDb(f, 500, 5000); }
// Fraction of 40 Hz-16 kHz bands within 25 dB of the strongest band (0..1).
inline float density(const Features &f) {
  float top = -200;
  int counted = 0, within = 0;
  for (int b = 0; b < bands; ++b)
    if (bandHz(b) >= 40 && bandHz(b) <= 16000)
      top = std::max(top, f.spectrum[b]);
  for (int b = 0; b < bands; ++b)
    if (bandHz(b) >= 40 && bandHz(b) <= 16000) {
      ++counted;
      within += f.spectrum[b] >= top - 25;
    }
  return counted ? float(within) / float(counted) : 0.f;
}
// Least-squares spectral slope between 60 Hz and 12 kHz, dB per octave.
inline float tiltDbPerOctave(const Features &f) {
  double sx = 0, sy = 0, sxx = 0, sxy = 0;
  int n = 0;
  for (int b = 0; b < bands; ++b) {
    const double hz = bandHz(b);
    if (hz < 60 || hz > 12000 || f.spectrum[b] <= -99)
      continue;
    const double x = std::log2(hz), y = f.spectrum[b];
    sx += x;
    sy += y;
    sxx += x * x;
    sxy += x * y;
    ++n;
  }
  const double d = n * sxx - sx * sx;
  return n >= 3 && std::abs(d) > 1.e-9 ? float((n * sxy - sx * sy) / d) : 0.f;
}
// Lowest band that still carries energy within 30 dB of the strongest band, Hz.
inline float lowestActiveHz(const Features &f) {
  float top = *std::max_element(f.spectrum.begin(), f.spectrum.end());
  for (int b = 0; b < bands; ++b)
    if (f.spectrum[b] >= top - 30)
      return float(bandHz(b));
  return 20;
}
inline float sibilanceRatio(const Features &f) {
  return energyBetween(f, 5000, 9500) / std::max(1.e-12f, energyBetween(f, 20, 20000));
}
inline float unitRange(float x, float lo, float hi) { return std::clamp((x - lo) / (hi - lo), 0.f, 1.f); }
// Band (1.5-9 kHz) that stands furthest above the local spectral trend, and by how much (dB).
// Used for the "calm" dynamic band on the master and for harshness diagnostics.
struct Harshness {
  float hz = 3500, excessDb = 0;
};
inline Harshness harshness(const Features &f) {
  Harshness h;
  for (int b = 2; b < bands - 2; ++b) {
    if (bandHz(b) < 1500 || bandHz(b) > 9000 || f.spectrum[b] <= -99)
      continue;
    const float trend = (f.spectrum[b - 2] + f.spectrum[b - 1] + f.spectrum[b + 1] + f.spectrum[b + 2]) / 4;
    const float excess = f.spectrum[b] - trend;
    if (excess > h.excessDb) {
      h.excessDb = excess;
      h.hz = float(bandHz(b));
    }
  }
  return h;
}
// Interpretable acoustic traits. They are hypotheses derived from measurements, never labels
// the user must confirm, and processing depends on the measurements rather than on the names.
struct Traits {
  bool lowDominant = false, percussive = false, sustained = false, wide = false, centred = false;
  bool monoUnsafe = false, noisy = false, tonal = false, mixLike = false;
  float vocalLike = 0, snrDb = 100, density = 0, brightness = 0, lowRatio = 0;
};
inline Traits traits(const Features &f) {
  Traits t;
  const float total = energyBetween(f, 20, 20000);
  // A bass foundation lives below 100 Hz; a low voice or a kick-heavy groove has plenty below 180 Hz
  // but not there. The 180 Hz share only counts when the centroid is in the bass register too.
  t.lowDominant = total > 1.e-10f && (energyBetween(f, 20, 100) / total > .5f || (energyBetween(f, 20, 180) / total > .55f && f.centroid < 200));
  // Percussive means onsets: a high crest factor alone (a sparse bass, a wide pad, a dynamic voice) is not.
  t.percussive = f.transientDensity >= 3 || (f.crest >= 15 && f.transientDensity >= 1);
  // Dense onsets with a high crest factor are drums, never a bass, however kick-heavy the first bars are.
  if (f.transientDensity >= 2.5f && f.crest >= 12)
    t.lowDominant = false;
  t.sustained = f.crest <= 9 && f.transientDensity < 1;
  // Width is judged as if the channels were level-matched: one source that is louder on one side
  // (a balance fault) is a centred source, not a wide one.
  const float side = f.correlation > 0 ? std::min(f.sideRatio, (1 - f.correlation) / (1 + f.correlation)) : f.sideRatio;
  t.wide = side > .15f;
  t.centred = side < .03f;
  t.brightness = brightnessDb(f);
  t.lowRatio = lowRatioDb(f);
  t.monoUnsafe = f.correlation < 0 || (f.lowCorrelation < .3f && t.lowRatio > -20);
  t.noisy = f.flatness > .35f;
  t.tonal = f.flatness < .08f;
  t.density = density(f);
  t.snrDb = f.noiseFloor > -99 ? f.rms - f.noiseFloor : 100.f;
  t.mixLike = t.density >= .65f && f.sideRatio >= .02f && f.activity >= .75f &&
              t.brightness > -18 && t.lowRatio > -18 && f.flatness >= .02f && f.transientDensity < 2;
  // (Real mixes measure a flatness of 0.03-0.05; only single tones and solo instruments fall under
  // 0.02. A drum kit also fills the spectrum, but it is a stream of onsets.)
  // Voice-like: centred, mid-register, moderately dynamic, phrased, harmonic.
  const float centroidScore =
      f.centroid < 450 ? unitRange(f.centroid, 200, 450) : 1 - unitRange(f.centroid, 1500, 3000);
  const float crestScore = f.crest < 9 ? unitRange(f.crest, 5, 9) : 1 - unitRange(f.crest, 16, 22);
  const float flatScore = f.flatness < .03f ? unitRange(f.flatness, .005f, .03f)
                                            : 1 - unitRange(f.flatness, .2f, .4f);
  const float subScore = 1 - unitRange(t.lowRatio, -18, -8);
  const float phraseScore = f.activity < .3f ? unitRange(f.activity, .1f, .3f)
                                             : 1 - unitRange(f.activity, .95f, 1.f);
  const float transientScore = f.transientDensity < .5f ? unitRange(f.transientDensity, 0, .5f)
                                                        : 1 - unitRange(f.transientDensity, 4, 8);
  t.vocalLike = .25f * centroidScore + .2f * (1 - unitRange(side, .03f, .3f)) +
                .15f * crestScore + .1f * flatScore + .1f * subScore + .1f * phraseScore +
                .1f * transientScore;
  // A voice never carries more energy above 4 kHz than in its mids, and it is not a stream of
  // dense onsets: both rule out a drum kit however its tone has been bent.
  t.vocalLike *= (1 - unitRange(t.brightness, 2, 9)) * (1 - unitRange(f.transientDensity, 2.5f, 4));
  // Nor does a voice carry a bass: a full mix or an instrumental has a real share below 120 Hz.
  t.vocalLike *= 1 - unitRange(t.lowRatio, -14, -8);
  return t;
}
// A user-declared role replaces the inferred hypothesis for the decisions that depend on it; the
// measurements themselves (levels, spectrum, dynamics) are untouched.
inline Traits traitsWithRole(const Features &f, Role role) {
  Traits t = traits(f);
  if (role == Role::Auto)
    return t;
  t.mixLike = role == Role::FullMix;
  switch (role) {
  case Role::Vocal: t.vocalLike = .9f; t.lowDominant = false; break;
  case Role::Drums: t.percussive = true; t.sustained = false; t.vocalLike = 0; t.lowDominant = false; break;
  case Role::Bass: t.lowDominant = true; t.vocalLike = 0; break;
  case Role::Guitar: t.vocalLike = std::min(t.vocalLike, .4f); t.lowDominant = false; break;
  case Role::Keys: t.vocalLike = std::min(t.vocalLike, .3f); t.lowDominant = false; break;
  case Role::Strings: t.sustained = true; t.percussive = false; t.vocalLike = std::min(t.vocalLike, .3f); t.lowDominant = false; break;
  case Role::Percussion: t.percussive = true; t.sustained = false; t.vocalLike = 0; break;
  case Role::Texture: t.sustained = true; t.percussive = false; t.vocalLike = 0; break;
  case Role::Effects: t.vocalLike = 0; break;
  default: break;
  }
  return t;
}
// The kind of mixing chosen on the landing page (rules 17) outranks both the role and the
// inference: vocal mixing declares a voice; instrument mixing declares that the track is not one,
// so no voice treatment (de-essing, breath and mouth-noise control, phrase riding, the lead's place
// in the session) can land on a synth lead or a flute that happens to measure like a voice.
inline Role roleFor(Role role, MixKind kind) {
  if (kind == MixKind::Vocal)
    return Role::Vocal;
  if (kind == MixKind::Instrument && role == Role::Vocal)
    return Role::Auto;
  return role;
}
inline Traits traitsFor(const Features &f, Role role, MixKind kind) {
  Traits t = traitsWithRole(f, roleFor(role, kind));
  if (kind == MixKind::Instrument)
    t.vocalLike = std::min(t.vocalLike, .4f);
  return t;
}
inline std::string describe(const Features &f, MixKind kind = MixKind::Unset) {
  if (!f.valid)
    return "Waiting for audio";
  const Traits t = traitsFor(f, Role::Auto, kind);
  std::vector<std::string> parts;
  if (kind == MixKind::Vocal)
    parts.push_back("Voice");
  else if (t.mixLike)
    parts.push_back("Dense full mix");
  else if (t.lowDominant)
    parts.push_back("Low-register foundation");
  else if (t.vocalLike >= .6f)
    parts.push_back("Voice-like lead");
  else if (t.percussive)
    parts.push_back("Percussive");
  else if (t.sustained)
    parts.push_back("Sustained");
  else
    parts.push_back("Mixed character");
  parts.push_back(t.wide ? "wide" : t.centred ? "centred" : "moderate width");
  parts.push_back(t.tonal ? "tonal" : t.noisy ? "noise-like" : "harmonic");
  std::string out;
  for (size_t i = 0; i < parts.size(); ++i)
    out += (i ? " · " : "") + parts[i];
  return out;
}
inline float confidenceFor(const Features &f) {
  if (!f.valid)
    return 0;
  float c = unitRange(float(f.activeSeconds), 0, limits::fastAnalysisSeconds);
  if (f.clippedSamples > 0)
    c *= .8f;
  if (f.activity < .2f)
    c *= .8f;
  return c;
}
// Voice clarity: the 2-6 kHz region against the 250 Hz-1.5 kHz body, dB.
// ------------------------------------------------------------------ parts (rules 12)
// What a track is in the arrangement. The user's role decides first, then the name the host gives
// the track, then the measurements. A name is only believed when the measurements do not
// contradict it.
enum class Part : int {
  Unknown = 0, LeadVocal, BackingVocal, Kick, Snare, Cymbals, Drums, Percussion, Bass, Guitar, Keys, Strings, Effects, FullMix
};
inline const char *partName(Part p) {
  static const char *names[] = {"an accompanying part", "the lead voice", "a backing voice", "a kick drum", "a snare",
                                "cymbals", "the drums", "percussion", "the bass", "a guitar", "keys",
                                "strings or a pad", "an effect", "a full mix"};
  return names[std::clamp(int(p), 0, 13)];
}
inline Part partFromName(const std::string &name) {
  std::string n;
  for (char ch : name)
    n += std::isalnum(static_cast<unsigned char>(ch)) ? char(std::tolower(static_cast<unsigned char>(ch))) : ' ';
  std::vector<std::string> words;
  std::string word;
  for (char ch : n + " ") {
    if (ch == ' ') {
      // "Vox2" and "Gtr 2" are the same word for this purpose: trailing digits are dropped.
      while (word.size() > 1 && std::isdigit(static_cast<unsigned char>(word.back())) && word != "808")
        word.pop_back();
      if (!word.empty() && !(word.size() == 1 && std::isdigit(static_cast<unsigned char>(word[0]))))
        words.push_back(word);
      word.clear();
    } else
      word += ch;
  }
  auto has = [&](std::initializer_list<const char *> keys) {
    for (auto k : keys)
      for (auto &w : words)
        if (w == k)
          return true;
    return false;
  };
  auto starts = [&](std::initializer_list<const char *> keys) {
    for (auto k : keys)
      for (auto &w : words)
        if (w.rfind(k, 0) == 0)
          return true;
    return false;
  };
  if (words.empty())
    return Part::Unknown;
  if (has({"backing"}) && has({"track", "tracks"}))
    return Part::FullMix;
  Part instrument = Part::Unknown;
  if (starts({"kick", "kik"}) || has({"bd", "bassdrum"}) || (has({"bass"}) && has({"drum"})))
    instrument = Part::Kick;
  else if (starts({"snare", "snr", "clap", "rim"}) || has({"sn", "sd"}))
    instrument = Part::Snare;
  else if (starts({"hat", "hihat", "overhead", "cymbal", "ride", "crash"}) || has({"hh", "oh", "ohs"}))
    instrument = Part::Cymbals;
  else if (starts({"drum", "kit", "beat", "loop", "tom", "groove"}))
    instrument = Part::Drums;
  else if (starts({"perc", "shaker", "tamb", "conga", "bongo", "tabla", "dhol", "mridang", "cajon", "cowbell", "clave", "djembe"}))
    instrument = Part::Percussion;
  else if (starts({"bass", "sub"}) || has({"808", "bs"}))
    instrument = Part::Bass;
  else if (starts({"gtr", "guitar", "git", "acoustic", "strum", "sitar", "ukulele", "mandolin", "banjo", "veena"}) || has({"ac", "eg", "ag", "elec"}))
    instrument = Part::Guitar;
  else if (starts({"piano", "key", "rhodes", "organ", "synth", "pluck", "wurli", "clav", "harmonium", "arp", "marimba"}) || has({"pno", "ep", "bell", "bells"}))
    instrument = Part::Keys;
  else if (starts({"string", "pad", "violin", "viola", "cello", "flute", "brass", "horn", "sax", "orch", "trumpet", "trombone", "clarinet", "oboe", "wood", "bansuri", "shehnai", "drone", "tanpura"}))
    instrument = Part::Strings;
  else if (starts({"fx", "sfx", "riser", "impact", "noise", "atmos", "amb", "sweep", "foley", "effect", "reverse"}))
    instrument = Part::Effects;
  const bool voiceWord = starts({"vox", "vocal", "voc", "voice", "rap"}) || has({"singer", "singing", "lv"});
  const bool backingWord = starts({"bgv", "bvox", "harmon", "choir", "adlib", "gang"}) ||
                           has({"bv", "bg", "harm", "double", "dbl", "stack", "stacks", "backing", "backs", "back"});
  if (backingWord && (voiceWord || instrument == Part::Unknown))
    return Part::BackingVocal;
  if (voiceWord)
    return Part::LeadVocal;
  if (instrument != Part::Unknown)
    return instrument;
  if (has({"lead", "main", "ld"}))
    return Part::LeadVocal;
  if (starts({"instrumental", "minus", "karaoke", "playback", "mixdown", "fullmix"}) || has({"mix", "music", "song"}))
    return Part::FullMix;
  return Part::Unknown;
}
inline Part partFromRole(Role r) {
  switch (r) {
  case Role::Vocal: return Part::LeadVocal;
  case Role::Drums: return Part::Drums;
  case Role::Bass: return Part::Bass;
  case Role::Guitar: return Part::Guitar;
  case Role::Keys: return Part::Keys;
  case Role::Strings: return Part::Strings;
  case Role::Percussion: return Part::Percussion;
  case Role::Texture: return Part::Strings;
  case Role::Effects: return Part::Effects;
  case Role::FullMix: return Part::FullMix;
  default: return Part::Unknown;
  }
}
inline Role roleFromPart(Part p) {
  switch (p) {
  case Part::LeadVocal: case Part::BackingVocal: return Role::Vocal;
  case Part::Kick: case Part::Snare: case Part::Drums: return Role::Drums;
  case Part::Cymbals: case Part::Percussion: return Role::Percussion;
  case Part::Bass: return Role::Bass;
  case Part::Guitar: return Role::Guitar;
  case Part::Keys: return Role::Keys;
  case Part::Strings: return Role::Strings;
  case Part::Effects: return Role::Effects;
  case Part::FullMix: return Role::FullMix;
  default: return Role::Auto;
  }
}
// Does the audio allow the name? A track called "Bass" that carries no low end, a "Vocal" that is
// a stream of drum hits or a "Kick" without onsets keeps its measured character instead.
inline bool nameFits(Part p, const Features &f) {
  const Traits t = traits(f);
  switch (p) {
  case Part::LeadVocal: case Part::BackingVocal: return !t.lowDominant && f.transientDensity < 4 && f.centroid > 150 && f.centroid < 4500;
  case Part::Kick: return f.transientDensity >= .5f && f.centroid < 2500;
  case Part::Snare: case Part::Drums: case Part::Cymbals: case Part::Percussion: return f.transientDensity >= .5f || f.crest >= 12;
  case Part::Bass: return f.centroid < 700 && t.lowRatio > -22;
  case Part::FullMix: return t.density >= .4f;
  default: return true;
  }
}
// The part of a track: declared role, then a fitting name, then the measurements.
inline Part partFor(const Features &f, const std::string &name, Role role, MixKind kind = MixKind::Unset) {
  role = roleFor(role, kind);
  if (role != Role::Auto)
    return partFromRole(role);
  Part named = partFromName(name);
  if (kind == MixKind::Instrument && (named == Part::LeadVocal || named == Part::BackingVocal))
    named = Part::Unknown; // "Vox synth" under instrument mixing is an instrument
  if (named != Part::Unknown && nameFits(named, f))
    return named;
  const Traits t = traitsFor(f, Role::Auto, kind);
  if (t.mixLike)
    return Part::FullMix;
  if (t.lowDominant)
    return Part::Bass;
  if (t.vocalLike >= .6f)
    return Part::LeadVocal;
  if (t.percussive)
    return Part::Drums;
  if (t.sustained && t.wide)
    return Part::Strings;
  return Part::Unknown;
}
// Where a part sits in a finished mix: its loudness relative to the lead voice (dB, gated loudness
// of the part on its own) and how far it may differ before it is corrected. The numbers are the
// middle of the ranges mix engineers work in for song-based music. Drums, bass and a full
// instrumental are the medians measured on the stems of 144 professionally mixed songs (the
// MUSDB18 excerpts: drums -3.3, bass -4.5, instrumental +2.2 dB against the vocal, half of the
// songs within about 2.5 dB of that); the finer parts have no such measurement behind them.
struct PartLevel {
  float offsetDb, toleranceDb;
};
inline PartLevel partLevel(Part p) {
  switch (p) {
  case Part::LeadVocal: return {0, 1};
  case Part::BackingVocal: return {-7, 2};
  case Part::Kick: return {-4, 1.5f};
  case Part::Snare: return {-5, 1.5f};
  case Part::Cymbals: return {-11, 2};
  case Part::Drums: return {-3, 2};
  case Part::Percussion: return {-10, 2};
  case Part::Bass: return {-4.5f, 2};
  case Part::Guitar: return {-7, 2};
  case Part::Keys: return {-8, 2};
  case Part::Strings: return {-10, 2};
  case Part::Effects: return {-13, 3};
  case Part::FullMix: return {2, 2};
  default: return {-7, 3};
  }
}
// Priority on the live link: who keeps a band when two tracks need it.
inline float partPriority(Part p) {
  switch (p) {
  case Part::LeadVocal: return 4;
  case Part::Kick: case Part::Snare: case Part::Drums: return 3;
  case Part::Bass: return 2;
  case Part::Effects: return 0;
  default: return 1;
  }
}
inline float clarityDb(const Features &f) { return bandDb(f, 2000, 6000) - bandDb(f, 250, 1500); }
// Left / right balance (rules 10). Returns the pan value (balance law: the louder side is turned
// down) and the gain that restores the loudness lost by it.
struct BalanceFix {
  float pan = 0, makeupDb = 0, correctedDb = 0;
};
inline BalanceFix balanceFix(float balanceDb, float fraction, float maxDb) {
  BalanceFix b;
  const float amount = std::clamp(std::abs(balanceDb) * fraction, 0.f, maxDb);
  if (amount < .25f)
    return b;
  b.correctedDb = amount;
  b.pan = (balanceDb > 0 ? 1.f : -1.f) * (1 - gain(-amount));
  const float k = std::pow(10.f, std::abs(balanceDb) / 10), after = std::pow(10.f, (std::abs(balanceDb) - amount) / 10);
  b.makeupDb = 10 * std::log10((k + 1) / (after + 1));
  return b;
}
// Tempo-aware release, persistent-resonance cuts and bounded riding (shared by all scopes).
// `voice`: -1 infers a lead voice from the measurements, 0 / 1 states it (the kind of mixing).
inline void adapt(Plan &d, const Features &f, bool track, float hostTempo, int voice = -1) {
  auto &s = d.settings;
  bool hasHost = hostTempo >= 40 && hostTempo <= 240;
  float bpm = hasHost ? hostTempo : f.tempo;
  if (bpm >= 40 && bpm <= 240) {
    float beat = 60000.f / bpm, wanted = f.crest >= 15 ? 130.f : (track ? 170.f : 220.f);
    float best = 0, distance = 1.e9f;
    for (float fraction : {.25f, .5f, 1.f}) {
      float t = beat * fraction;
      if (t >= 60 && t <= 400 && std::abs(t - wanted) < distance) {
        best = t;
        distance = std::abs(t - wanted);
      }
    }
    if (best) {
      s.release = best;
      d.reasons.push_back(std::string("Timed the dynamics release to ") +
                          (hasHost ? "the host tempo of " : "the measured onset tempo of ") +
                          number(bpm, 0) + " BPM (" + number(best, 0) + " ms).");
    }
  }
  for (size_t i = 0; i < 3; ++i)
    if (f.resonanceDb[i] >= 8) {
      s.dynamicHz[i] = f.resonanceHz[i];
      s.dynamicQ[i] = 3;
      s.dynamicDepth[i] = std::min((f.resonanceDb[i] - 6) * .2f,
                                   track ? limits::maxTrackCutDb : limits::maxBusCutDb);
      float fraction = energyBetween(f, s.dynamicHz[i] / 1.3f, s.dynamicHz[i] * 1.3f) /
                       std::max(1.e-12f, energyBetween(f, 20, 20000));
      s.dynamicThreshold[i] =
          std::clamp(10 * std::log10(std::max(1.e-8f, fraction)) + 3, -30.f, -3.f);
      d.reasons.push_back("Controlled a persistent " + number(f.resonanceDb[i], 0) +
                          " dB peak near " + number(s.dynamicHz[i], 0) +
                          " Hz, up to " + number(s.dynamicDepth[i]) +
                          " dB, only while that band rises.");
    }
  // The calm band always sits on the measured harshest region so the control has a target; it
  // acts automatically only when the excess is clear.
  const Harshness h = harshness(f);
  s.dynamicHz[3] = h.hz;
  s.dynamicQ[3] = 1.2f;
  s.dynamicThreshold[3] = -9;
  if (h.excessDb >= 6) {
    s.dynamicDepth[3] = std::min(track ? 6.f : 4.f, (h.excessDb - 4) * (track && h.excessDb > 7 ? .8f : .6f));
    d.reasons.push_back("Calmed harshness near " + number(h.hz, 0) + " Hz (" + number(h.excessDb, 0) +
                        " dB above its neighbours) by up to " + number(s.dynamicDepth[3]) + " dB, only when it builds.");
  }
  const bool voiceLead = track && (voice < 0 ? traits(f).vocalLike >= .6f : voice > 0);
  if (voiceLead && f.levelSpread > 6) {
    // A lead voice is levelled phrase by phrase: the rider's range grows with the measured spread
    // (up to 6 dB) so verses and choruses sit at one level before the compressor shapes the rest.
    s.rider = std::clamp((f.levelSpread - 6) / 12, 0.f, 1.f);
    d.reasons.push_back("Levelled the voice: phrase levels vary by " + number(f.levelSpread, 0) +
                        " dB: quiet phrases are lifted by up to " + number(2 + 4 * s.rider, 0) + " dB and loud ones held down by up to " + number(2 + 8 * s.rider, 0) + " dB.");
  } else if (track && f.crest < 15 && f.levelSpread > 8) {
    s.rider = std::clamp((f.levelSpread - 8) / 30, 0.f, .5f);
    d.reasons.push_back("Smoothed a " + number(f.levelSpread, 0) +
                        " dB spread of phrase levels with at most 2 dB of riding.");
  }
  if (f.dcDb > -35) {
    s.dcFilter = true;
    d.reasons.push_back("A DC offset of " + number(f.dcDb, 0) +
                        " dBFS was measured; a 5 Hz filter removes it ahead of the gain stage.");
  }
  // Recording repair (rules 5). These precede gain and dynamics in the chain.
  if (f.humHz > 0 && f.humDb >= 10) {
    s.humHz = f.humHz;
    d.reasons.push_back("Removed " + number(f.humHz, 0) + " Hz mains hum (" + number(f.humDb, 0) +
                        " dB above its surroundings, persistent with harmonics) with four narrow notches.");
  }
  if (f.clickRate > .5f) {
    s.declick = true;
    d.reasons.push_back("Repaired clicks: " + number(f.clickRate, 1) +
                        " impulsive discontinuities per second, interpolated across each one.");
  } else if (voiceLead) {
    // A voice carries lip smacks and tongue clicks that the rate counter does not see: the click
    // interpolator and the mouth-noise reducer stay armed and act only on what they detect.
    s.declick = true;
    d.reasons.push_back("Voice: click repair and the mouth-noise reducer are armed (" + number(f.clickRate, 2) +
                        " impulsive clicks per second measured; short high-frequency bursts between words are dipped).");
  }
  if (f.clipRuns >= 20 && f.clipLevel > .5f) {
    s.clipLevel = f.clipLevel * .995f;
    d.reasons.push_back("Reconstructed " + std::to_string(f.clipRuns) + " flat-topped peaks at " +
                        number(db(f.clipLevel), 1) +
                        " dBFS from the surrounding waveform; information lost to clipping is not recovered.");
  } else if (f.peak >= 0 || f.clippedSamples > 0)
    d.reasons.push_back("The source reaches full scale; clipped peaks cannot be restored here.");
}
// Lowest spectral valley between two frequencies (24-band resolution), for adaptive crossovers.
inline float valleyHz(const Features &f, float lo, float hi, float fallback) {
  int best = -1;
  for (int b = 1; b < bands - 1; ++b)
    if (bandHz(b) >= lo && bandHz(b) <= hi && (best < 0 || f.spectrum[b] < f.spectrum[best]))
      best = b;
  return best >= 0 ? float(bandHz(best)) : fallback;
}
inline Plan invalidPlan(const Features &f) {
  Plan p;
  p.coverageSeconds = float(f.activeSeconds);
  p.reasons.push_back("Not enough active audio yet (" + number(float(f.activeSeconds), 0) +
                      " s). Settings are unchanged.");
  return p;
}
// ------------------------------------------------------------------ reference recording
// Region means of a spectrum normalised to its 60 Hz-12 kHz average, dB.
struct Regions {
  float low = 0, lowMid = 0, presence = 0, high = 0, air = 0;
};
inline Regions regions(const std::array<float, bands> &spectrum) {
  double mean = 0;
  int n = 0;
  for (int b = 0; b < bands; ++b)
    if (bandHz(b) >= 60 && bandHz(b) <= 12000 && spectrum[b] > -99) {
      mean += spectrum[b];
      ++n;
    }
  mean = n ? mean / n : 0;
  auto region = [&](float lo, float hi) {
    double s = 0;
    int k = 0;
    for (int b = 0; b < bands; ++b)
      if (bandHz(b) >= lo && bandHz(b) < hi && spectrum[b] > -99) {
        s += spectrum[b] - mean;
        ++k;
      }
    return k ? float(s / k) : 0.f;
  };
  Regions r;
  r.low = region(20, 180);
  r.lowMid = region(180, 600);
  r.presence = region(2500, 6000);
  r.high = region(6000, 12000);
  r.air = region(12000, 20000);
  return r;
}
// Bounded tonal, loudness and width guidance toward a reference recording. Perceptual
// characteristics are matched conservatively (60 % of the region difference, at most
// limits::maxReferenceMatchDb per region); the waveform is never copied.
inline void matchReference(Plan &p, const Features &f, const Reference &ref) {
  if (!ref.valid || !f.valid)
    return;
  auto &s = p.settings;
  const Regions a = regions(f.spectrum), b = regions(ref.spectrum);
  auto bounded = [](float difference) {
    return std::clamp(difference * .6f, -limits::maxReferenceMatchDb, limits::maxReferenceMatchDb);
  };
  const float low = bounded(b.low - a.low), lowMid = bounded(b.lowMid - a.lowMid),
              presence = bounded(b.presence - a.presence), high = bounded(b.high - a.high),
              air = bounded(b.air - a.air);
  s.lowDb = std::clamp(s.lowDb + low, -6.f, 6.f);
  if (std::abs(lowMid) >= .25f) {
    if (std::abs(s.bodyDb) < .01f)
      s.bodyHz = 350;
    s.bodyDb = std::clamp(s.bodyDb + lowMid, -6.f, 6.f);
  }
  s.presenceDb = std::clamp(s.presenceDb + presence, -6.f, 6.f);
  s.highDb = std::clamp(s.highDb + high, -8.f, 8.f);
  s.airDb = std::clamp(s.airDb + air, -6.f, 6.f);
  const std::string name = ref.name.empty() ? std::string("the reference") : ref.name;
  p.reasons.push_back("Matched the tonal balance of " + name + " conservatively: low " + number(low) + " dB, low-mid " +
                      number(lowMid) + " dB, presence " + number(presence) + " dB, high " + number(high) +
                      " dB, air " + number(air) + " dB (60 % of the measured difference, at most " +
                      number(limits::maxReferenceMatchDb, 0) + " dB).");
  if (ref.sideRatio > 1.5f * std::max(.005f, f.sideRatio) && f.correlation > .8f) {
    s.highWidth = std::max(s.highWidth, 1.1f);
    p.reasons.push_back("The reference is wider (side/mid " + number(ref.sideRatio, 2) + " against " + number(f.sideRatio, 2) +
                        "): opened the image above 2 kHz by 10 %, kept mono-compatible.");
  } else if (ref.sideRatio < .5f * f.sideRatio && f.sideRatio > .05f) {
    s.width = std::min(s.width, .9f);
    p.reasons.push_back("The reference is narrower (side/mid " + number(ref.sideRatio, 2) + "): image narrowed by 10 %.");
  }
}
// ------------------------------------------------------------------ individual track
inline Plan decideBus(const Features &f, const Context &ctx);
inline Plan decideTrack(const Features &f, const Context &ctx = {}) {
  if (!f.valid || f.lufs < -65)
    return invalidPlan(f);
  if (ctx.scope != MixScope::Track)
    return decideBus(f, ctx); // the instance stands on a bus: the sum of several tracks is mixed (rules 18)
  const float hostTempo = ctx.hostTempo;
  Plan p;
  p.coverageSeconds = float(f.activeSeconds);
  p.confidence = confidenceFor(f);
  auto &s = p.settings;
  // The track's name is evidence for what it is (rules 12), unless the user chose a role or the
  // audio contradicts the name.
  Role chosen = roleFor(ctx.role, ctx.kind);
  if (chosen == Role::Auto) {
    Part named = partFromName(ctx.trackName);
    if (ctx.kind == MixKind::Instrument && (named == Part::LeadVocal || named == Part::BackingVocal))
      named = Part::Unknown;
    if (named != Part::Unknown && nameFits(named, f)) {
      chosen = roleFromPart(named);
      p.reasons.push_back("Named \"" + ctx.trackName + "\": treated as " + partName(named) + "; the measurements still set every amount.");
    } else if (named != Part::Unknown)
      p.reasons.push_back("Named \"" + ctx.trackName + "\", but the audio does not behave like " + partName(named) + ": decided from the measurements alone.");
  }
  const Traits t = traitsFor(f, chosen, ctx.kind);
  if (ctx.kind == MixKind::Vocal)
    p.reasons.push_back("Vocal mixing: the track is treated as a voice; the measurements still set every amount.");
  else if (ctx.role != Role::Auto && roleFor(ctx.role, ctx.kind) != Role::Auto)
    p.reasons.push_back(std::string("Role set to ") + roleName(ctx.role) + " by the user; the measurements still set every amount.");
  if (ctx.kind == MixKind::Instrument)
    p.reasons.push_back("Instrument mixing: no voice treatment (de-essing, breath and mouth-noise control, phrase riding) is applied, whatever the track sounds like.");
  if (t.mixLike) {
    // A summed song on a track must not be levelled like an instrument: reserve headroom only.
    s.hpf = 20;
    s.gainDb = std::clamp(-limits::trackHeadroomDb - f.truePeak, limits::minGainDb, 0.f);
    const float excess = lowMidExcessDb(f);
    if (excess > 6) {
      s.bodyDb = -std::min(limits::maxBusCutDb, excess / 4);
      s.bodyHz = 300;
      p.reasons.push_back("Eased a " + number(excess, 0) +
                          " dB low-mid excess by " + number(s.bodyDb) + " dB near 300 Hz.");
    }
    s.ratio = std::clamp(1 + std::max(0.f, f.crest - 13) * .08f, 1.f, 1.4f);
    s.threshold = s.ratio > 1.1f ? f.peak + s.gainDb - 6 : 0;
    s.attack = 30;
    s.release = 180;
    s.width = f.correlation < 0 ? .9f : 1.f;
    s.lowMono = t.monoUnsafe;
    p.limited = s.gainDb < 0;
    p.reasons.insert(p.reasons.begin(),
                     "Measured as a dense, wide full mix (density " + number(t.density, 2) +
                         "): only headroom and gentle control are applied so Auto Master "
                         "can finish it without double processing.");
    if (s.gainDb < 0)
      p.reasons.push_back("Reserved " + number(limits::trackHeadroomDb, 0) + " dB of peak headroom with " +
                          number(s.gainDb) + " dB of gain.");
    adapt(p, f, false, hostTempo);
    matchReference(p, f, ctx.reference);
    return p;
  }
  // Level: each element is brought toward a reference loudness chosen from its traits.
  float ideal = -22;
  std::string role = "general element";
  if (t.lowDominant)
    role = "low-register foundation";
  else if (t.vocalLike >= .6f) {
    ideal = -20;
    role = "voice-like lead";
  } else if (t.sustained && t.wide) {
    ideal = -25;
    role = "sustained wide texture";
  } else if (t.percussive) {
    ideal = -21;
    role = "percussive element";
  }
  s.gainDb = std::clamp(ideal - f.lufs, limits::minGainDb, limits::maxGainDb);
  const float peakRoom = -limits::trackHeadroomDb - f.truePeak;
  if (s.gainDb > peakRoom) {
    s.gainDb = std::max(limits::minGainDb, peakRoom);
    p.limited = true;
  }
  p.reasons.push_back("Set level by " + number(s.gainDb) + " dB: measured " + number(f.lufs) +
                      " LUFS, treated as a " + role + " (reference " + number(ideal, 0) +
                      " LUFS" + (p.limited ? ", capped by peak headroom)." : ")."));
  // High-pass just below the lowest measured content; never on low-dominant material.
  const float lowest = lowestActiveHz(f);
  s.hpf = t.lowDominant ? 20.f : std::clamp(.7f * lowest, 20.f, 90.f);
  if (t.lowDominant)
    p.reasons.push_back("Preserved the low-frequency foundation (" +
                        number(100 * energyBetween(f, 20, 180) / std::max(1.e-12f, energyBetween(f, 20, 20000)), 0) +
                        "% of the energy is below 180 Hz): no high-pass.");
  else if (s.hpf > 25)
    p.reasons.push_back("High-passed at " + number(s.hpf, 0) + " Hz, below the lowest measured content near " +
                        number(lowest, 0) + " Hz, to remove rumble before dynamics.");
  // Low-mid buildup (body bell at the measured peak band).
  const float excess = lowMidExcessDb(f);
  if (excess > 3 && !t.lowDominant) {
    int peakBand = -1;
    for (int b = 0; b < bands; ++b)
      if (bandHz(b) >= 150 && bandHz(b) <= 500 && (peakBand < 0 || f.spectrum[b] > f.spectrum[peakBand]))
        peakBand = b;
    s.bodyDb = -std::min(t.percussive ? 3.f : 6.f, excess / 3); // a kick lives in this band: drums keep the old bound
    s.bodyHz = peakBand >= 0 ? float(bandHz(peakBand)) : 300.f;
    p.reasons.push_back("Reduced a " + number(excess, 0) + " dB low-mid buildup by " +
                        number(s.bodyDb) + " dB near " + number(s.bodyHz, 0) + " Hz.");
  }
  // Only extreme treble balance is corrected; ordinary tonal character is preserved.
  // Cymbals make a drum kit bright by nature: a static treble cut is never applied to percussive
  // material (rules 11; the calm band still acts when a narrow region builds up).
  if (t.brightness > -3 && !t.percussive) {
    s.highDb = -std::min(5.f, (t.brightness + 3) / 2);
    p.reasons.push_back("Softened a harsh treble balance (" + number(t.brightness, 0) +
                        " dB relative to the mids) by " + number(s.highDb) + " dB above 6 kHz.");
  } else if (t.brightness < -24 && !t.lowDominant) {
    s.highDb = std::min(t.snrDb > 40 ? 5.f : 1.5f, (-24 - t.brightness) / 4);
    p.reasons.push_back("Opened a very dark balance (" + number(t.brightness, 0) +
                        " dB) by " + number(s.highDb) + " dB above 6 kHz.");
  }
  // A muffled voice (rules 10): the 2-6 kHz region normally sits 8 to 16 dB under the body of a
  // voice. Further down the words blur; half of the shortfall is restored with the presence bell
  // and a third with the high shelf. A voice with too little body gets the opposite correction.
  if (t.vocalLike >= .6f) {
    const float clarity = clarityDb(f);
    if (clarity < -19.5f) {
      s.presenceDb = std::min(6.f, (-18 - clarity) * .8f);
      s.presenceHz = 3500;
      if (t.snrDb > 35)
        s.highDb = std::clamp(s.highDb + std::min(5.f, (-18 - clarity) * .6f), -8.f, 6.f);
      p.reasons.push_back("Cleared a muffled voice: the 2-6 kHz region sits " + number(-clarity, 0) +
                          " dB under the body; +" + number(s.presenceDb) + " dB near 3.5 kHz and " + number(s.highDb) + " dB above 6 kHz.");
    } else if (clarity > -4) {
      s.presenceDb = -std::min(4.f, (clarity + 4) * .5f);
      s.presenceHz = 3500;
      p.reasons.push_back("Eased a thin, forward voice: the 2-6 kHz region is only " + number(-clarity, 0) +
                          " dB under the body; " + number(s.presenceDb) + " dB near 3.5 kHz.");
    }
  }
  // Dynamics from crest factor and transient density.
  const float excessCrest = std::max(0.f, f.crest - (t.vocalLike >= .6f ? 9.f : 13.f));
  s.ratio = std::clamp(1.f + excessCrest * .13f, 1.f, 3.f);
  if (t.vocalLike >= .6f && f.levelSpread > 10) {
    s.ratio = std::max(s.ratio, 2.5f);
    p.reasons.push_back("An uneven voice (" + number(f.levelSpread, 0) + " dB level spread) is held at " + number(s.ratio) + ":1 after the rider.");
  }
  s.threshold = s.ratio > 1.1f ? f.peak + s.gainDb - 10 : 0;
  const bool strongTransients = t.percussive || f.crest >= 15; // keep the transients of peaky material
  s.attack = strongTransients ? 30 : 20;
  s.release = 140;
  if (s.ratio > 1.1f)
    p.reasons.push_back("Controlled peaks gently at " + number(s.ratio) + ":1 from a " +
                        number(f.crest, 0) + " dB crest factor" +
                        (strongTransients ? ", with a slower attack to keep the transients." : "."));
  // Conservative noise reduction by downward expansion when the floor is close to the signal.
  if (t.snrDb < 35 && f.noiseFloor > -90 && f.activity < .9f) {
    s.expandDb = std::min(6.f, (35 - t.snrDb) * .4f);
    s.expandThreshold = f.noiseFloor + s.gainDb + 10;
    p.reasons.push_back("Measured a noise floor of " + number(f.noiseFloor, 0) + " dBFS, only " +
                        number(t.snrDb, 0) + " dB below the programme: up to " + number(s.expandDb) +
                        " dB of gentle expansion between phrases.");
  }
  // De-essing only for voice-like material with measured sibilance excess.
  const float sib = sibilanceRatio(f);
  if (t.vocalLike >= .5f && sib > .12f) {
    s.deess = std::clamp((sib - .12f) * 3, 0.f, .5f);
    // The de-esser works where this singer's "s" sounds were found (rules 14); 7 kHz when none
    // were long enough to measure.
    if (f.sibilantHz >= 4000 && f.sibilantHz <= 11000)
      s.deessHz = std::clamp(f.sibilantHz, 5000.f, 9500.f);
    p.reasons.push_back("Softened sibilance: " + number(100 * sib, 0) +
                        "% of the energy sits between 5 and 9.5 kHz.");
  }
  // Left / right balance (rules 10). One source that sits louder on one side (a lopsided or
  // one-sided recording) is centred; a lead voice and a bass are always centred; true stereo
  // material keeps its picture and only a clear tilt is levelled out by half.
  {
    const bool oneSource = f.correlation > .7f, anchor = t.vocalLike >= .6f || t.lowDominant;
    const float tilt = std::abs(f.balanceDb);
    const std::string side = f.balanceDb > 0 ? "left" : "right";
    if (tilt >= 15 && (oneSource || anchor || f.correlation > -.2f)) {
      s.width = 0;
      s.gainDb = std::min(limits::maxGainDb, s.gainDb + 3);
      p.reasons.push_back("The recording sits on the " + side + " channel only (" + number(tilt, 0) +
                          " dB louder): it is placed in the centre on both speakers.");
    } else if (tilt > 1 && (oneSource || anchor)) {
      const BalanceFix b = balanceFix(f.balanceDb, 1, 15);
      s.pan = b.pan;
      s.gainDb = std::min(limits::maxGainDb, s.gainDb + b.makeupDb);
      p.reasons.push_back("Centred the image: the " + side + " channel measured " + number(tilt) +
                          " dB louder; it is turned down to match and the level is restored.");
    } else if (tilt > 2.5f) {
      const BalanceFix b = balanceFix(f.balanceDb, .5f, 4);
      s.pan = b.pan;
      s.gainDb = std::min(limits::maxGainDb, s.gainDb + b.makeupDb);
      p.reasons.push_back("Levelled a stereo tilt: the " + side + " side measured " + number(tilt) +
                          " dB louder; corrected by " + number(b.correctedDb) + " dB, the stereo picture is kept.");
    }
  }
  // Stereo: never widen; narrow or mono the lows only on measured instability.
  if (f.correlation < 0) {
    s.width = .75f;
    p.reasons.push_back("Narrowed the image because correlation measured " + number(f.correlation, 2) + ".");
  }
  if (t.monoUnsafe && !t.centred) {
    s.lowMono = true;
    p.reasons.push_back("Kept the low end mono: low-frequency correlation measured " +
                        number(f.lowCorrelation, 2) + ".");
  }
  // Plosive control for voice-like material: a dynamic cut below 150 Hz that only acts on bursts.
  if (t.vocalLike >= .5f && f.plosiveRate > .3f) {
    size_t slot = size_t(std::min_element(s.dynamicDepth.begin(), s.dynamicDepth.begin() + 3) - s.dynamicDepth.begin());
    if (s.dynamicDepth[slot] <= 0) {
      s.dynamicHz[slot] = 90;
      s.dynamicQ[slot] = 1;
      s.dynamicDepth[slot] = std::min(4.f, 2 + f.plosiveRate);
      s.dynamicThreshold[slot] = -8;
      p.reasons.push_back("Managed plosives: " + number(f.plosiveRate, 1) +
                          " low-frequency-only bursts per second; up to " + number(s.dynamicDepth[slot]) +
                          " dB is removed near 90 Hz only while a burst occurs.");
    }
  }
  // Low-pass only for low-register material whose top octaves carry nothing but noise.
  if (t.lowDominant && t.snrDb < 40 && bandDb(f, 8000, 20000) < bandDb(f, 20, 20000) - 35) {
    s.lpf = 9000;
    p.reasons.push_back("Low-passed at 9 kHz: the top octaves sit " +
                        number(bandDb(f, 20, 20000) - bandDb(f, 8000, 20000), 0) +
                        " dB below the programme and the noise floor is only " + number(t.snrDb, 0) + " dB down.");
  }
  // Transient shaping: percussive material whose onsets decay slowly reads as soft or over-compressed.
  // Only material with real onsets (at least two per second) and no voice character; a high crest
  // factor alone (a sparse bass, a dynamic vocal) is not percussive.
  if (t.percussive && f.transientDensity >= 2 && !(t.vocalLike >= .6f && f.transientDensity < 3) && f.decayDb > 0 && f.decayDb < 8) {
    s.transientAttack = std::clamp((8 - f.decayDb) * .5f, 0.f, limits::maxTransientDb);
    p.reasons.push_back("Sharpened attacks by up to " + number(s.transientAttack) +
                        " dB: onsets drop only " + number(f.decayDb, 0) + " dB within 100 ms.");
  }
  // Multiband on a track only for uneven low-register notes.
  if (t.lowDominant && f.levelSpread > 8) {
    s.multibandOn = true;
    s.crossLow = 160;
    s.lowBandRatio = std::clamp(1 + (f.levelSpread - 8) * .1f, 1.f, 2.5f);
    p.reasons.push_back("Stabilised the low band separately at " + number(s.lowBandRatio) + ":1 (notes vary by " +
                        number(f.levelSpread, 0) + " dB) so the upper harmonics keep their dynamics.");
  }
  // Harmonic saturation only for dark, clean, well-behaved sources.
  if (!t.noisy && t.brightness < -16 && f.crest >= 9 && f.peak < -3 && t.snrDb > 45 && f.clipRuns < 20) {
    s.saturationDb = std::clamp((-16 - t.brightness) / 6, 0.f, limits::maxSaturationDb);
    p.reasons.push_back("Added gentle harmonics (" + number(s.saturationDb) + " dB drive): the source is dark (" +
                        number(t.brightness, 0) + " dB treble balance) and clean.");
  }
  // Recorded room or echo (rules 10): phrase endings of a close, dry voice fall 15 dB within about
  // 60 ms. When they take longer than 220 ms a washy room is on the recording; the tail after each
  // phrase is turned down (deeper the longer it rings) and no further ambience is added.
  const bool wet = f.tailMs > 220;
  if (wet && t.vocalLike >= .6f) {
    s.sustainDb = -std::clamp((f.tailMs - 180) / 15, 2.f, limits::maxSustainCutDb);
    p.reasons.push_back("Reduced recorded room / echo on the voice: phrase endings take " + number(f.tailMs, 0) +
                        " ms to fall 15 dB; the tail after each phrase is turned down by up to " + number(-s.sustainDb, 0) + " dB.");
  }
  // Ambience: only dry, centred, non-low material with room in the arrangement (sparse activity).
  const bool dry = f.decayDb >= 12 && !wet;
  if (dry && t.centred && !t.lowDominant && f.activity < .7f) {
    s.space = std::clamp((f.decayDb - 12) / 40, .05f, limits::maxSpace);
    s.spaceDecay = t.percussive ? .35f : .6f;
    s.duckDb = 8;
    // The source stays in front of its room: a voice gets the longest gap before the room answers,
    // drums the shortest, and the room's return is darker than the source (rules 13).
    s.spacePreMs = t.vocalLike >= .6f ? 60.f : t.percussive ? 8.f : 25.f;
    s.spaceHighHz = t.vocalLike >= .6f ? 7000.f : t.percussive ? 8000.f : 9000.f;
    p.reasons.push_back("Added a small " + std::string(t.percussive ? "short" : "medium") + " room (" +
                        number(100 * s.space, 0) + "%): the source is dry (onsets fall " + number(f.decayDb, 0) +
                        " dB within 100 ms), centred and plays " + number(100 * f.activity, 0) +
                        "% of the time; the tail ducks under the dry signal.");
    const float bpm = (hostTempo >= 40 && hostTempo <= 240) ? hostTempo : f.tempo;
    if (t.vocalLike >= .6f && bpm >= 40 && bpm <= 240 && f.activity < .5f) {
      s.delayMs = std::clamp(30000.f / bpm, 150.f, 600.f); // eighth note
      s.delayFeedback = .2f;
      s.delayMix = std::min(limits::maxDelayMix, .1f);
      p.reasons.push_back("Added an eighth-note delay (" + number(s.delayMs, 0) + " ms at " + number(bpm, 0) +
                          " BPM, 10%, ducked) to the sparse voice-like phrases.");
    }
  }
  // Live interplay with the other tracks of the project (rules 11). Each track says what it is and
  // carries the deepest effect; the stage only moves while a matching track actually plays.
  if (t.lowDominant) {
    s.liveKind = 2;
    s.kickDuckDb = 3;
    p.reasons.push_back("Linked to the drums: while a drum track's low end hits, this track's range below 150 Hz steps aside by up to 3 dB for the length of the hit.");
  } else if (t.vocalLike >= .6f) {
    s.liveKind = 1;
    s.leadRideDb = 3;
    p.reasons.push_back("Linked to the music: the voice follows the level of the other tracks by up to 3 dB, so it stays in front in loud sections and does not stick out in quiet ones.");
  } else {
    s.liveKind = t.percussive ? 3.f : 0.f;
    s.voiceDuckDb = t.percussive ? 1.f : 2.5f;
    p.reasons.push_back("Linked to the lead voice: while a voice track sings, this track dips by up to " + number(s.voiceDuckDb) +
                        " dB around 2.5 kHz, where the words are understood.");
  }
  // Unmasking (rules 12): every track publishes ten band levels. A track dips a band by up to this
  // depth while a track of higher priority is active there and this track covers it.
  {
    const Part part = partFor(f, ctx.trackName, ctx.role, ctx.kind);
    s.livePriority = partPriority(part);
    // A track that measures as a voice keeps the lead's priority unless it is named a backing voice.
    if (t.vocalLike >= .6f && part != Part::BackingVocal)
      s.livePriority = 4;
    s.unmaskDb = s.livePriority >= 4 ? 0.f : s.livePriority >= 3 ? 1.5f : s.livePriority >= 2 ? 2.5f : s.livePriority >= 1 ? 3.f : limits::maxUnmaskDb;
    if (s.unmaskDb > 0)
      p.reasons.push_back(std::string("Linked across the spectrum as ") + partName(part) + ": in each of ten bands this track dips by up to " +
                          number(s.unmaskDb) + " dB while a more important track needs that band and this one covers it.");
  }
  // Sections (rules 15). The tracks of a project learn the energy of the song over its timeline
  // while it plays. An accompanying, sustained or harmonic track then supports the full sections:
  // up to 0.8 dB more level and, when it is a stereo source, up to 10 % more width. Every room
  // opens by up to 30 % in sparse sections and closes by as much in full ones.
  if (s.livePriority == 1 && !t.percussive && !t.lowDominant) {
    s.sectionDb = .8f;
    s.sectionWidth = f.sideRatio > .05f && f.correlation > .3f ? .1f : 0.f;
    p.reasons.push_back(std::string("Follows the sections of the song: up to 0.8 dB fuller") + (s.sectionWidth > 0 ? " and 10 % wider" : "") +
                        " where the song is at its fullest; nothing changes until the song has played for half a minute.");
  }
  if (s.space > .001f)
    s.sectionSpace = .3f;
  adapt(p, f, true, hostTempo, ctx.kind == MixKind::Unset ? -1 : (t.vocalLike >= .6f ? 1 : 0));
  matchReference(p, f, ctx.reference);
  // Rules 16.
  if (t.vocalLike >= .6f && f.activity < .92f) {
    s.breathDb = 6;
    p.reasons.push_back("Breaths between the phrases are lowered by up to 6 dB (never removed): only quiet, noise-like sound that lasts longer than a consonant.");
  }
  if (t.percussive && !t.lowDominant && s.transientAttack > .01f) {
    s.hitAware = 1;
    p.reasons.push_back("The attack emphasis acts on the drum hits only: while a hit is carried by what lies above 6 kHz it is a cymbal, and is left as it is.");
  }
  if (t.lowDominant)
    for (size_t k = 0; k < 2; ++k)
      if (f.hotDb[k] >= 3 && f.hotHz[k] >= 35 && f.hotHz[k] <= 260) {
        s.noteHz[k] = f.hotHz[k];
        s.noteDb[k] = -std::min(limits::maxNoteCutDb, .6f * f.hotDb[k]);
        p.reasons.push_back("The note near " + number(f.hotHz[k], 0) + " Hz sounds " + number(f.hotDb[k]) + " dB louder than the other notes whenever it is played: " +
                            number(s.noteDb[k]) + " dB in a narrow band there evens the line out.");
      }
  p.reasons.push_back("Character: " + describe(f, ctx.kind) + ".");
  return p;
}
// ------------------------------------------------------------------ master to tracks (rules 16)
// Half of each tonal cut Auto Master decided for the whole mix, laid over the ten live bands.
// When Auto Mixer instances are present they take this half on the tracks that cause it, and Auto
// Master keeps the other half (`delegated`), so nothing is corrected twice.
inline std::array<float, liveBands> masterRequest(const Settings &s) {
  std::array<float, liveBands> out{};
  for (int b = 0; b < liveBands; ++b) {
    const float hz = float(liveBandHz(b));
    float cut = 0;
    if (s.lowDb < 0 && hz < s.lowHz * 1.1f)
      cut = std::max(cut, -s.lowDb);
    if (s.bodyDb < 0 && hz > s.bodyHz / 1.7f && hz < s.bodyHz * 1.7f)
      cut = std::max(cut, -s.bodyDb);
    if (s.highDb < 0 && hz > s.highHz * .7f)
      cut = std::max(cut, -s.highDb);
    out[size_t(b)] = std::min(limits::maxMasterTrimDb, .5f * cut);
  }
  return out;
}
inline Settings delegated(Settings s) {
  if (s.lowDb < 0)
    s.lowDb *= .5f;
  if (s.bodyDb < 0)
    s.bodyDb *= .5f;
  if (s.highDb < 0)
    s.highDb *= .5f;
  return s;
}
// ------------------------------------------------------------------ kind of music (rules 13)
// What counts as "too much bass" or "too dark" depends on the music. The kind is read from the
// measurements and only moves the limits inside which the tone is left alone.
enum class Kind : int { General = 0, Acoustic, Electronic, Dense, Orchestral };
struct ToneLimits {
  const char *name;
  float lowHeavy, lowThin; // share of the energy below 120 Hz, dB: above / below this the low end is corrected
  float dark, bright;      // spectral slope, dB per octave: below / above this the treble is corrected
};
inline Kind musicKind(const Features &f) {
  const Traits t = traits(f);
  if (f.lra > 14 && f.crest > 14 && f.transientDensity < 1.5f)
    return Kind::Orchestral; // wide dynamics, few onsets
  if (t.lowRatio > -9 && f.transientDensity >= 2 && f.crest < 13 && f.tempoStrength > .4f)
    return Kind::Electronic; // a strong low end under a steady beat
  if (t.lowRatio < -16 && f.crest > 13 && f.transientDensity < 3)
    return Kind::Acoustic; // light low end, open dynamics
  if (t.density >= .7f && f.crest < 11 && t.brightness > -10)
    return Kind::Dense; // a full, bright, compressed band sound
  return Kind::General;
}
inline ToneLimits toneLimits(Kind k) {
  switch (k) {
  case Kind::Acoustic: return {"acoustic music", -8, -28, -8, -2};
  case Kind::Electronic: return {"beat-driven music with a strong low end", -4, -20, -7, -1.5f};
  case Kind::Dense: return {"a dense band sound", -7, -24, -7, -1.5f};
  case Kind::Orchestral: return {"orchestral or film music", -8, -30, -8.5f, -2};
  default: return {"song-based music", -6, -24, -7, -2};
  }
}
// ------------------------------------------------------------------ a group of tracks, or the whole song (rules 18)
// An Auto Mixer on a bus hears the sum of several tracks. How those tracks cover and crowd each
// other (a bass that is fine alone and too much once the drums play) is in that sum, and the sum is
// what is decided from: nothing here assumes a single instrument or a single voice, and nothing is
// claimed about tracks that do not arrive here. A group of voices or of instruments is cleared of
// what builds up between its tracks and held together; the whole song is balanced in tone, held
// together gently and left with headroom. Its loudness is left to Auto Master.
inline Plan decideBus(const Features &f, const Context &ctx) {
  Plan p;
  p.coverageSeconds = float(f.activeSeconds);
  p.confidence = confidenceFor(f);
  auto &s = p.settings;
  const bool song = ctx.scope == MixScope::Song, voices = !song && ctx.kind == MixKind::Vocal;
  const Traits t = traits(f);
  p.reasons.push_back(std::string(song ? "Mixing the whole song" : voices ? "Mixing a group of voices" : "Mixing a group of instruments") +
                      ": decided from the sum that arrives on this bus, where the tracks meet. What each track needs by itself is left to the Auto Mixer on that track" +
                      (song ? ", and the loudness to Auto Master." : "."));
  // Level: a bus is not brought to a loudness; it only keeps room above its peaks.
  const float keep = song ? limits::trackHeadroomDb : 3;
  s.gainDb = std::clamp(-keep - f.truePeak, limits::minGainDb, 0.f);
  if (s.gainDb < -.05f) {
    p.limited = true;
    p.reasons.push_back("The sum peaks at " + number(f.truePeak) + " dBTP: " + number(s.gainDb) + " dB of gain keeps " + number(keep, 0) + " dB of headroom" +
                        (song ? " for Auto Master." : " on the bus."));
  }
  s.hpf = voices ? std::clamp(lowestActiveHz(f) * .7f, 20.f, 90.f) : 20.f;
  if (s.hpf > 30)
    p.reasons.push_back("Nothing of the voices lies below " + number(lowestActiveHz(f), 0) + " Hz: filtered below " + number(s.hpf, 0) + " Hz.");
  // Tone of the sum. The limits are those the master uses for the kind of music; a bus is moved
  // by a third of what lies beyond them, at most 2.5 dB.
  if (!voices) {
    const ToneLimits tone = toneLimits(musicKind(f));
    const float tilt = tiltDbPerOctave(f);
    if (tilt < tone.dark) {
      s.highDb = std::min(limits::maxTrackCutDb, (tone.dark - tilt) * .35f);
      p.reasons.push_back("Together the tracks are dark (slope " + number(tilt) + " dB per octave): +" + number(s.highDb) + " dB above 6 kHz.");
    } else if (tilt > tone.bright) {
      s.highDb = -std::min(limits::maxTrackCutDb, (tilt - tone.bright) * .35f);
      p.reasons.push_back("Together the tracks are bright (slope " + number(tilt) + " dB per octave): " + number(s.highDb) + " dB above 6 kHz.");
    }
    if (t.lowRatio > tone.lowHeavy) {
      s.lowDb = -std::min(limits::maxTrackCutDb, (t.lowRatio - tone.lowHeavy) / 5);
      p.reasons.push_back("Together the tracks are heavy in the low end (" + number(t.lowRatio, 0) + " dB): " + number(s.lowDb) + " dB below 180 Hz.");
    } else if (song && t.lowRatio < tone.lowThin) {
      s.lowDb = std::min(limits::maxTrackCutDb, (tone.lowThin - t.lowRatio) / 5);
      p.reasons.push_back("The song is thin in the low end (" + number(t.lowRatio, 0) + " dB): +" + number(s.lowDb) + " dB below 180 Hz.");
    }
  }
  // Where the tracks overlap: the low mids fill up first when several sources play together.
  const float excess = lowMidExcessDb(f);
  if (excess > 5) {
    s.bodyDb = -std::min(limits::maxTrackCutDb, excess / 4);
    s.bodyHz = 300;
    p.reasons.push_back("Where the tracks overlap, between 200 and 500 Hz, the sum is " + number(excess, 0) + " dB too full: eased by " + number(s.bodyDb) + " dB near 300 Hz.");
  }
  if (voices) {
    const float sib = sibilanceRatio(f);
    if (sib > .12f) {
      s.deess = std::clamp((sib - .12f) * 3, 0.f, .5f);
      p.reasons.push_back("The voices together are sibilant: de-essing at " + number(100 * s.deess, 0) + " % on the group.");
    }
  }
  // Held together: one gentle compressor over the sum. The more open the sum, the more it does.
  s.ratio = std::clamp(1.15f + std::max(0.f, f.crest - 9) * .07f, 1.15f, voices ? 2.f : 1.7f);
  s.threshold = f.peak + s.gainDb - (voices ? 10 : 8);
  s.attack = voices ? 15.f : 30.f;
  s.release = voices ? 120.f : 180.f;
  p.reasons.push_back("Held together: compression " + number(s.ratio, 2) + ":1 from " + number(s.threshold) + " dB (crest " + number(f.crest, 0) +
                      " dB), slow enough to let the attacks through.");
  // Image.
  if (f.correlation < 0) {
    s.width = .9f;
    p.reasons.push_back("Left and right work against each other (correlation " + number(f.correlation, 2) + "): the image is narrowed by 10 %.");
  }
  if (!voices && (song || t.monoUnsafe)) {
    s.lowMono = true;
    p.reasons.push_back(t.monoUnsafe ? "Kept the low end mono: low-frequency correlation measured " + number(f.lowCorrelation, 2) + "."
                                     : std::string("Kept the low end of the song mono, so that it holds on any system."));
  }
  adapt(p, f, false, ctx.hostTempo);
  // A kick and a bass in one sum: each is fine alone, together they pile up below 120 Hz. A band
  // there gives way only while both hit; the sustained low end keeps its level.
  if (!voices && f.transientDensity >= 1 && t.lowRatio > -14) {
    const size_t slot = size_t(std::min_element(s.dynamicDepth.begin(), s.dynamicDepth.begin() + 3) - s.dynamicDepth.begin());
    if (s.dynamicDepth[slot] <= 0) {
      s.dynamicHz[slot] = 90;
      s.dynamicQ[slot] = 1;
      s.dynamicDepth[slot] = std::clamp(1.5f + (t.lowRatio + 14) * .25f, 1.5f, 3.f);
      s.dynamicThreshold[slot] = -8;
      p.reasons.push_back("Low end shared by the drums and the bass (" + number(t.lowRatio, 0) + " dB of the sum, " + number(f.transientDensity, 1) +
                          " onsets per second): up to " + number(s.dynamicDepth[slot]) + " dB gives way near 90 Hz only while they hit together.");
    }
  }
  matchReference(p, f, ctx.reference);
  return p;
}
// ------------------------------------------------------------------ master
struct LoudnessGoal {
  float lufs = -14, ceiling = limits::masterCeilingDbTP, limiterBudgetDb = 3;
  float maxRatio = 1.8f;
  std::vector<std::string> reasons;
};
// Delivery constraints (rules 6). Typical values for each destination; normalisation practice
// changes, so they are documented constraints the user chose, never guarantees.
struct DeliveryRule {
  float lufs, ceiling, maxRatio;
  const char *note;
};
inline DeliveryRule deliveryRule(Profile p, float customLufs, float customCeiling) {
  switch (p) {
  case Profile::Streaming: return {-14, -1, 1.8f, "typical streaming normalisation (-14 LUFS, -1 dBTP)"};
  case Profile::Video: return {-14, -1, 1.8f, "typical video-platform normalisation (-14 LUFS, -1 dBTP)"};
  case Profile::Apple: return {-16, -1, 1.8f, "Apple Music-oriented preparation (-16 LUFS, -1 dBTP)"};
  case Profile::Club: return {-8, -.3f, 2.2f, "club playback (-8 LUFS, -0.3 dBTP, no normalisation expected)"};
  case Profile::Radio: return {-11, -1, 2.f, "radio-style loudness (-11 LUFS, -1 dBTP)"};
  case Profile::Acoustic: return {-18, -2, 1.2f, "dynamic acoustic music (-18 LUFS, -2 dBTP, compression at or below 1.2:1)"};
  case Profile::Classical: return {-23, -3, 1.f, "classical / orchestral (-23 LUFS, -3 dBTP, no compression)"};
  case Profile::Broadcast: return {-24, -2, 1.3f, "film and broadcast delivery (-24 LUFS, -2 dBTP, EBU R128 / ATSC A/85 style)"};
  case Profile::ShortForm: return {-14, -1, 2.f, "short-form social content (-14 LUFS, -1 dBTP)"};
  case Profile::Custom:
    return {std::clamp(customLufs, -30.f, -5.f), std::clamp(customCeiling, -3.f, 0.f), 1.8f, "the custom targets you entered"};
  default: return {-14, -1, 1.8f, ""};
  }
}
// The loudness goal is derived from the material, bounded to -18..-9 LUFS. A delivery profile or
// reference recording replaces the derived figure with a chosen one, still subject to the
// quality limits (8 dB maximum increase, limiter budget).
inline LoudnessGoal loudnessGoal(const Features &f, const Context &ctx = {}) {
  LoudnessGoal g;
  const float dens = density(f);
  const float dynamicScore = unitRange(f.crest, 12, 20) * .45f + unitRange(f.levelSpread, 10, 22) * .3f +
                             unitRange(f.lra, 8, 20) * .25f;
  const float denseScore = (1 - unitRange(f.crest, 6, 12)) * .5f + unitRange(dens, .5f, .9f) * .3f +
                           unitRange(f.tempoStrength, 0, .6f) * .2f;
  float target = -14 - 4 * dynamicScore + 3 * denseScore;
  target = std::clamp(target, -18.f, -9.f);
  g.reasons.push_back("Loudness goal " + number(target) + " LUFS from a " + number(f.crest, 0) +
                      " dB crest factor, " + number(f.levelSpread, 0) + " dB level spread, " +
                      number(f.lra, 0) + " LU loudness range and " + number(dens, 2) + " spectral density.");
  if (ctx.profile != Profile::Auto) {
    const DeliveryRule rule = deliveryRule(ctx.profile, ctx.customLufs, ctx.customCeiling);
    target = rule.lufs;
    g.ceiling = rule.ceiling;
    g.maxRatio = rule.maxRatio;
    g.reasons.push_back(std::string("Delivery profile ") + profileName(ctx.profile) + ": " + rule.note + ".");
  } else if (ctx.reference.valid) {
    target = std::clamp(ctx.reference.lufs, -24.f, -6.f);
    g.reasons.push_back("Loudness goal follows the reference recording (" + number(ctx.reference.lufs) + " LUFS).");
  }
  switch (ctx.style) {
  case Style::Loud: target += 2; g.reasons.push_back("Style Loud: goal raised 2 LU within the quality limits."); break;
  case Style::Dynamic: target -= 2; g.reasons.push_back("Style Dynamic: goal lowered 2 LU to keep the dynamics."); break;
  case Style::Transparent: target -= 1; break;
  default: break;
  }
  if (f.lufs > target && ctx.profile == Profile::Auto && !ctx.reference.valid) {
    target = std::max(target, f.lufs - 1.5f);
    g.reasons.push_back("The mix already measures " + number(f.lufs) +
                        " LUFS; it is not turned down by more than 1.5 dB.");
  }
  // A very quiet mix is brought all the way up (rules 10): the increase is limited only where the
  // noise floor would come up with it (floor after the gain kept under -48 dBFS), and to 20 dB.
  const float noiseRoom = f.noiseFloor > -99 ? -48 - f.noiseFloor : 20.f;
  const float maxIncrease = std::clamp(noiseRoom, 8.f, 20.f);
  if (target > f.lufs + maxIncrease) {
    target = f.lufs + maxIncrease;
    g.reasons.push_back("Loudness increase limited to " + number(maxIncrease, 0) + " dB to protect the source quality.");
  }
  g.lufs = target;
  g.limiterBudgetDb = std::clamp(1.5f + (f.crest - 8) * .4f, 1.5f, 6.f);
  if (ctx.style == Style::Loud)
    g.limiterBudgetDb = std::min(6.f, g.limiterBudgetDb + 1.5f);
  if (ctx.style == Style::Dynamic || ctx.style == Style::Transparent)
    g.limiterBudgetDb = std::max(1.5f, g.limiterBudgetDb - 1);
  return g;
}
inline Plan decideMaster(const Features &f, const Context &ctx = {}) {
  if (!f.valid || f.lufs < -65)
    return invalidPlan(f);
  const float hostTempo = ctx.hostTempo;
  Plan p;
  p.coverageSeconds = float(f.activeSeconds);
  p.confidence = confidenceFor(f);
  auto &s = p.settings;
  const Traits t = traits(f);
  const LoudnessGoal g = loudnessGoal(f, ctx);
  const float dens = density(f);
  s.target = g.lufs;
  s.ceiling = g.ceiling;
  s.lowMono = true;
  p.reasons = g.reasons;
  const bool chosenTarget = ctx.profile != Profile::Auto || ctx.reference.valid || ctx.style != Style::Auto;
  if (f.crest < 8 && f.lufs > -11 && f.truePeak > -1.5f && !chosenTarget) {
    p.reasons.push_back("Already loud and dense (" + number(f.lufs) + " LUFS, crest " +
                        number(f.crest) + " dB): only true-peak safety is applied, avoiding double processing.");
    adapt(p, f, false, hostTempo);
    return p;
  }
  s.gainDb = std::clamp(g.lufs - f.lufs, -12.f, limits::maxGainDb);
  float predictedReduction = f.truePeak + s.gainDb - s.ceiling;
  // Peaks that would overrun the limiter are first taken up by the stages built for it (rules 10):
  // soft clipping ahead of the limiter (about 1.5 dB) and firmer band compression (up to 2 dB).
  // Only what still remains lowers the drive.
  float absorbRatio = 0;
  if (predictedReduction > g.limiterBudgetDb && g.maxRatio > 1.25f && ctx.style != Style::Dynamic && ctx.style != Style::Transparent) {
    const float over = predictedReduction - g.limiterBudgetDb;
    const float clipPart = std::min(over, 1.5f);
    absorbRatio = std::min(2.f, over - clipPart);
    s.softClip = true;
    predictedReduction -= clipPart + absorbRatio;
    p.reasons.push_back("The peaks would overrun the limiter by " + number(over) + " dB: soft clipping" +
                        (absorbRatio > .05f ? " and firmer band compression take up " : " takes up ") + number(clipPart + absorbRatio) + " dB of it ahead of the limiter.");
  }
  if (predictedReduction > g.limiterBudgetDb) {
    s.gainDb -= predictedReduction - g.limiterBudgetDb;
    p.limited = true;
    p.reasons.push_back("Drive capped: " + number(predictedReduction) +
                        " dB of predicted limiting exceeded the " + number(g.limiterBudgetDb) +
                        " dB budget for this transient character; the achieved loudness will be reported.");
  }
  p.reasons.push_back("Set gain " + number(s.gainDb) + " dB from measured " + number(f.lufs) + " LUFS.");
  const float tilt = tiltDbPerOctave(f);
  // The limits of "dark", "bright", "thin" and "heavy" follow the kind of music (rules 13).
  const Kind kind = musicKind(f);
  const ToneLimits tone = toneLimits(kind);
  if (kind != Kind::General)
    p.reasons.push_back(std::string("Heard as ") + tone.name + ": the tone is left alone between " + number(tone.lowThin, 0) + " and " + number(tone.lowHeavy, 0) +
                        " dB of low-end share and between " + number(tone.dark) + " and " + number(tone.bright) + " dB per octave of slope.");
  if (tilt < tone.dark) {
    s.highDb = std::min(4.f, (tone.dark - tilt) * .5f);
    p.reasons.push_back("Spectral slope " + number(tilt) + " dB/oct is unusually dark: +" +
                        number(s.highDb) + " dB above 6 kHz.");
    // Part of a treble lift goes to the sides only: air opens the image there, while in the
    // centre it would sharpen the voice (rules 13). Only for an image that is wide and mono-safe.
    if (s.highDb >= 1 && f.correlation > .3f && f.sideRatio > .03f && f.sideRatio < .5f) {
      s.sideHighDb = std::min(2.f, .5f * s.highDb);
      s.highDb *= .75f;
      p.reasons.push_back("Of that, " + number(s.highDb) + " dB is applied to everything and a further " + number(s.sideHighDb) +
                          " dB to the sides only, so the centre does not turn sharp.");
    }
  } else if (tilt > tone.bright) {
    s.highDb = -std::min(4.f, (tilt - tone.bright) * .5f);
    p.reasons.push_back("Spectral slope " + number(tilt) + " dB/oct is unusually bright: " +
                        number(s.highDb) + " dB above 6 kHz.");
  }
  const float excess = lowMidExcessDb(f);
  if (excess > 6) {
    s.bodyDb = -std::min(4.f, excess / 5);
    s.bodyHz = 300;
    p.reasons.push_back("Eased a " + number(excess, 0) + " dB low-mid excess by " + number(s.bodyDb) + " dB near 300 Hz.");
  }
  if (t.lowRatio < tone.lowThin) {
    s.lowDb = std::min(4.f, (tone.lowThin - t.lowRatio) / 4);
    p.reasons.push_back("Low end measured thin (" + number(t.lowRatio, 0) + " dB): +" + number(s.lowDb) + " dB below 180 Hz.");
  } else if (t.lowRatio > tone.lowHeavy) {
    s.lowDb = -std::min(4.f, (t.lowRatio - tone.lowHeavy) / 4);
    p.reasons.push_back("Low end measured heavy (" + number(t.lowRatio, 0) + " dB): " + number(s.lowDb) + " dB below 180 Hz.");
  }
  s.ratio = std::clamp(1.f + std::max(0.f, f.crest - 11) * .1f, 1.f, g.maxRatio);
  if (absorbRatio > .05f)
    s.ratio = std::clamp(std::max(s.ratio, 1.3f) + absorbRatio * .25f, 1.f, g.maxRatio + .4f);
  if (f.lra > 12 && absorbRatio <= .05f) {
    s.ratio = std::min(s.ratio, 1.2f);
    p.reasons.push_back("Loudness range of " + number(f.lra, 0) +
                        " LU shows expressive dynamics: compression is kept at or below 1.2:1.");
  }
  s.threshold = s.ratio > 1.1f ? f.peak + s.gainDb - 7 : 0;
  s.attack = 20;
  s.release = 180;
  // Rules 7: a signal on the sidechain input means the host routed something to duck under. Drums
  // are never ducked; a lead voice is ducked gently, everything else by up to 6 dB.
  if (f.sidechainDb > -50 && ctx.role != Role::Drums) {
    s.sidechain = 1;
    s.scAmount = 1;
    s.scDepth = ctx.role == Role::Vocal ? 3.f : 6.f;
    s.ratio = std::max(s.ratio, 2.f);
    if (s.threshold == 0 || s.threshold > f.peak + s.gainDb - 12)
      s.threshold = f.peak + s.gainDb - 12;
    p.reasons.push_back("A sidechain signal is present (" + number(f.sidechainDb, 0) +
                        " dBFS): the compressor is keyed from it and ducks this track by up to " +
                        number(s.scDepth, 0) + " dB while it plays.");
  }
  // Crossovers follow the spectral valleys between the bass and low mids and between the mids and
  // the presence region, quantised to the analysis bands for stability.
  s.crossLow = valleyHz(f, 90, 300, 120);
  s.crossHigh = valleyHz(f, 2500, 6500, 4000);
  if (s.ratio > 1.1f)
    p.reasons.push_back("Three-band control at " + number(s.ratio) + ":1 from a " + number(f.crest, 0) +
                        " dB crest factor; crossovers at the measured valleys near " + number(s.crossLow, 0) +
                        " Hz and " + number(s.crossHigh, 0) + " Hz.");
  if (t.lowRatio > -10 && f.levelSpread > 6 && s.ratio > 1.1f) {
    s.lowBandRatio = std::min(2.f, s.ratio + .4f);
    p.reasons.push_back("Stabilised the low end at " + number(s.lowBandRatio) + ":1 (bass carries " +
                        number(t.lowRatio, 0) + " dB of the energy and levels vary by " + number(f.levelSpread, 0) + " dB).");
  }
  if (f.levelSpread > 12 && f.crest > 10 && f.lra <= 12 && g.maxRatio > 1.25f) {
    s.glueRatio = 1.3f;
    p.reasons.push_back("Added slow broadband glue at 1.3:1: section levels vary by " + number(f.levelSpread, 0) +
                        " dB while the loudness range stays moderate (" + number(f.lra, 0) + " LU).");
  }
  if (f.crest >= 12 && tilt < -5 && f.clipRuns < 20 && ctx.profile != Profile::Classical) {
    s.saturationDb = 1;
    p.reasons.push_back("Added 1 dB of harmonic saturation: a dynamic, dark mix (slope " + number(tilt) + " dB/oct).");
  }
  if (std::abs(f.balanceDb) > 1) {
    const BalanceFix b = balanceFix(f.balanceDb, 1, 4);
    s.pan = b.pan;
    s.gainDb = std::min(limits::maxGainDb, s.gainDb + b.makeupDb);
    p.reasons.push_back(std::string("The mix leans ") + (f.balanceDb > 0 ? "left" : "right") + " by " + number(std::abs(f.balanceDb)) +
                        " dB: the louder side is turned down by " + number(b.correctedDb) + " dB so the image sits in the centre.");
  }
  if (f.correlation < 0) {
    s.width = .85f;
    p.reasons.push_back("Narrowed the image because correlation measured " + number(f.correlation, 2) + ".");
  } else if (f.correlation > .85f && f.sideRatio < .04f && t.mixLike) {
    s.highWidth = 1.1f;
    p.reasons.push_back("Opened the image above 2 kHz by 10%: the mix is narrow (side/mid " + number(f.sideRatio, 2) +
                        ") yet fully mono-compatible (correlation " + number(f.correlation, 2) + ").");
  }
  if (t.monoUnsafe)
    p.reasons.push_back("Low frequencies are kept mono (low-band correlation " + number(f.lowCorrelation, 2) + ").");
  if (f.crest < 9 && dens >= .6f) {
    s.softClip = true;
    p.reasons.push_back("Enabled soft clipping ahead of the limiter: dense material (crest " + number(f.crest, 0) +
                        " dB) tolerates it and it spares the limiter.");
  }
  adapt(p, f, false, hostTempo);
  matchReference(p, f, ctx.reference);
  // Styles alter constrained targets (rules 6); each change is bounded and explained.
  switch (ctx.style) {
  case Style::Transparent:
    s.lowDb *= .5f;
    s.highDb *= .5f;
    s.bodyDb *= .5f;
    s.sideHighDb *= .5f;
    s.saturationDb = 0;
    s.ratio = std::min(s.ratio, 1.2f);
    s.glueRatio = 1;
    s.highWidth = 1;
    p.reasons.push_back("Style Transparent: tonal corrections halved, no harmonics or glue, compression at or below 1.2:1.");
    break;
  case Style::Warm:
    s.lowDb = std::clamp(s.lowDb + 1, -6.f, 6.f);
    s.highDb = std::clamp(s.highDb - .5f, -8.f, 8.f);
    s.saturationDb = std::min(limits::maxSaturationDb, s.saturationDb + 1);
    p.reasons.push_back("Style Warm: +1 dB below 180 Hz, -0.5 dB above 6 kHz, +1 dB of harmonics.");
    break;
  case Style::Punchy:
    s.transientAttack = std::clamp(s.transientAttack + 2, 0.f, limits::maxTransientDb);
    s.attack = 30;
    s.ratio = std::min(g.maxRatio, s.ratio + .2f);
    if (s.threshold == 0)
      s.threshold = f.peak + s.gainDb - 7;
    s.softClip = true;
    p.reasons.push_back("Style Punchy: +2 dB attack emphasis, slower 30 ms attack, slightly firmer control and soft clipping.");
    break;
  case Style::Wide:
    if (f.correlation > .5f) {
      s.highWidth = std::clamp(s.highWidth + .1f, 1.f, 1.2f);
      s.width = std::min(1.15f, s.width + .1f);
      p.reasons.push_back("Style Wide: image widened by 10 % and the side above 2 kHz by a further 10 %, within mono compatibility.");
    } else
      p.reasons.push_back("Style Wide not applied: correlation " + number(f.correlation, 2) + " leaves no safe room to widen.");
    break;
  case Style::Dynamic:
    s.ratio = std::min(s.ratio, 1.15f);
    s.glueRatio = 1;
    s.lowBandRatio = std::min(s.lowBandRatio, 1.3f);
    s.softClip = false;
    p.reasons.push_back("Style Dynamic: compression at or below 1.15:1, no glue, no soft clipping.");
    break;
  case Style::Loud:
    s.softClip = true;
    s.ratio = std::min(g.maxRatio, s.ratio + .2f);
    if (s.threshold == 0)
      s.threshold = f.peak + s.gainDb - 7;
    p.reasons.push_back("Style Loud: soft clipping on and firmer control ahead of the raised goal.");
    break;
  default:
    break;
  }
  p.reasons.push_back("Ceiling " + number(s.ceiling) + " dBTP with 4x oversampled lookahead limiting.");
  return p;
}
// Tempo-only convenience overloads (tests, file analysis without a chosen context).
inline Plan decideTrack(const Features &f, float hostTempo) {
  Context c;
  c.hostTempo = hostTempo;
  return decideTrack(f, c);
}
inline Plan decideMaster(const Features &f, float hostTempo) {
  Context c;
  c.hostTempo = hostTempo;
  return decideMaster(f, c);
}
// ------------------------------------------------------------------ control layer
// Transforms the automatic plan into the effective settings. With neutral controls the result
// equals the input exactly (verified by tests). Every mapping is bounded by the field ranges.
inline Settings applyControls(const Settings &base, const Controls &c, const Features &f, bool master) {
  Settings s = base;
  const float k = std::clamp(c.intensity, 0.f, 2.f);
  auto scale = [&](float &v) { v *= k; };
  auto scaleAbove = [&](float &v, float floor, float cap) { v = std::clamp(floor + (v - floor) * k, floor, cap); };
  if (k != 1) {
    scale(s.lowDb);
    scale(s.midDb);
    scale(s.highDb);
    scale(s.presenceDb);
    scale(s.bodyDb);
    scale(s.airDb);
    for (auto &d : s.dynamicDepth)
      d = std::min(6.f, d * k);
    scaleAbove(s.ratio, 1, 6);
    scaleAbove(s.lowBandRatio, 1, 3);
    scaleAbove(s.glueRatio, 1, 2);
    s.deess = std::min(1.f, s.deess * k);
    s.expandDb = std::min(12.f, s.expandDb * k);
    s.rider = std::min(1.f, s.rider * k);
    s.transientAttack = std::clamp(s.transientAttack * k, -6.f, 6.f);
    s.saturationDb = std::min(limits::maxManualSaturationDb, s.saturationDb * k);
    s.space = std::min(limits::maxManualSpace, s.space * k);
    s.delayMix = std::min(limits::maxManualDelayMix, s.delayMix * k);
    s.width = std::clamp(1 + (s.width - 1) * k, 0.f, 1.5f);
    s.highWidth = std::clamp(1 + (s.highWidth - 1) * k, .8f, 1.3f);
    s.pan = std::clamp(s.pan * k, -1.f, 1.f);
    s.hpf = std::clamp(20 + (s.hpf - 20) * std::min(k, 1.f), 20.f, 250.f);
  }
  s.gainDb = std::clamp(s.gainDb + c.inputDb, limits::minGainDb, 24.f);
  s.width = std::clamp(s.width * (1 + .5f * std::clamp(c.width, -1.f, 1.f)), 0.f, 1.5f);
  s.airDb = std::clamp(s.airDb + 4 * std::clamp(c.air, -1.f, 1.f), -6.f, 6.f);
  if (!master) {
    s.outputDb = std::clamp(c.outputDb, -12.f, 12.f);
    s.presenceDb = std::clamp(s.presenceDb + 3 * std::clamp(c.focus, -1.f, 1.f), -6.f, 6.f);
    const float punch = std::clamp(c.punch, -1.f, 1.f);
    s.transientAttack = std::clamp(s.transientAttack + 4 * punch, -6.f, 6.f);
    s.attack = std::clamp(s.attack * (1 + .5f * punch), 1.f, 80.f);
    const float warmth = std::clamp(c.warmth, -1.f, 1.f);
    s.lowDb = std::clamp(s.lowDb + 3 * warmth, -6.f, 6.f);
    s.saturationDb = std::clamp(s.saturationDb + 2 * std::max(0.f, warmth), 0.f, limits::maxManualSaturationDb);
    const float room = std::clamp(c.reverb, -1.f, 1.f);
    if (room != 0) {
      if (s.space <= 0 && room > 0) {
        s.spaceDecay = .5f;
        s.duckDb = std::max(s.duckDb, 6.f);
      }
      s.space = std::clamp(s.space + .25f * room, 0.f, limits::maxManualSpace);
    }
    // De-ess (rules 17): down to none of the automatic amount, or up to twice of it plus a quarter
    // of the range, so the knob also acts on a voice the analysis found no excess in.
    const float ess = std::clamp(c.deess, -1.f, 1.f);
    if (ess != 0)
      s.deess = std::clamp(s.deess * (1 + ess) + .25f * std::max(0.f, ess), 0.f, 1.f);
    const float echo = std::clamp(c.delay, -1.f, 1.f);
    if (echo != 0) {
      if (s.delayMs <= 0 && echo > 0) {
        const float bpm = f.tempo >= 40 && f.tempo <= 240 ? f.tempo : 120.f;
        s.delayMs = std::clamp(30000.f / bpm, 150.f, 600.f);
        s.delayFeedback = .25f;
        s.duckDb = std::max(s.duckDb, 6.f);
      }
      s.delayMix = std::clamp(s.delayMix + .2f * echo, 0.f, limits::maxManualDelayMix);
    }
  } else {
    s.outputDb = std::clamp(c.outputDb, -12.f, 0.f);
    s.gainDb = std::clamp(s.gainDb + std::clamp(c.loud, -6.f, 6.f), limits::minGainDb, 24.f);
    s.lowDb = std::clamp(s.lowDb + std::clamp(c.low, -6.f, 6.f), -6.f, 6.f);
    s.midDb = std::clamp(s.midDb + std::clamp(c.mid, -6.f, 6.f), -6.f, 6.f);
    if (std::abs(c.mid) > .01f)
      s.midHz = std::clamp(c.midHz, 100.f, 8000.f);
    s.highDb = std::clamp(s.highDb + std::clamp(c.high, -8.f, 8.f), -8.f, 8.f);
    s.presenceDb = std::clamp(s.presenceDb + 4 * std::clamp(c.presence, -1.f, 1.f), -6.f, 6.f);
    s.bodyDb = std::clamp(s.bodyDb + 4 * std::clamp(c.body, -1.f, 1.f), -6.f, 6.f);
    s.dynamicDepth[3] = std::clamp(s.dynamicDepth[3] + 6 * std::clamp(c.calm, 0.f, 1.f), 0.f, 6.f);
    const float dyn = std::clamp(c.dynamics, -1.f, 1.f);
    if (dyn != 0) {
      s.ratio = std::clamp(1 + (s.ratio - 1) * (1 + dyn) + std::max(0.f, dyn) * .4f, 1.f, 6.f);
      s.glueRatio = std::clamp(1 + (s.glueRatio - 1) * (1 + dyn) + std::max(0.f, dyn) * .3f, 1.f, 2.f);
      s.lowBandRatio = std::clamp(1 + (s.lowBandRatio - 1) * (1 + dyn), 1.f, 3.f);
      if (s.ratio > 1.05f && s.threshold == 0)
        s.threshold = std::clamp(f.valid ? f.peak + s.gainDb - 7 : -12.f, -48.f, 0.f);
    }
    s.bandRatio = {std::clamp(c.lowComp, 0.f, 2.f), std::clamp(c.midComp, 0.f, 2.f), std::clamp(c.highComp, 0.f, 2.f)};
    s.saturationDb = std::clamp(s.saturationDb + 3 * std::clamp(c.thick, 0.f, 1.f), 0.f, limits::maxManualSaturationDb);
    if (c.monoBass == int(Tri::On))
      s.lowMono = true;
    else if (c.monoBass == int(Tri::Off))
      s.lowMono = false;
    s.truePeak = c.truePeak;
    s.limiterOn = c.limiter;
    if (c.softClipOn)
      s.softClip = true;
  }
  if (c.dcFilter)
    s.dcFilter = true;
  s.ditherBits = master ? (c.dither == 1 ? 16.f : c.dither == 2 ? 24.f : 0.f) : 0.f;
  return s;
}
// ------------------------------------------------------------------ whole-song session
inline float leadScore(const Features &f, MixKind kind = MixKind::Unset) {
  if (!f.valid || kind == MixKind::Instrument)
    return 0;
  const Traits t = traitsFor(f, Role::Auto, kind);
  if (t.lowDominant || f.transientDensity >= 3)
    return 0; // a bass or a drum kit is never the lead voice
  return .7f * t.vocalLike + .2f * (t.centred ? 1.f : 0.f) + .1f * unitRange(f.activity, .3f, .9f);
}
struct SessionTrack {
  std::string id, name;
  Features features;
  Plan plan;
  Role role = Role::Auto; // the role the user chose on that track
  MixKind kind = MixKind::Unset; // vocal or instrument mixing chosen on that track (rules 17)
};
// Deterministic cross-track balance. Returns one plan per input track (same order). Each output
// starts from the track's own committed settings and applies bounded session corrections.
inline std::vector<Plan> balanceSession(const std::vector<SessionTrack> &tracks) {
  const size_t n = tracks.size();
  std::vector<Plan> out(n);
  for (size_t i = 0; i < n; ++i) {
    out[i].settings = tracks[i].plan.settings;
    out[i].fromSession = true;
    out[i].confidence = tracks[i].plan.confidence;
    out[i].coverageSeconds = tracks[i].plan.coverageSeconds;
  }
  if (n < 2)
    return out;
  // 1. Parts and the lead. A track named or declared as the lead voice is the lead; otherwise the
  //    lead is inferred from the measurements and needs a clear margin.
  std::vector<Part> part(n, Part::Unknown);
  std::vector<Traits> tr(n);
  std::vector<float> post(n, -100);
  for (size_t i = 0; i < n; ++i) {
    part[i] = partFor(tracks[i].features, tracks[i].name, tracks[i].role, tracks[i].kind);
    tr[i] = traitsFor(tracks[i].features, Role::Auto, tracks[i].kind);
    post[i] = tracks[i].features.lufs + out[i].settings.gainDb;
  }
  int lead = -1;
  float bestScore = -1;
  for (size_t i = 0; i < n; ++i) {
    if (!tracks[i].features.valid || part[i] != Part::LeadVocal)
      continue;
    const bool declared = tracks[i].kind != MixKind::Instrument &&
                          (tracks[i].kind == MixKind::Vocal || tracks[i].role == Role::Vocal || partFromName(tracks[i].name) == Part::LeadVocal);
    const float score = (declared ? 1.f : 0.f) + leadScore(tracks[i].features, tracks[i].kind);
    if ((declared || leadScore(tracks[i].features, tracks[i].kind) > .55f) && score > bestScore) {
      bestScore = score;
      lead = int(i);
    }
  }
  if (lead < 0) {
    bestScore = .55f;
    for (size_t i = 0; i < n; ++i) {
      const float score = leadScore(tracks[i].features, tracks[i].kind);
      if (tracks[i].features.valid && (part[i] == Part::Unknown || part[i] == Part::LeadVocal) && score > bestScore) {
        bestScore = score;
        lead = int(i);
      }
    }
  }
  for (size_t i = 0; i < n; ++i) // a second voice next to the lead is not a second lead
    if (int(i) != lead && part[i] == Part::LeadVocal)
      part[i] = Part::BackingVocal;
  if (lead >= 0)
    part[size_t(lead)] = Part::LeadVocal;
  // 1b. Level relations (rules 12). Every part has a place relative to the lead voice. The anchor
  //     is the lead when there is one, otherwise the level at which the tracks agree best. A track
  //     outside its range is moved to half the tolerance inside it; a track inside is left alone.
  {
    float anchor = 0;
    if (lead >= 0)
      anchor = post[size_t(lead)];
    else {
      float sum = 0;
      int count = 0;
      for (size_t i = 0; i < n; ++i)
        if (tracks[i].features.valid) {
          sum += post[i] - partLevel(part[i]).offsetDb;
          ++count;
        }
      anchor = count ? sum / float(count) : 0.f;
    }
    std::vector<float> move(n, 0), moved(n, 0);
    float shortfall = 0;
    for (size_t i = 0; i < n; ++i) {
      if (!tracks[i].features.valid || int(i) == lead)
        continue;
      const PartLevel level = partLevel(part[i]);
      const float error = post[i] - (anchor + level.offsetDb);
      if (std::abs(error) <= level.toleranceDb)
        continue;
      move[i] = std::clamp(-(error - (error > 0 ? .5f : -.5f) * level.toleranceDb), -12.f, 12.f);
      // A lift needs peak headroom on the track; what is missing is taken from all the others.
      const float room = std::max(0.f, -limits::trackHeadroomDb - tracks[i].features.truePeak - out[i].settings.gainDb);
      shortfall = std::max(shortfall, std::min(6.f, move[i] - room));
    }
    for (size_t i = 0; i < n; ++i) {
      if (!tracks[i].features.valid)
        continue;
      float m = move[i] - shortfall;
      const float room = std::max(0.f, -limits::trackHeadroomDb - tracks[i].features.truePeak - out[i].settings.gainDb);
      m = std::min(m, room);
      if (std::abs(m) < .1f && !(int(i) == lead))
        continue;
      auto &g = out[i].settings.gainDb;
      g = std::clamp(g + m, limits::minGainDb, limits::maxGainDb);
      post[i] = tracks[i].features.lufs + g;
      if (int(i) == lead) {
        out[i].reasons.push_back(std::string("Taken as the lead voice") + (bestScore >= 1 ? " (by its name or role)" : " (inferred, score " + number(bestScore, 2) + ")") +
                                 ": the other tracks are placed around it" + (std::abs(m) >= .1f ? ", and it gives " + number(-m) + " dB so they have headroom." : "."));
        continue;
      }
      moved[i] = m;
    }
    const float anchorNow = lead >= 0 ? post[size_t(lead)] : anchor - shortfall;
    for (size_t i = 0; i < n; ++i) {
      if (int(i) == lead || std::abs(moved[i]) < .1f)
        continue;
      const PartLevel level = partLevel(part[i]);
      out[i].reasons.push_back(std::string(moved[i] < 0 ? "Lowered " : "Raised ") + number(std::abs(moved[i])) + " dB as " + partName(part[i]) +
                               ": its place is about " + number(std::abs(level.offsetDb), 0) + " dB " + (level.offsetDb <= 0 ? "under" : "over") + " the " +
                               (lead >= 0 ? "lead voice" : "level a lead voice would have") + " (within " + number(level.toleranceDb) + " dB); it now sits " +
                               number(std::abs(post[i] - anchorNow)) + " dB " + (post[i] <= anchorNow ? "under" : "over") + " it.");
    }
    if (lead >= 0 && out[size_t(lead)].reasons.empty())
      out[size_t(lead)].reasons.push_back(std::string("Taken as the lead voice") + (bestScore >= 1 ? " (by its name or role)" : " (inferred, score " + number(bestScore, 2) + ")") +
                                          ": the other tracks are placed around it.");
  }
  // 2. Masking relief: a broad spectrum yields slightly to a concentrated one; with an inferred
  //    lead only the accompaniment moves.
  std::vector<std::array<float, bands>> weights(n);
  for (size_t i = 0; i < n; ++i) {
    float total = std::max(1.e-12f, energyBetween(tracks[i].features, 20, 20000));
    for (int b = 0; b < bands; ++b)
      weights[i][b] = std::pow(10.f, tracks[i].features.spectrum[b] / 10) / total;
  }
  for (size_t i = 0; i < n; ++i) {
    if (!tracks[i].features.valid || int(i) == lead)
      continue;
    float best = 0;
    int chosen = -1;
    size_t against = 0;
    auto &s = out[i].settings;
    for (size_t j = 0; j < n; ++j) {
      if (i == j || !tracks[j].features.valid || (lead >= 0 && int(j) != lead))
        continue;
      for (int b = 0; b < bands; ++b) {
        const float own = weights[i][b], other = weights[j][b];
        const float difference = std::abs(post[i] - post[j]);
        if (bandHz(b) >= 250 && bandHz(b) <= 5000 && own > .025f &&
            other > std::max(.08f, 1.8f * own) && difference <= 12 && own * other > best) {
          best = own * other;
          chosen = b;
          against = j;
        }
      }
    }
    size_t slot = size_t(std::min_element(s.dynamicDepth.begin(), s.dynamicDepth.begin() + 3) - s.dynamicDepth.begin());
    if (chosen >= 0 && s.dynamicDepth[slot] <= limits::maxBusCutDb) {
      s.dynamicHz[slot] = float(bandHz(chosen));
      s.dynamicQ[slot] = 1.4f;
      s.dynamicDepth[slot] = lead >= 0 ? 2.f : limits::maxBusCutDb;
      s.dynamicThreshold[slot] = std::clamp(10 * std::log10(weights[i][chosen]) - 3, -30.f, -3.f);
      out[i].reasons.push_back("Eased masking of " + (tracks[against].name.empty() ? std::string("a linked track") : tracks[against].name) +
                               " near " + number(s.dynamicHz[slot], 0) + " Hz: up to " + number(s.dynamicDepth[slot]) +
                               " dB, only while this band builds.");
    }
  }
  // 3. Placement: mono-compatible, non-lead, non-low material is spread slightly by register.
  std::vector<size_t> candidates;
  for (size_t i = 0; i < n; ++i)
    if (tracks[i].features.valid && int(i) != lead && !tr[i].lowDominant && !tr[i].monoUnsafe &&
        tracks[i].features.sideRatio < .02f && tr[i].vocalLike < .6f)
      candidates.push_back(i);
  std::sort(candidates.begin(), candidates.end(), [&](size_t a, size_t b) {
    if (tracks[a].features.centroid != tracks[b].features.centroid)
      return tracks[a].features.centroid < tracks[b].features.centroid;
    return tracks[a].id < tracks[b].id;
  });
  for (size_t k = 0; k < candidates.size() && k < 6; ++k) {
    const float amount = k < 2 ? .2f : .3f;
    const float pan = (k % 2 ? amount : -amount);
    out[candidates[k]].settings.pan = std::clamp(out[candidates[k]].settings.pan + pan, -1.f, 1.f);
    out[candidates[k]].reasons.push_back(std::string("Placed slightly ") + (pan < 0 ? "left" : "right") +
                                         " (" + number(std::abs(pan) * 100, 0) +
                                         "%): mono-compatible, centred material that overlaps other tracks by register.");
  }
  // 3a. Backing voices (rules 14): two or more are spread left and right in turn, around the lead.
  {
    std::vector<size_t> backs;
    for (size_t i = 0; i < n; ++i)
      if (tracks[i].features.valid && int(i) != lead && part[i] == Part::BackingVocal && !tr[i].monoUnsafe && tracks[i].features.sideRatio < .05f &&
          std::abs(out[i].settings.pan) < .01f)
        backs.push_back(i);
    std::sort(backs.begin(), backs.end(), [&](size_t a, size_t b) { return tracks[a].id < tracks[b].id; });
    if (backs.size() >= 2)
      for (size_t k = 0; k < backs.size(); ++k) {
        const float pan = (k % 2 ? .35f : -.35f) * (k / 2 % 2 ? .6f : 1.f);
        out[backs[k]].settings.pan = pan;
        out[backs[k]].reasons.push_back(std::string("Placed ") + (pan < 0 ? "left" : "right") + " (" + number(std::abs(pan) * 100, 0) +
                                        "%) as one of " + std::to_string(backs.size()) + " backing voices, so they frame the lead instead of covering it.");
      }
  }
  // 3b. One room (rules 13). Tracks that carry a room get the same decay time, chosen from the
  //     tempo (about two and a half beats, 0.8 to 2.2 s), so that they sound as if played in one
  //     space; drums keep a shorter version of it. Amount and pre-delay stay each track's own.
  {
    std::vector<float> tempos;
    int rooms = 0;
    for (size_t i = 0; i < n; ++i) {
      if (tracks[i].features.valid && tracks[i].features.tempo >= 40 && tracks[i].features.tempo <= 240 && tracks[i].features.tempoStrength > .2f)
        tempos.push_back(tracks[i].features.tempo);
      rooms += tracks[i].features.valid && out[i].settings.space > .001f;
    }
    if (rooms >= 2) {
      float seconds = 1.4f;
      if (!tempos.empty()) {
        std::sort(tempos.begin(), tempos.end());
        seconds = std::clamp(2.5f * 60 / tempos[tempos.size() / 2], .8f, 2.2f);
      }
      const float decay = (seconds - .5f) / 2.1f;
      for (size_t i = 0; i < n; ++i) {
        auto &s = out[i].settings;
        if (!tracks[i].features.valid || s.space <= .001f)
          continue;
        s.spaceDecay = std::clamp(tr[i].percussive ? decay * .6f : decay, 0.f, 1.f);
        out[i].reasons.push_back("Shares one room with " + std::to_string(rooms - 1) + " other track" + (rooms > 2 ? "s" : "") + ": decay " +
                                 number(.5f + 2.1f * s.spaceDecay) + " s" + (tempos.empty() ? "" : ", about two and a half beats of the song") + ".");
      }
    }
  }
  // 4. Headroom: the bus only needs to stay clear of clipping (the master sets the final level).
  // Peaks of different tracks rarely coincide: the bus peak is estimated as the loudest track's
  // peak plus 5 dB per decade of track count (about 3 dB for four tracks) plus 1 dB; a shared
  // trim keeps that under -3 dBTP and is never deeper than 6 dB.
  float loudest = -100;
  int counted = 0;
  for (size_t i = 0; i < n; ++i)
    if (tracks[i].features.valid) {
      loudest = std::max(loudest, tracks[i].features.truePeak + out[i].settings.gainDb +
                                    db(1 - std::min(.97f, std::abs(out[i].settings.pan)))); // a balance fix turns the peak side down
      ++counted;
    }
  const float estimate = loudest + 5 * std::log10(float(std::max(1, counted))) + 1;
  const float common = std::clamp(-3.f - estimate, -6.f, 0.f);
  if (common < -.1f)
    for (size_t i = 0; i < n; ++i) {
      out[i].settings.gainDb = std::max(limits::minGainDb, out[i].settings.gainDb + common);
      out[i].reasons.push_back("Reserved bus headroom with a shared " + number(common) +
                               " dB trim (bus peak estimate across " + std::to_string(n) + " tracks).");
    }
  return out;
}
// ------------------------------------------------------------------ verification
struct Verification {
  Plan plan;
  std::vector<std::string> notes;
  bool adjusted = false, measured = false;
};
// Quality gates comparing the processed output with the input over the same window. Regressions
// without sufficient benefit attenuate or revert the stage that can cause them.
inline Verification verify(const Plan &plan, const Features &before, const Features &after,
                           bool master, float limiterPeakReductionDb = 0, float limiterBudgetDb = 0) {
  Verification v;
  v.plan = plan;
  if (!before.valid || !after.valid) {
    v.notes.push_back("Verification pending: not enough processed audio yet.");
    return v;
  }
  v.measured = true;
  auto &s = v.plan.settings;
  auto note = [&](const std::string &text) {
    v.notes.push_back(text);
    v.adjusted = true;
  };
  const float crestLoss = before.crest - after.crest;
  const float crestAllowance = 2 + 1.5f * (s.ratio - 1) + (master ? 1.5f : 0.f) + s.expandDb * .25f;
  if (crestLoss > crestAllowance + 1.5f) {
    s.ratio = 1 + (s.ratio - 1) * .5f;
    s.rider *= .5f;
    note("Transient loss of " + number(crestLoss) + " dB exceeded the " + number(crestAllowance) +
         " dB allowance: compression halved.");
  }
  const float brighter = brightnessDb(after) - brightnessDb(before);
  // A deliberate treble correction (dark source, muffled voice) is expected to brighten the output.
  const float intendedBright = std::max(0.f, s.highDb) + .5f * std::max(0.f, s.presenceDb) + .5f * std::max(0.f, s.airDb);
  if (brighter > 2 + intendedBright) {
    s.highDb = std::clamp(s.highDb - std::min(brighter - intendedBright - 1, 2.f), -8.f, 8.f);
    note("Output became " + number(brighter) + " dB brighter than the source: treble reduced.");
  }
  const float lowLoss = lowRatioDb(after) - lowRatioDb(before);
  if (lowLoss < -3 + std::min(0.f, s.lowDb) && (s.hpf > 20 || s.lowDb < 0)) {
    s.hpf = std::max(20.f, s.hpf * .7f);
    s.lowDb = std::max(0.f, s.lowDb);
    note("Low-frequency balance dropped " + number(-lowLoss) + " dB: high-pass relaxed to " +
         number(s.hpf, 0) + " Hz.");
  }
  if (after.correlation < before.correlation - .15f) {
    s.width = 1;
    if (std::abs(before.balanceDb) <= 1)
      s.pan = 0;
    note("Stereo correlation fell from " + number(before.correlation, 2) + " to " +
         number(after.correlation, 2) + ": width and placement reverted.");
  }
  if (before.levelSpread > 6 && after.levelSpread < before.levelSpread * .5f) {
    s.rider = 0;
    s.ratio = 1 + (s.ratio - 1) * .5f;
    note("Level variation collapsed from " + number(before.levelSpread, 0) + " to " +
         number(after.levelSpread, 0) + " dB: riding removed, compression halved.");
  }
  if (before.noiseFloor > -99 && after.noiseFloor > -99) {
    const float snrBefore = before.rms - before.noiseFloor, snrAfter = after.rms - after.noiseFloor;
    if (snrAfter < snrBefore - 3) {
      s.ratio = 1 + (s.ratio - 1) * .5f;
      note("Noise floor rose relative to the programme by " + number(snrBefore - snrAfter) +
           " dB: compression halved.");
    }
  }
  if (!master && after.truePeak > -.5f) {
    s.gainDb -= after.truePeak + 1;
    note("Output true peak reached " + number(after.truePeak) + " dBTP: gain reduced to restore headroom.");
  }
  // Encoded peak (rules 16): the output cut off at 16 kHz, as a lossy encoder cuts it, must stay
  // under the ceiling too. What it exceeds it by is taken off the output (up to 1.5 dB in all).
  if (master && after.codecPeak > s.ceiling + .2f && s.peakReserve < 1.5f) {
    const float over = std::min(1.5f - s.peakReserve, after.codecPeak - s.ceiling);
    s.peakReserve += over;
    note("After the cut at 16 kHz that lossy encoders make, the peaks would reach " + number(after.codecPeak) + " dBTP: the output is lowered by " +
         number(over) + " dB so that an encoded file stays under " + number(s.ceiling) + " dBTP as well.");
  }
  if (master && limiterBudgetDb > 0 && limiterPeakReductionDb > limiterBudgetDb + 1) {
    s.gainDb -= limiterPeakReductionDb - limiterBudgetDb;
    note("Limiter peak reduction of " + number(limiterPeakReductionDb) + " dB exceeded the " +
         number(limiterBudgetDb) + " dB budget: drive reduced; the achieved loudness is reported, not forced.");
  } else if (master && limiterBudgetDb > 0 && !v.adjusted && after.lufs > -70) {
    // Closed loop on the goal (rules 10): the measured output decides, not the prediction. A
    // shortfall is made up while the limiter stays inside its budget; an overshoot is taken back.
    const float miss = s.target - after.lufs;
    const float room = limiterBudgetDb - limiterPeakReductionDb;
    const float step = miss > 0 ? std::min({miss, 3.f, std::max(0.f, room)}) : std::max(miss, -3.f);
    if (std::abs(miss) > .7f && std::abs(step) > .3f) {
      s.gainDb += step;
      note("Measured output " + number(after.lufs) + " LUFS against a goal of " + number(s.target) + " LUFS: drive " +
           (step > 0 ? "raised " : "lowered ") + number(std::abs(step)) + " dB (limiter at " + number(limiterPeakReductionDb) + " of " + number(limiterBudgetDb) + " dB).");
    }
  }
  if (after.clippedSamples > before.clippedSamples) {
    s.gainDb -= 1;
    note("Processed output clipped where the source did not: gain reduced 1 dB.");
  }
  if (s.saturationDb > 0 && brighter > 1.5f + intendedBright) {
    s.saturationDb *= .5f;
    note("Saturation brightened the output by " + number(brighter) + " dB: drive halved.");
  }
  if ((s.space > 0 || s.delayMix > 0) && after.correlation < before.correlation - .08f) {
    s.space *= .5f;
    s.delayMix *= .5f;
    note("Ambience lowered correlation by " + number(before.correlation - after.correlation, 2) + ": room and delay halved.");
  }
  if (s.transientAttack > 0 && after.crest > before.crest + 6) {
    s.transientAttack *= .5f;
    note("Transient shaping raised the crest factor by " + number(after.crest - before.crest) + " dB: attack gain halved.");
  }
  if (s.highWidth > 1 && after.correlation < before.correlation - .05f) {
    s.highWidth = 1;
    note("High-band widening reduced mono compatibility: reverted.");
  }
  if (after.clickRate > before.clickRate + .5f) {
    s.declick = false;
    s.clipLevel = 0;
    note("Repair introduced discontinuities (" + number(after.clickRate, 1) + " per second): de-click and de-clip disabled.");
  }
  s.gainDb = std::clamp(s.gainDb, limits::minGainDb, limits::maxGainDb);
  if (!v.adjusted)
    v.notes.push_back("Verified over " + number(float(after.activeSeconds), 0) + " s: crest " +
                      number(before.crest) + " → " + number(after.crest) + " dB, correlation " +
                      number(before.correlation, 2) + " → " + number(after.correlation, 2) +
                      ", loudness " + number(before.lufs) + " → " + number(after.lufs) + " LUFS" +
                      (master ? ", true peak " + number(after.truePeak) + " dBTP, range " + number(after.lra, 0) + " LU." : "."));
  if (master && after.truePeak > -1.5f)
    v.notes.push_back("Encoded-peak risk: a true peak of " + number(after.truePeak) +
                      " dBTP leaves under 1.5 dB for lossy encoders; verify the encoded file.");
  v.plan.verified = true;
  return v;
}
} // namespace autoaudio
