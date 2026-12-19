#pragma once
// Reflection table over Settings (rules 6): every processing value has a stable identifier, a
// module group, a documented range and a unit. The Advanced and Expert modes edit fields through
// this table; a locked module is a set of manually held fields. Order of groups = processing order.
#include "Types.h"
#include <cstring>
namespace autoaudio {
struct Field {
  const char *id, *group, *label, *unit;
  float lo, hi;
  bool flag; // boolean field (0 / 1)
  float (*get)(const Settings &);
  void (*set)(Settings &, float);
};
#define AA_FIELD(ID, GROUP, LABEL, UNIT, LO, HI, MEMBER)                                                   \
  Field{#ID, GROUP, LABEL, UNIT, LO, HI, false, [](const Settings &s) { return float(s.MEMBER); },          \
        [](Settings &s, float v) { s.MEMBER = std::clamp(v, float(LO), float(HI)); }}
#define AA_FLAG(ID, GROUP, LABEL, MEMBER)                                                                   \
  Field{#ID, GROUP, LABEL, "", 0, 1, true, [](const Settings &s) { return s.MEMBER ? 1.f : 0.f; },           \
        [](Settings &s, float v) { s.MEMBER = v >= .5f; }}
#define AA_ARRAY(ID, GROUP, LABEL, UNIT, LO, HI, MEMBER, INDEX)                                            \
  Field{#ID, GROUP, LABEL, UNIT, LO, HI, false, [](const Settings &s) { return s.MEMBER[INDEX]; },         \
        [](Settings &s, float v) { s.MEMBER[INDEX] = std::clamp(v, float(LO), float(HI)); }}
// Module groups in processing order (Dsp.h Engine).
inline const std::vector<const char *> &groups() {
  static const std::vector<const char *> g = {"repair",  "hum",     "gain",      "eq",        "dynamicEq",
                                              "expander", "rider",  "transient", "compressor", "multiband",
                                              "glue",    "saturation", "deesser", "space",     "delay",
                                              "stereo",  "output",  "limiter"};
  return g;
}
inline const std::vector<Field> &fields() {
  static const std::vector<Field> f = {
      AA_FLAG(declick, "repair", "De-click", declick),
      AA_FIELD(clipLevel, "repair", "De-clip threshold", "", 0, 1, clipLevel),
      AA_FIELD(humHz, "hum", "Hum fundamental", "Hz", 0, 60, humHz),
      AA_FIELD(gainDb, "gain", "Gain", "dB", limits::minGainDb, 24, gainDb),
      AA_FLAG(dcFilter, "gain", "DC filter", dcFilter),
      AA_FLAG(eqOn, "eq", "EQ on", eqOn),
      AA_FIELD(hpf, "eq", "High-pass", "Hz", 20, 250, hpf),
      AA_FIELD(lpf, "eq", "Low-pass", "Hz", 2000, 20000, lpf),
      AA_FIELD(lowHz, "eq", "Low shelf freq", "Hz", 40, 600, lowHz),
      AA_FIELD(lowDb, "eq", "Low shelf", "dB", -6, 6, lowDb),
      AA_FIELD(bodyDb, "eq", "Body / low-mid bell", "dB", -6, 6, bodyDb),
      AA_FIELD(bodyHz, "eq", "Body frequency", "Hz", 60, 800, bodyHz),
      AA_FIELD(midDb, "eq", "Mid bell", "dB", -6, 6, midDb),
      AA_FIELD(midHz, "eq", "Mid frequency", "Hz", 100, 8000, midHz),
      AA_FIELD(presenceHz, "eq", "Presence freq", "Hz", 800, 8000, presenceHz),
      AA_FIELD(presenceDb, "eq", "Presence", "dB", -6, 6, presenceDb),
      AA_FIELD(highHz, "eq", "High shelf freq", "Hz", 1500, 12000, highHz),
      AA_FIELD(highDb, "eq", "High shelf", "dB", -8, 8, highDb),
      AA_FIELD(airHz, "eq", "Air freq", "Hz", 5000, 18000, airHz),
      AA_FIELD(airDb, "eq", "Air", "dB", -6, 6, airDb),
      AA_ARRAY(dyn1Hz, "dynamicEq", "Dynamic band 1", "Hz", 80, 12000, dynamicHz, 0),
      AA_ARRAY(dyn1Q, "dynamicEq", "Band 1 Q", "", .5f, 8, dynamicQ, 0),
      AA_ARRAY(dyn1Depth, "dynamicEq", "Band 1 depth", "dB", 0, 6, dynamicDepth, 0),
      AA_ARRAY(dyn1Threshold, "dynamicEq", "Band 1 trigger", "dB", -36, -1, dynamicThreshold, 0),
      AA_ARRAY(dyn2Hz, "dynamicEq", "Dynamic band 2", "Hz", 80, 12000, dynamicHz, 1),
      AA_ARRAY(dyn2Q, "dynamicEq", "Band 2 Q", "", .5f, 8, dynamicQ, 1),
      AA_ARRAY(dyn2Depth, "dynamicEq", "Band 2 depth", "dB", 0, 6, dynamicDepth, 1),
      AA_ARRAY(dyn2Threshold, "dynamicEq", "Band 2 trigger", "dB", -36, -1, dynamicThreshold, 1),
      AA_ARRAY(dyn3Hz, "dynamicEq", "Dynamic band 3", "Hz", 80, 12000, dynamicHz, 2),
      AA_ARRAY(dyn3Q, "dynamicEq", "Band 3 Q", "", .5f, 8, dynamicQ, 2),
      AA_ARRAY(dyn3Depth, "dynamicEq", "Band 3 depth", "dB", 0, 6, dynamicDepth, 2),
      AA_ARRAY(dyn3Threshold, "dynamicEq", "Band 3 trigger", "dB", -36, -1, dynamicThreshold, 2),
      AA_ARRAY(calmHz, "dynamicEq", "Calm band", "Hz", 1500, 12000, dynamicHz, 3),
      AA_ARRAY(calmQ, "dynamicEq", "Calm Q", "", .5f, 8, dynamicQ, 3),
      AA_ARRAY(calmDepth, "dynamicEq", "Calm depth", "dB", 0, 6, dynamicDepth, 3),
      AA_ARRAY(calmThreshold, "dynamicEq", "Calm trigger", "dB", -36, -1, dynamicThreshold, 3),
      AA_FIELD(expandDb, "expander", "Expansion depth", "dB", 0, 12, expandDb),
      AA_FIELD(expandThreshold, "expander", "Expansion threshold", "dB", -100, 0, expandThreshold),
      AA_FIELD(rider, "rider", "Level riding", "", 0, 1, rider),
      AA_FIELD(transientAttack, "transient", "Attack gain", "dB", -6, 6, transientAttack),
      AA_FLAG(compOn, "compressor", "Dynamics on", compOn),
      AA_FIELD(threshold, "compressor", "Threshold", "dB", -48, 0, threshold),
      AA_FIELD(ratio, "compressor", "Ratio", ":1", 1, 6, ratio),
      AA_FIELD(attack, "compressor", "Attack", "ms", 1, 80, attack),
      AA_FIELD(release, "compressor", "Release", "ms", 40, 600, release),
      AA_FLAG(sidechain, "compressor", "Sidechain key", sidechain),
      AA_FIELD(scAmount, "compressor", "Key amount", "", 0, 1, scAmount),
      AA_FIELD(scDepth, "compressor", "Duck depth", "dB", 0, 24, scDepth),
      AA_FLAG(multibandOn, "multiband", "Three bands", multibandOn),
      AA_FIELD(crossLow, "multiband", "Low crossover", "Hz", 60, 400, crossLow),
      AA_FIELD(crossHigh, "multiband", "High crossover", "Hz", 1500, 8000, crossHigh),
      AA_FIELD(lowBandRatio, "multiband", "Low band ratio", ":1", 1, 3, lowBandRatio),
      AA_ARRAY(lowComp, "multiband", "Low band amount", "x", 0, 2, bandRatio, 0),
      AA_ARRAY(midComp, "multiband", "Mid band amount", "x", 0, 2, bandRatio, 1),
      AA_ARRAY(highComp, "multiband", "High band amount", "x", 0, 2, bandRatio, 2),
      AA_FIELD(glueRatio, "glue", "Glue ratio", ":1", 1, 2, glueRatio),
      AA_FIELD(saturationDb, "saturation", "Drive", "dB", 0, limits::maxManualSaturationDb, saturationDb),
      AA_FIELD(deess, "deesser", "De-ess amount", "", 0, 1, deess),
      AA_FLAG(spaceOn, "space", "Ambience on", spaceOn),
      AA_FIELD(space, "space", "Room", "", 0, limits::maxManualSpace, space),
      AA_FIELD(spaceDecay, "space", "Room decay", "", 0, 1, spaceDecay),
      AA_FIELD(duckDb, "space", "Ducking", "dB", 0, 12, duckDb),
      AA_FIELD(delayMs, "delay", "Delay time", "ms", 0, 1150, delayMs),
      AA_FIELD(delayFeedback, "delay", "Feedback", "", 0, .5f, delayFeedback),
      AA_FIELD(delayMix, "delay", "Delay mix", "", 0, limits::maxManualDelayMix, delayMix),
      AA_FLAG(widthOn, "stereo", "Imaging on", widthOn),
      AA_FIELD(width, "stereo", "Width", "", 0, 1.5f, width),
      AA_FIELD(highWidth, "stereo", "Width above 2 kHz", "", .8f, 1.3f, highWidth),
      AA_FLAG(lowMono, "stereo", "Low mono", lowMono),
      AA_FIELD(pan, "stereo", "Pan", "", -1, 1, pan),
      AA_FIELD(outputDb, "output", "Output trim", "dB", -12, 12, outputDb),
      AA_FLAG(softClip, "output", "Soft clip", softClip),
      AA_FLAG(limiterOn, "limiter", "Limiter on", limiterOn),
      AA_FIELD(ceiling, "limiter", "Ceiling", "dBTP", -3, 0, ceiling),
      AA_FIELD(target, "limiter", "Loudness goal", "LUFS", -30, -5, target),
      AA_FIELD(peakReserve, "limiter", "Output reserve", "dB", 0, 3, peakReserve),
      AA_FLAG(truePeak, "limiter", "True-peak detection", truePeak),
  };
  return f;
}
#undef AA_FIELD
#undef AA_FLAG
#undef AA_ARRAY
inline int fieldIndex(const std::string &id) {
  const auto &f = fields();
  for (size_t i = 0; i < f.size(); ++i)
    if (id == f[i].id)
      return int(i);
  return -1;
}
// Value a field takes when its module is bypassed: switches go off (true-peak detection stays
// on), everything else returns to its neutral default.
inline float bypassedValue(const Field &f) {
  static const Settings neutral;
  if (f.flag)
    return std::strcmp(f.id, "truePeak") == 0 ? 1.f : 0.f;
  return f.get(neutral);
}
// Manually held values: a full Settings image plus a mask of which fields are held. Trivially
// copyable so it can live in the processor's published state. Fields outside the mask are
// ignored.
struct Manual {
  Settings values{};
  std::array<uint64_t, 2> mask{0, 0};
  bool held(int index) const { return index >= 0 && index < 128 && (mask[size_t(index / 64)] >> (index % 64)) & 1u; }
  void hold(int index, bool on) {
    if (index < 0 || index >= 128)
      return;
    const uint64_t bit = uint64_t(1) << (index % 64);
    if (on)
      mask[size_t(index / 64)] |= bit;
    else
      mask[size_t(index / 64)] &= ~bit;
  }
  bool any() const { return mask[0] || mask[1]; }
};
static_assert(std::is_trivially_copyable_v<Manual>);
// Effective = base with every held field replaced by its manual value.
inline Settings applyManual(const Settings &base, const Manual &m) {
  Settings out = base;
  if (!m.any())
    return out;
  const auto &f = fields();
  for (size_t i = 0; i < f.size(); ++i)
    if (m.held(int(i)))
      f[i].set(out, f[i].get(m.values));
  return out;
}
// Lock a module: hold every field of the group at its current effective value.
inline void lockGroup(Manual &m, const Settings &current, const std::string &group, bool on) {
  const auto &f = fields();
  for (size_t i = 0; i < f.size(); ++i)
    if (group == f[i].group) {
      if (on)
        f[i].set(m.values, f[i].get(current));
      m.hold(int(i), on);
    }
}
inline bool groupLocked(const Manual &m, const std::string &group) {
  const auto &f = fields();
  bool any = false;
  for (size_t i = 0; i < f.size(); ++i)
    if (group == f[i].group) {
      if (!m.held(int(i)))
        return false;
      any = true;
    }
  return any;
}
} // namespace autoaudio
