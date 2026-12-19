#pragma once
// Auto Mixer / Auto Master core types.
// Version record (see CHANGELOG.md; numbering policy in docs/VERSIONING.md):
//   product 3.2.2 · state schema 7 · decision rules 18 · DSP revision 17 · session protocol 7 · UI bridge 7
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>
namespace autoaudio {
constexpr const char *productVersion = "3.2.2";
constexpr int stateSchema = 7;     // persisted plugin state layout
constexpr int rulesVersion = 18;    // deterministic decision rules (Brain.h)
constexpr int dspRevision = 17;     // processing chain (Dsp.h) and measurements (Analysis.h)
constexpr int sessionProtocol = 7; // cross-instance snapshot/command format (Session.h)
constexpr int bridgeVersion = 7;   // C++ <-> JavaScript state/command contract
constexpr double pi = 3.14159265358979323846;
inline float db(float x) { return 20.f * std::log10(std::max(1.e-8f, x)); }
inline float gain(float d) { return std::pow(10.f, d / 20.f); }
inline float finite(float x) { return std::isfinite(x) ? x : 0.f; }
constexpr int bands = 24;
// Bands of the live link between tracks (DSP revision 12): ten bands, about 0.8 octave apart.
constexpr int liveBands = 10;
inline double liveBandHz(int i) { return 45.0 * std::pow(1.78, double(i)); }
inline double bandHz(int i) { return 30.0 * std::pow(600.0, double(i) / (bands - 1)); }
// Fixed engineering constants. They are documented limits, not user settings.
namespace limits {
constexpr float trackHeadroomDb = 6;    // peak headroom reserved on an individual track
constexpr float masterCeilingDbTP = -1; // default true-peak ceiling for a master
constexpr float maxGainDb = 24, minGainDb = -24;
constexpr float maxTrackCutDb = 2.5f, maxBusCutDb = 1.25f;
constexpr float fastAnalysisSeconds = 20; // "fast" stage: commit after this much active audio
constexpr float minimumAnalysisSeconds = 3;
constexpr float fullAnalysisSeconds = 60; // "full" stage: one refinement once this is reached
constexpr double repairLookaheadSeconds = .002; // de-click / de-clip lookahead (reported latency)
constexpr double mouthLookaheadSeconds = .005;  // mouth-click remover lookahead (reported latency)
constexpr float maxSaturationDb = 3, maxTransientDb = 4, maxSpace = .2f, maxDelayMix = .15f;
constexpr float maxSustainCutDb = 9; // deepest reduction of recorded room / echo tails
constexpr float maxUnmaskDb = 4;     // deepest dip of one band while a track of higher priority needs it
constexpr float maxBreathDb = 9;     // deepest reduction of a breath between phrases
constexpr float maxNoteCutDb = 5;    // deepest cut of a bass note that rings louder than the others
constexpr float maxMasterTrimDb = 3; // deepest cut a track takes over from Auto Master, per band
constexpr float maxAlignMs = 6;      // longest delay given to a track that arrives early against a related one
constexpr float maxReferenceMatchDb = 3; // bounded tonal match toward a reference recording
constexpr float maxManualSaturationDb = 6, maxManualSpace = .5f, maxManualDelayMix = .4f;
} // namespace limits
// Everything the listening engine measures. Units are stated per field; -100 means "not
// measured / below range". `valid` requires at least limits::minimumAnalysisSeconds of activity.
struct Features {
  double seconds = 0, activeSeconds = 0; // coverage, s
  float lufs = -100, momentary = -100, shortTerm = -100; // LUFS, BS.1770 gated (integrated)
  float peak = -100, truePeak = -100, livePeak = -100;  // dBFS / dBTP
  float rms = -100, crest = 0;                           // dBFS, dB
  float correlation = 1, lowCorrelation = 1;             // -1..1, full band and < 150 Hz
  float sideRatio = 0;                                   // side energy / mid energy, 0..~1
  float centroid = 0;                                    // Hz, from the 24-band power
  std::array<float, bands> spectrum = [] {
    std::array<float, bands> v;
    v.fill(-100.f);
    return v;
  }();                                                     // dB, long-term band power
  float flatness = 0;                                      // 0..1, Wiener entropy 100 Hz-16 kHz
  float levelSpread = 0;                                   // dB, 10th..90th percentile of 20 ms levels
  float activity = 0;                                      // 0..1 fraction of time above -60 dBFS
  float transientDensity = 0;                              // onsets per active second
  float noiseFloor = -100;                                 // dBFS, 10th percentile of 20 ms levels
  float tempo = 0, tempoStrength = 0, dcDb = -100;         // BPM (0 = unknown), 0..1, dBFS
  float lra = 0;                                           // LU, EBU R128 loudness range
  float decayDb = 0;        // dB, mean level drop 100 ms after an onset (high = dry/short)
  float plosiveRate = 0;    // low-band-only bursts per active second
  float clickRate = 0;      // impulsive discontinuities per second
  uint64_t clippedSamples = 0, clipRuns = 0; // samples at/over full scale; flat-topped runs
  float clipLevel = 0;      // linear level of detected flat tops (0 = none)
  float humHz = 0, humDb = 0; // mains hum fundamental (50/60) and its contrast, 0 = none
  std::array<float, 3> resonanceHz{500, 2000, 6000}, resonanceDb{}; // persistent narrow peaks
  float balanceDb = 0;      // dB, left minus right channel power over the whole pass (0 = balanced)
  float tailMs = 0;         // ms, median time a phrase ending takes to fall from -10 to -25 dB (0 = unknown)
  float sibilantHz = 0;     // Hz, where the "s" sounds of this source sit (0 = none found), DSP revision 14
  // Low notes that sound louder than the other notes of the same source whenever they are played
  // (DSP revision 17): frequency and excess over the usual note level, 0 = none.
  std::array<float, 2> hotHz{0, 0}, hotDb{0, 0};
  float codecPeak = -100;   // dBTP of the signal cut off at 16 kHz as lossy encoders do (DSP revision 17)
  float sidechainDb = -100; // dBFS, recent level on the external sidechain input (-100 = none)
  bool valid = false;
};
// A processing snapshot. Trivially copyable so the audio thread can take an atomic copy without
// locks. Automatic values are computed by Brain.h from measurements; the control layer
// (Controls + manual fields, see Fields.h) transforms them into the effective snapshot that plays.
struct Settings {
  float gainDb = 0, hpf = 20, lowDb = 0, midDb = 0, midHz = 350, highDb = 0;
  float threshold = 0, ratio = 1, attack = 20, release = 160;
  float width = 1, pan = 0, deess = 0, space = 0, rider = 0;
  float expandDb = 0, expandThreshold = -70; // downward expansion depth (dB) and detector level
  float peakReserve = 0, ceiling = limits::masterCeilingDbTP, target = -14;
  std::array<float, 4> dynamicHz{500, 2000, 6000, 3500};
  std::array<float, 4> dynamicQ{2, 2, 2, 1.2f};
  std::array<float, 4> dynamicDepth{0, 0, 0, 0}; // slot 3 is the "calm" band (harshness)
  std::array<float, 4> dynamicThreshold{-12, -12, -12, -9};
  // DSP revision 5 stages. Zero / "off" values leave the audio untouched.
  float lpf = 20000;                  // low-pass, Hz (20000 = off)
  float humHz = 0;                    // mains-hum notch fundamental, 0 = off (4 harmonics)
  float clipLevel = 0;                // de-clip threshold (linear), 0 = off
  float transientAttack = 0;          // transient shaper attack gain, dB
  float sustainDb = 0;                // tail (room / echo) reduction after phrases, dB (<= 0)
  // DSP revision 11 (tracks): live interplay between instances in one project (Session.h LiveBus).
  // The values are the deepest effect; nothing happens unless a matching track is playing.
  float liveKind = 0;                 // what this track tells the others: 0 other, 1 lead voice, 2 bass, 3 drums
  float voiceDuckDb = 0;              // dip near 2.5 kHz while a lead voice sings, dB
  float kickDuckDb = 0;               // dip below 150 Hz while a drum track's low end hits, dB
  float leadRideDb = 0;               // range the lead voice follows the level of the music, dB
  // DSP revision 12 (tracks): every track publishes ten band levels; a track dips a band while a
  // track of higher priority is active there and this track covers it.
  float livePriority = 0;             // 0 effects, 1 accompaniment, 2 bass, 3 drums, 4 lead voice
  float unmaskDb = 0;                 // deepest dip per band, dB (0 = off)
  float saturationDb = 0;             // harmonic saturation drive, dB
  float spaceDecay = .5f;             // room decay 0..1 (0.5 to 2.6 s)
  float spacePreMs = 12;              // pre-delay of the room, ms (DSP revision 13)
  float spaceHighHz = 9000;           // the room's return is cut above this, Hz (DSP revision 13)
  float delayMs = 0, delayFeedback = 0, delayMix = 0; // tempo delay (0 mix = off)
  float duckDb = 0;                   // wet ducking by the dry signal, dB
  float highWidth = 1;                // side gain above 2 kHz
  float sideHighDb = 0;               // shelf above 6 kHz on the side signal only, dB (DSP revision 13)
  float deessHz = 7000;               // centre of the range the de-esser acts on, Hz (DSP revision 14)
  // DSP revision 15 (tracks): the song's sections. The tracks record the energy of the song over
  // its timeline together; each track follows how full the present section is (-1 sparse .. 1 full).
  float sectionDb = 0;                // lift in full sections, dB (0 = off)
  float sectionWidth = 0;             // wider in full sections, as a fraction of the width
  float sectionSpace = 0;             // less room in full sections and more in sparse ones, as a fraction
  // DSP revision 17.
  float breathDb = 0;                 // reduction of breaths between phrases, dB (0 = off)
  float hitAware = 0;                 // switch: attack emphasis on drum hits only, not on cymbals
  std::array<float, 2> noteHz{80, 120}, noteDb{0, 0}; // narrow cuts on bass notes that ring louder than the rest
  float ditherBits = 0;               // word length the master is dithered for (0 = off, 16, 24)
  float crossLow = 120, crossHigh = 4000; // multiband crossovers, Hz
  float lowBandRatio = 1;             // extra low-band compression ratio (>= ratio when used)
  float glueRatio = 1;                // broadband bus compression on the master
  // DSP revision 6 stages.
  float presenceDb = 0;               // bell near 3 kHz (Q 1)
  float bodyDb = 0, bodyHz = 120;     // low-mid / body bell (Q 1): automatic low-mid control lives here
  float airDb = 0;                    // high shelf at 12 kHz
  // DSP revision 7: the shelf and presence frequencies are values too (defaults = the former constants).
  float lowHz = 180, presenceHz = 3000, highHz = 6000, airHz = 12000;
  // DSP revision 8 (tracks): the compressor can be keyed from the external sidechain input.
  float sidechain = 0;   // switch: key the detector from the sidechain bus
  float scAmount = 1;    // 0 = internal detector only … 1 = sidechain only
  float scDepth = 6;     // dB, deepest ducking while keyed from the sidechain
  std::array<float, 3> bandRatio{1, 1, 1}; // per-band multiplier of (ratio - 1): low, mid, high
  float outputDb = 0;                 // output trim after the chain (master: after the limiter, <= 0)
  float matchDb = 0;                  // loudness-matched comparison gain (unity), dB
  bool declick = false, softClip = false, multibandOn = false;
  bool lowMono = false, eqOn = true, compOn = true, spaceOn = true, widthOn = true;
  bool dcFilter = false, truePeak = true, limiterOn = true;
};
static_assert(std::is_trivially_copyable_v<Settings>, "audio thread copies Settings atomically");
// ------------------------------------------------------------------ control layer
// Musically meaningful steering of the automatic plan (rules 6). Every value is neutral by
// default: with neutral controls the effective settings equal the automatic plan exactly.
enum class Role : int { Auto = 0, Vocal, Drums, Bass, Guitar, Keys, Strings, Percussion, Texture, Effects, FullMix };
enum class Style : int { Auto = 0, Transparent, Balanced, Warm, Punchy, Wide, Dynamic, Loud };
enum class Profile : int {
  Auto = 0, Streaming, Video, Apple, Club, Radio, Acoustic, Classical, Broadcast, ShortForm, Custom
};
enum class Tri : int { Auto = 0, On, Off };
// What the user chose on the landing page of Auto Mixer (rules 17): vocal mixing treats the track
// as a voice, instrument mixing never does, whatever it sounds like. Unset keeps the inference of
// earlier versions (a project saved before 2.4.0, or an instance whose window was never opened).
enum class MixKind : int { Unset = 0, Vocal, Instrument };
// What an Auto Mixer instance stands on (rules 18): one track, a bus that carries a group of
// tracks (several voices, or several instruments), or the bus that carries the whole song.
enum class MixScope : int { Track = 0, Group, Song };
constexpr int roleCount = 11, styleCount = 8, profileCount = 11;
inline const char *roleName(Role r) {
  static const char *names[roleCount] = {"Auto", "Vocal", "Drums", "Bass", "Guitar", "Keys",
                                         "Strings", "Percussion", "Texture", "Effects", "Full mix"};
  return names[std::clamp(int(r), 0, roleCount - 1)];
}
inline const char *styleName(Style s) {
  static const char *names[styleCount] = {"Auto", "Transparent", "Balanced", "Warm",
                                          "Punchy", "Wide", "Dynamic", "Loud"};
  return names[std::clamp(int(s), 0, styleCount - 1)];
}
inline const char *profileName(Profile p) {
  static const char *names[profileCount] = {"Auto", "Streaming", "Video", "Apple Music", "Club",
                                            "Radio", "Dynamic acoustic", "Classical", "Film / broadcast",
                                            "Short-form", "Custom"};
  return names[std::clamp(int(p), 0, profileCount - 1)];
}
struct Controls {
  // Shared
  float intensity = 1;   // 0..2 scales every corrective amount (1 = automatic)
  float inputDb = 0;     // -12..12 trim ahead of the chain
  float outputDb = 0;    // -12..12 (master: -12..0, after the limiter)
  float width = 0;       // -1..1 narrower / wider than the automatic image
  float air = 0;         // -1..1 high shelf at 12 kHz, up to +/-4 dB
  // Auto Mixer
  float focus = 0;       // -1..1 presence (3 kHz) up to +/-3 dB
  float punch = 0;       // -1..1 transient attack up to +/-4 dB and attack timing
  float warmth = 0;      // -1..1 low shelf up to +/-3 dB and up to +2 dB of harmonics
  float reverb = 0;      // -1..1 room amount
  float delay = 0;       // -1..1 tempo delay amount
  float deess = 0;       // -1..1 less / more de-essing than the automatic amount (rules 17)
  int role = 0;          // Role
  // Auto Master
  int style = 0;         // Style
  int profile = 0;       // Profile
  float targetLufs = -14, ceilingDb = limits::masterCeilingDbTP; // used by Profile::Custom
  float loud = 0;        // -6..6 dB drive into the limiter
  float low = 0, mid = 0, high = 0, midHz = 800; // tone: dB (low +/-6, mid +/-6, high +/-8), Hz
  float presence = 0, body = 0;   // -1..1 bells near 3 kHz / 120 Hz, up to +/-4 dB
  float calm = 0;        // 0..1 dynamic harshness control up to 6 dB
  float dynamics = 0;    // -1..1 less / more glue and band compression
  float lowComp = 1, midComp = 1, highComp = 1; // 0..2 per-band multipliers
  float thick = 0;       // 0..1 harmonic saturation up to 3 dB
  int monoBass = 0;      // Tri
  bool truePeak = true, dcFilter = false, unity = false, softClipOn = false, limiter = true;
  int dither = 0;        // 0 off, 1 for a 16-bit file, 2 for a 24-bit file (rules 16)
};
static_assert(std::is_trivially_copyable_v<Controls>, "controls are published with the settings");
// What the decision rules receive besides the measurements.
struct Reference {
  bool valid = false;
  float lufs = -100, lra = 0, crest = 0, correlation = 1, sideRatio = 0;
  std::array<float, bands> spectrum{};
  std::string name;
};
struct Context {
  float hostTempo = 0;
  std::string trackName; // the host's name of the track: evidence for what the track is (rules 12)
  Role role = Role::Auto;
  MixKind kind = MixKind::Unset; // vocal or instrument mixing (rules 17)
  MixScope scope = MixScope::Track; // one track, a group of tracks, or the whole song (rules 18)
  Style style = Style::Auto;
  Profile profile = Profile::Auto;
  float customLufs = -14, customCeiling = limits::masterCeilingDbTP;
  Reference reference;
};
// A versioned decision. `version` increments on every commit inside one plugin instance.
struct Plan {
  Settings settings{};
  std::vector<std::string> reasons;
  uint32_t version = 0;
  int rules = rulesVersion;
  float coverageSeconds = 0; // active seconds that produced this plan
  float confidence = 0;      // 0..1, from coverage and measurement reliability
  bool committed = false, verified = false, fromSession = false, limited = false;
};
using Decision = Plan;
} // namespace autoaudio
