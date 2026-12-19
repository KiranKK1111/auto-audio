// Processor integration tests (no DAW): autonomous listen/commit/verify, undo and hold, session
// coordination, state schema 4 and migration from 0.1.0, real-time safety, master file analysis.
#include <algorithm>
#include <cmath>
#include "../Source/Plugin/PluginProcessor.h"
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
thread_local bool trackAllocations = false;
thread_local int audioAllocations = 0;
void *operator new(std::size_t size) {
  if (trackAllocations)
    ++audioAllocations;
  if (void *p = std::malloc(size))
    return p;
  throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void require(bool pass, const char *message) {
  if (!pass)
    throw std::runtime_error(message);
}
void send(PluginProcessor &p, const char *type) {
  auto *d = new juce::DynamicObject();
  d->setProperty("type", type);
  p.command(d);
}
// Tests that expect a decision after 20 active seconds use the quick listening mode.
void quickListen(PluginProcessor &p) {
  auto *d = new juce::DynamicObject();
  d->setProperty("type", "listen");
  d->setProperty("value", "quick");
  p.command(d);
}
void pump(int milliseconds = 120) {
  for (int i = 0; i < milliseconds / 10; ++i) {
    juce::Thread::sleep(10);
    juce::Timer::callPendingTimersSynchronously();
  }
}
float gainOf(const PluginProcessor &p) { return p.currentPlan().settings.gainDb; }
juce::String statusOf(PluginProcessor &p) { return p.snapshot()["status"].toString(); }
// Diagnostic dump used when a timed scenario does not reach its goal.
void dump(const char *label, PluginProcessor &p) {
  auto s = p.snapshot();
  std::cerr << label << ": status=" << s["status"].toString() << " stage=" << int(p.currentStage())
            << " committed=" << int(bool(s["committed"])) << " verified=" << int(bool(s["verified"]))
            << " fromSession=" << int(bool(s["fromSession"])) << " holding=" << int(bool(s["holding"]))
            << " signal=" << int(bool(s["signal"])) << " progress=" << float(s["progress"])
            << " before.active=" << double(s["before"]["activeSeconds"]) << " before.lufs=" << float(s["before"]["lufs"])
            << " after.active=" << double(s["after"]["activeSeconds"]) << " after.lufs=" << float(s["after"]["lufs"])
            << " after.peak=" << float(s["after"]["peak"]) << " tracks=" << int(s["session"]["tracks"])
            << " dropped=" << double(s["dropped"]) << " msg='" << s["message"].toString() << "'\n";
}
// Feeds live audio to several processors at once while pumping the message-thread timers until a
// predicate holds or the budget runs out. Each processor gets its own generator.
template <typename Done>
bool runLive(std::vector<std::pair<PluginProcessor *, std::function<float(int64_t)>>> items, Done done,
             int maxBlocks = 40000, double transportStart = 10) {
  juce::AudioBuffer<float> live(2, 512);
  juce::MidiBuffer midi;
  for (int block = 0; block < maxBlocks; ++block) {
    for (auto &[p, generator] : items) {
      for (int i = 0; i < 512; i++) {
        float x = generator(int64_t(block) * 512 + i);
        live.setSample(0, i, x);
        live.setSample(1, i, x);
      }
      p->setTransportForTests(transportStart + block * 512 / 48000., true);
      p->processBlock(live, midi);
    }
    juce::Thread::sleep(1);
    juce::Timer::callPendingTimersSynchronously();
    if (done())
      return true;
  }
  return false;
}
auto sine(float amplitude, double hz = 997) {
  return [=](int64_t n) { return amplitude * float(std::sin(2 * aa::pi * hz * double(n) / 48000)); };
}
void setParam(PluginProcessor &p, const char *id, float value) {
  auto *d = new juce::DynamicObject();
  d->setProperty("type", "param");
  d->setProperty("id", id);
  d->setProperty("value", value);
  p.command(d);
}
// The control layer: host parameters steer the automatic plan; neutral controls reproduce it.
void controlTests() {
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  quickListen(p);
  require(p.getParameters().size() == (PluginProcessor::master ? 30 : 14), "Host parameters: Bypass plus the controls");
  require(PluginProcessor::master || (p.parameter("deEss") && p.getParameters().getLast() == p.parameter("deEss")), "De-ess is the newest control and stands last");
  require(p.getParameters()[0]->getName(32) == "Bypass" && p.parameter("intensity") && p.parameter("width"), "Control parameters exist");
  require(PluginProcessor::master ? (p.parameter("style") && p.parameter("profile") && p.parameter("loud") && p.parameter("calm"))
                                  : (p.parameter("focus") && p.parameter("punch") && p.parameter("role")),
          "Product-specific controls exist");
  p.prepareToPlay(48000, 512);
  bool committed = runLive({{&p, sine(.04f)}}, [&] { return p.currentPlan().committed; });
  require(committed, "Automatic pass with neutral controls");
  const aa::Settings autoPlan = p.currentPlan().settings, effective = p.effectiveSettings();
  require(std::memcmp(&autoPlan, &effective, sizeof(aa::Settings)) == 0 || std::abs(effective.matchDb) > 0 ||
              std::memcmp(&autoPlan, &effective, sizeof(aa::Settings) - sizeof(bool) * 3 - sizeof(float)) == 0,
          "Neutral controls play the automatic plan");
  const auto version = p.currentPlan().version;
  // A macro control changes the effective settings without a new pass.
  setParam(p, "intensity", 0);
  pump(100);
  require(p.currentPlan().version == version, "Intensity does not create a new pass");
  require(p.effectiveSettings().ratio == 1 && p.effectiveSettings().gainDb == autoPlan.gainDb, "Intensity 0 removes corrective amounts, keeps the level");
  setParam(p, "intensity", 1);
  setParam(p, "input", 3);
  pump(100);
  require(std::abs(p.effectiveSettings().gainDb - (autoPlan.gainDb + 3)) < .01f, "Input trim adds to the gain stage");
  setParam(p, "input", 0);
  if (PluginProcessor::master) {
    // Style and profile re-decide from the stored analysis instantly, with Undo.
    setParam(p, "style", 3); // Warm
    pump(100);
    require(p.currentPlan().version == version + 1, "A style choice is a new, undoable pass");
    bool warm = false;
    for (auto &r : p.currentPlan().reasons)
      warm = warm || r.find("Style Warm") != std::string::npos;
    require(warm, "The style is explained in the plan");
    setParam(p, "profile", 7); // Classical
    pump(100);
    require(p.currentPlan().settings.target == -23 && p.effectiveSettings().ceiling == -3, "Delivery profile constrains goal and ceiling");
    send(p, "undo");
    pump();
    require(p.currentPlan().version == version + 3 && p.isHolding(), "Undo restores the previous pass and holds");
    setParam(p, "profile", 0);
    setParam(p, "style", 0);
    setParam(p, "loud", 4);
    setParam(p, "calm", 1);
    setParam(p, "limiter", 0);
    setParam(p, "truePeak", 0);
    pump(100);
    require(std::abs(p.effectiveSettings().gainDb - (p.currentPlan().settings.gainDb + 4)) < .01f, "Loud adds drive");
    require(p.effectiveSettings().dynamicDepth[3] >= 5.99f && !p.effectiveSettings().limiterOn && !p.effectiveSettings().truePeak,
            "Calm, limiter and true-peak switches reach the engine");
    setParam(p, "loud", 0);
    setParam(p, "calm", 0);
    setParam(p, "limiter", 1);
    setParam(p, "truePeak", 1);
    pump(100);
  } else {
    setParam(p, "role", 3); // Bass
    pump(100);
    require(p.currentPlan().version == version + 1 && p.currentPlan().settings.hpf == 20, "A role choice re-decides: a declared bass keeps its low end");
    setParam(p, "role", 0);
    pump(100);
  }
  // Manual fields and module locks survive a new analysis pass.
  {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", "gainDb");
    d->setProperty("value", 3.f);
    p.command(d);
    require(p.effectiveSettings().gainDb == 3 && p.currentManual().held(aa::fieldIndex("gainDb")), "A manual field overrides the plan");
    d = new juce::DynamicObject();
    d->setProperty("type", "lock");
    d->setProperty("group", "compressor");
    d->setProperty("value", true);
    p.command(d);
    require(aa::groupLocked(p.currentManual(), "compressor"), "Module lock holds every field of the group");
    const float lockedRatio = p.effectiveSettings().ratio;
    send(p, "auto");
    committed = runLive({{&p, sine(.2f)}}, [&] { return p.currentStage() == PluginProcessor::Stage::Stable; }, 60000);
    require(committed, "Re-analysis with locks completes");
    require(!p.currentManual().held(aa::fieldIndex("gainDb")) && p.effectiveSettings().ratio == lockedRatio && aa::groupLocked(p.currentManual(), "compressor"), "A pressed Auto re-decides plain tweaks and keeps locked modules");
    d = new juce::DynamicObject();
    d->setProperty("type", "module");
    d->setProperty("group", "eq");
    d->setProperty("value", false);
    p.command(d);
    require(!p.effectiveSettings().eqOn && p.effectiveSettings().hpf == 20, "Module bypass holds the group at neutral");
    d = new juce::DynamicObject();
    d->setProperty("type", "module");
    d->setProperty("group", "eq");
    d->setProperty("value", true);
    p.command(d);
    require(p.effectiveSettings().eqOn, "Module enable releases the group");
    d = new juce::DynamicObject();
    d->setProperty("type", "release");
    d->setProperty("field", "gainDb");
    p.command(d);
    require(p.effectiveSettings().gainDb == p.currentPlan().settings.gainDb, "Releasing a field returns it to the plan");
  }
  // Snapshots A/B/C hold separate control sets.
  setParam(p, "width", -.5f);
  pump(60);
  {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "slot");
    d->setProperty("value", 1);
    p.command(d);
    pump(60);
    require(p.currentSlot() == 1 && p.currentControls().width == 0, "Snapshot B starts neutral");
    d = new juce::DynamicObject();
    d->setProperty("type", "slot");
    d->setProperty("value", 0);
    p.command(d);
    pump(60);
    require(p.currentSlot() == 0 && std::abs(p.currentControls().width + .5f) < .01f, "Snapshot A keeps its controls");
  }
  // State schema 6 round trip: controls, manual fields, snapshot, mode, analysis features.
  {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", "deess");
    d->setProperty("value", .3f);
    p.command(d);
    d = new juce::DynamicObject();
    d->setProperty("type", "mode");
    d->setProperty("value", "expert");
    p.command(d);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    send(p, "reset");
    pump(60);
    require(p.currentControls().width == 0 && !p.currentManual().any(), "Reset clears controls and manual values");
    p.setStateInformation(state.getData(), int(state.getSize()));
    pump(60);
    require(std::abs(p.currentControls().width + .5f) < .01f && p.effectiveSettings().deess == .3f &&
                p.snapshot()["uiMode"].toString() == "expert" && p.currentPlan().committed,
            "Schema 6 restores controls, manual fields, mode and the plan");
    if (PluginProcessor::master) {
      const auto v = p.currentPlan().version;
      send(p, "auto");
      send(p, "auto"); // cancel -> hold; then a style change must still re-decide from restored features
      p.command([] { auto *o = new juce::DynamicObject(); o->setProperty("type", "auto"); return o; }());
      pump(60);
      setParam(p, "style", 6); // Dynamic
      pump(100);
      require(p.currentPlan().version > v && p.currentPlan().settings.ratio <= 1.15f, "Restored analysis features allow re-deciding without new audio");
    }
  }
  // Reference recording: measured on the worker, matched conservatively, explained.
  {
    juce::TemporaryFile temp(".wav");
    auto file = temp.getFile();
    auto stream = file.createOutputStream();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), 48000, 2, 24, {}, 0));
    require(writer != nullptr, "Create reference fixture");
    stream.release();
    juce::AudioBuffer<float> source(2, 5 * 48000);
    for (int i = 0; i < source.getNumSamples(); ++i)
      for (int c = 0; c < 2; ++c)
        source.setSample(c, i, .1f * float(std::sin(2 * aa::pi * 8000 * i / 48000)) + .05f * float(std::sin(2 * aa::pi * 200 * i / 48000)));
    require(writer->writeFromAudioSampleBuffer(source, 0, source.getNumSamples()), "Write reference fixture");
    writer.reset();
    p.setReferenceFile(file);
    for (int i = 0; i < 1000 && !p.hasReference(); ++i)
      pump(10);
    require(p.hasReference(), "Reference measured by the worker");
    pump(200);
    bool matched = false;
    for (auto &r : p.currentPlan().reasons)
      matched = matched || r.find("reference") != std::string::npos || r.find("Matched the tonal balance") != std::string::npos;
    require(matched, "Reference matching is applied and explained");
    require(bool(p.snapshot()["context"]["reference"]["valid"]), "Reference reported to the interface");
    p.clearReference();
    pump(100);
    require(!p.hasReference(), "Reference cleared");
    p.setReferenceFile(file.getSiblingFile("absent-reference.wav"));
    pump(300);
    require(!p.hasReference() && p.snapshot()["message"].toString().isNotEmpty(), "A missing reference reports an error");
  }
  p.releaseResources();
}
// Exhaustive surface check: every field can be set and released through the bridge, every module
// bypassed and re-enabled, every group locked and unlocked, every host parameter driven to its
// extremes and read back, and a manual value audibly changes the processed audio.
// Tracks: the compressor keyed from the sidechain input bus (0.8.0).
void sidechainTests() {
  if (PluginProcessor::master)
    return;
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  quickListen(p);
  require(p.getBusCount(true) == 2, "Auto Mixer offers a sidechain input bus");
  auto layout = p.getBusesLayout();
  layout.inputBuses.set(1, juce::AudioChannelSet::stereo());
  require(p.setBusesLayout(layout), "The sidechain bus accepts a stereo signal");
  p.prepareToPlay(48000, 512);
  for (auto [field, value] : std::vector<std::pair<const char *, float>>{{"sidechain", 1}, {"scAmount", 1}, {"scDepth", 10}, {"threshold", -40}, {"ratio", 4}}) {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", field);
    d->setProperty("value", value);
    p.command(d);
  }
  juce::AudioBuffer<float> buffer(4, 512);
  juce::MidiBuffer midi;
  for (int block = 0; block < 120; ++block) {
    for (int i = 0; i < 512; i++) {
      const float main = .001f * float(std::sin(2 * aa::pi * 220. * double(block * 512 + i) / 48000));
      const float key = .5f * float(std::sin(2 * aa::pi * 110. * double(block * 512 + i) / 48000));
      buffer.setSample(0, i, main);
      buffer.setSample(1, i, main);
      buffer.setSample(2, i, key);
      buffer.setSample(3, i, key);
    }
    p.processBlock(buffer, midi);
    juce::Timer::callPendingTimersSynchronously();
  }
  const juce::var snap = p.snapshot();
  const float gr = float(snap["compressorDb"]);
  if (!(gr > 2 && gr <= 10.05f))
    throw std::runtime_error("A sidechain signal must drive the compressor while the track is quiet, capped by the duck depth (got " + std::to_string(gr) + " dB)");
  require(bool(snap["sidechainBus"]) && float(snap["sidechainDb"]) > -20, "The sidechain level and presence are reported");
  // Key amount 0 returns the detector to the track itself: no reduction from the key.
  auto *d = new juce::DynamicObject();
  d->setProperty("type", "set");
  d->setProperty("field", "scAmount");
  d->setProperty("value", 0.f);
  p.command(d);
  for (int block = 0; block < 120; ++block) {
    p.processBlock(buffer, midi);
    juce::Timer::callPendingTimersSynchronously();
  }
  require(float(p.snapshot()["compressorDb"]) < .5f, "Key amount 0 ignores the sidechain");
  p.releaseResources();
}
void exhaustiveTests() {
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  quickListen(p);
  p.prepareToPlay(48000, 512);
  const auto &table = aa::fields();
  const aa::Settings neutral;
  int covered = 0;
  for (size_t i = 0; i < table.size(); ++i) {
    const auto &f = table[i];
    const float before = f.get(p.effectiveSettings());
    const float wanted = f.flag ? (before >= .5f ? 0.f : 1.f) : f.lo + (f.hi - f.lo) * .73f;
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", f.id);
    d->setProperty("value", wanted);
    p.command(d);
    const float got = f.get(p.effectiveSettings());
    if (std::abs(got - (f.flag ? wanted : std::clamp(wanted, f.lo, f.hi))) > 1.e-3f)
      throw std::runtime_error(std::string("field ") + f.id + " did not take the value set through the bridge");
    require(p.currentManual().held(int(i)), "set holds the field");
    const auto view = p.snapshot();
    bool reported = false;
    for (auto &entry : *view["fields"].getArray())
      if (entry["id"].toString() == f.id)
        reported = bool(entry["held"]) && std::abs(float(entry["value"]) - got) < 1.e-3f;
    if (!reported)
      throw std::runtime_error(std::string("field ") + f.id + " is not reported as held with its value");
    d = new juce::DynamicObject();
    d->setProperty("type", "release");
    d->setProperty("field", f.id);
    p.command(d);
    if (std::abs(f.get(p.effectiveSettings()) - before) > 1.e-3f || p.currentManual().held(int(i)))
      throw std::runtime_error(std::string("field ") + f.id + " did not return to its plan value on release");
    ++covered;
  }
  require(covered == int(table.size()) && covered >= 60, "Every processing value round-trips through set / release");
  for (auto *g : aa::groups()) {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "module");
    d->setProperty("group", g);
    d->setProperty("value", false);
    p.command(d);
    for (size_t i = 0; i < table.size(); ++i)
      if (std::strcmp(table[i].group, g) == 0 && std::abs(table[i].get(p.effectiveSettings()) - aa::bypassedValue(table[i])) > 1.e-4f)
        throw std::runtime_error(std::string("module ") + g + " bypass left " + table[i].id + " active");
    bool off = false;
    const juce::var groupsView = p.snapshot(); // keep the snapshot alive while reading its arrays
    for (auto &entry : *groupsView["groups"].getArray())
      if (entry["id"].toString() == g)
        off = bool(entry["off"]);
    if (!off)
      throw std::runtime_error(std::string("module ") + g + " is not reported as bypassed");
    d = new juce::DynamicObject();
    d->setProperty("type", "module");
    d->setProperty("group", g);
    d->setProperty("value", true);
    p.command(d);
    if (aa::groupLocked(p.currentManual(), g))
      throw std::runtime_error(std::string("module ") + g + " stayed held after re-enabling");
    d = new juce::DynamicObject();
    d->setProperty("type", "lock");
    d->setProperty("group", g);
    d->setProperty("value", true);
    p.command(d);
    if (!aa::groupLocked(p.currentManual(), g))
      throw std::runtime_error(std::string("module ") + g + " did not lock");
    d = new juce::DynamicObject();
    d->setProperty("type", "lock");
    d->setProperty("group", g);
    d->setProperty("value", false);
    p.command(d);
    if (aa::groupLocked(p.currentManual(), g))
      throw std::runtime_error(std::string("module ") + g + " did not unlock");
  }
  // A value set by hand to its neutral is a manual tweak, not a bypass (0.6.0).
  {
    const aa::Field *probe = nullptr;
    for (auto &f : table)
      if (!f.flag) {
        probe = &f;
        break;
      }
    const int probeIndex = aa::fieldIndex(probe->id);
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", probe->id);
    d->setProperty("value", std::clamp(aa::bypassedValue(*probe) + (probe->hi - probe->lo) / 4, probe->lo, probe->hi));
    p.command(d);
    bool off = true, manualFlag = false, locked = true;
    {
      const juce::var view = p.snapshot();
      for (auto &entry : *view["groups"].getArray())
        if (entry["id"].toString() == juce::String(probe->group)) {
          off = bool(entry["off"]);
          manualFlag = bool(entry["manual"]);
          locked = bool(entry["locked"]);
        }
    }
    if (off || locked || !manualFlag || !p.currentManual().held(probeIndex))
      throw std::runtime_error("a value set by hand must read as manual, not as a bypass or a lock");
    // Brought back to its automatic value, the field is released (never a bypass).
    d = new juce::DynamicObject();
    d->setProperty("type", "set");
    d->setProperty("field", probe->id);
    d->setProperty("value", probe->get(p.currentPlan().settings));
    p.command(d);
    {
      const juce::var view = p.snapshot();
      for (auto &entry : *view["groups"].getArray())
        if (entry["id"].toString() == juce::String(probe->group))
          off = bool(entry["off"]);
    }
    if (off || p.currentManual().held(probeIndex))
      throw std::runtime_error("a value brought back to its automatic value must be released, not held or bypassed");
    d = new juce::DynamicObject();
    d->setProperty("type", "release");
    d->setProperty("field", probe->id);
    p.command(d);
  }
  const aa::Settings plain = p.effectiveSettings();
  for (auto &f : table)
    if (std::abs(f.get(plain) - f.get(neutral)) > 1.e-5f)
      throw std::runtime_error(std::string("after every release ") + f.id + " is " + std::to_string(f.get(plain)) + " instead of " + std::to_string(f.get(neutral)));
  require(plain.matchDb == 0 && plain.lowMono == neutral.lowMono && plain.dcFilter == neutral.dcFilter,
          "After every release the effective settings are the neutral plan again");
  // Every host parameter: extremes are accepted, read back and reflected in the controls.
  for (auto *param : p.getParameters()) {
    auto *ranged = dynamic_cast<juce::RangedAudioParameter *>(param);
    if (!ranged || ranged->getName(32) == "Bypass")
      continue;
    const auto range = ranged->getNormalisableRange();
    for (float v : {range.end, range.start, ranged->convertFrom0to1(ranged->getDefaultValue())}) {
      ranged->setValueNotifyingHost(ranged->convertTo0to1(v));
      pump(60);
      if (std::abs(ranged->convertFrom0to1(ranged->getValue()) - v) > 1.e-3f)
        throw std::runtime_error("parameter " + ranged->getName(32).toStdString() + " did not accept its value");
    }
  }
  // Back at their defaults (within the normalised-range rounding) the effective settings are the
  // neutral plan again, field by field.
  for (auto &f : table)
    if (std::abs(f.get(p.effectiveSettings()) - f.get(neutral)) > 1.e-2f * std::max(1.f, std::abs(f.get(neutral))))
      throw std::runtime_error(std::string("parameter sweep left ") + f.id + " away from neutral");
  require(std::abs(p.currentControls().intensity - 1) < 1.e-3f && std::abs(p.currentControls().midHz - 800) < 1 && p.currentControls().truePeak && p.currentControls().limiter,
          "Parameters back at their defaults leave the controls neutral");
  // A manual high-pass audibly removes a 60 Hz tone; releasing it brings the tone back.
  auto energy = [&] {
    juce::AudioBuffer<float> b(2, 512);
    juce::MidiBuffer midi;
    double e = 0;
    for (int pass = 0; pass < 40; ++pass) {
      for (int i = 0; i < 512; ++i) {
        const float x = .2f * float(std::sin(2 * aa::pi * 60 * (pass * 512 + i) / 48000));
        b.setSample(0, i, x);
        b.setSample(1, i, x);
      }
      p.processBlock(b, midi);
      if (pass >= 30)
        for (int i = 0; i < 512; ++i)
          e += b.getSample(0, i) * b.getSample(0, i);
    }
    return e;
  };
  const double open = energy();
  auto *d = new juce::DynamicObject();
  d->setProperty("type", "set");
  d->setProperty("field", "hpf");
  d->setProperty("value", 250.f);
  p.command(d);
  const double filtered = energy();
  require(filtered < open * .25, "A manual 250 Hz high-pass removes most of a 60 Hz tone");
  d = new juce::DynamicObject();
  d->setProperty("type", "release");
  d->setProperty("field", "hpf");
  p.command(d);
  require(energy() > open * .8, "Releasing the high-pass restores the tone");
  p.releaseResources();
}
void autonomousTests() {
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  quickListen(p);
  require(p.getParameters().size() == (PluginProcessor::master ? 30 : 14) && p.getParameters()[0]->getName(32) == "Bypass",
          "Bypass is the first host parameter; the rest are neutral controls");
  require(!p.currentPlan().committed && statusOf(p) == "waiting", "Fresh instance waits for audio");
  p.prepareToPlay(48000, 512);
  // No command is sent: analysis starts from the audio alone and commits after 20 active seconds.
  bool committed = runLive({{&p, sine(.04f)}}, [&] { return p.currentPlan().committed; });
  require(committed, "Autonomous pass commits without any user action");
  require(std::abs(gainOf(p)) > .5f, "Committed plan changes the level from measurements");
  require(p.currentPlan().rules == aa::rulesVersion && p.currentPlan().version == 1, "Plan is versioned");
  require(statusOf(p) == "verifying", "Verification follows the commit");
  bool verified = runLive({{&p, sine(.04f)}}, [&] { return p.currentStage() == PluginProcessor::Stage::Stable; });
  if (!verified || !p.currentPlan().verified)
    dump("verification", p);
  require(verified && p.currentPlan().verified, "Before/after verification completes and marks the plan");
  require(p.snapshot()["verification"].toString().isNotEmpty(), "Verification note is reported");
  const float committedGain = gainOf(p);
  // Stable: continued playback does not chase the settings.
  runLive({{&p, sine(.04f)}}, [] { return false; }, 400);
  require(gainOf(p) == committedGain, "Committed settings stay fixed during playback");
  // Undo restores the neutral plan and holds automatic analysis.
  require(bool(p.snapshot()["canUndo"]), "Undo offered after a pass");
  send(p, "undo");
  pump();
  require(gainOf(p) == 0 && p.isHolding(), "Undo restores previous settings and pauses analysis");
  runLive({{&p, sine(.04f)}}, [] { return false; }, 300);
  require(!p.currentPlan().committed && statusOf(p) == "paused", "No automatic re-analysis while holding");
  // Auto button runs a fresh pass; a second press during listening cancels it.
  send(p, "auto");
  require(statusOf(p) == "listening", "Auto starts a new pass");
  send(p, "auto");
  require(statusOf(p) == "paused" && !p.currentPlan().committed, "Pressing again cancels and holds");
  send(p, "auto");
  committed = runLive({{&p, sine(.04f)}}, [&] { return p.currentPlan().committed; });
  require(committed && std::abs(gainOf(p) - committedGain) < .01f, "Re-analysis of identical audio reproduces the plan");
  // Bypass is a real host parameter driven from the interface.
  {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "bypass");
    d->setProperty("value", true);
    p.command(d);
    require(p.bypassParam->get(), "Bypass command sets the host parameter");
    d = new juce::DynamicObject();
    d->setProperty("type", "bypass");
    d->setProperty("value", false);
    p.command(d);
  }
  // State: schema 4 round trip keeps the plan and the undo history.
  juce::MemoryBlock state;
  p.getStateInformation(state);
  send(p, "undo");
  pump();
  require(gainOf(p) == 0, "Undo before restore");
  p.setStateInformation(state.getData(), int(state.getSize()));
  require(std::abs(gainOf(p) - committedGain) < .01f && p.currentPlan().committed &&
              p.currentStage() == PluginProcessor::Stage::Stable && bool(p.snapshot()["canUndo"]),
          "Schema 4 state restores the committed plan, stage and undo");
  p.setStateInformation("invalid", 7);
  require(std::abs(gainOf(p) - committedGain) < .01f, "Invalid state leaves settings intact");
  // Migration from a 0.1.0 project (schema 3 parameter list).
  {
    juce::ValueTree legacy("AutoAudio");
    legacy.setProperty("schema", 3, nullptr);
    auto param = [&](const char *id, float value) {
      juce::ValueTree e("PARAM");
      e.setProperty("id", id, nullptr);
      e.setProperty("value", value, nullptr);
      legacy.addChild(e, -1, nullptr);
    };
    param("gain_db", 2.5f);
    param("hpf_hz", 60);
    param("ratio", 2);
    param("genre", 4);
    param("target_lufs", -10);
    param("bypass", 0);
    auto xml = legacy.createXml();
    juce::MemoryBlock blob;
    juce::AudioProcessor::copyXmlToBinary(*xml, blob);
    p.setStateInformation(blob.getData(), int(blob.getSize()));
    require(std::abs(gainOf(p) - 2.5f) < .01f && p.currentPlan().settings.hpf == 60 &&
                p.currentPlan().settings.ratio == 2 && p.currentPlan().committed,
            "Schema 1-3 parameters migrate into a committed plan");
    require(p.currentPlan().settings.lpf == 20000 && p.currentPlan().settings.humHz == 0 &&
                !p.currentPlan().settings.declick && p.currentPlan().settings.saturationDb == 0,
            "Revision-5 stages default to off for migrated projects");
    require(p.currentPlan().settings.target == -10 || PluginProcessor::master == false,
            "Legacy loudness target is retained only as a record");
    require(!p.snapshot()["reasons"].getArray()->isEmpty(), "Migration is explained");
  }
  p.releaseResources();
}
// One track, a group of tracks, or the whole song (rules 18, bridge 7): chosen on the landing page
// or in the header, kept with the project. An instance on a bus mixes the sum it hears and takes no
// part in the session of the tracks.
void scopeTests() {
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  auto send = [](PluginProcessor &q, const char *type, const char *value) {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", type);
    d->setProperty("value", value);
    q.command(d);
  };
  auto has = [](const aa::Plan &plan, const char *words) {
    for (auto &r : plan.reasons)
      if (r.find(words) != std::string::npos)
        return true;
    return false;
  };
  require(p.snapshot()["mixScope"].toString() == "track", "A new instance stands on one track");
  if (PluginProcessor::master) {
    send(p, "scope", "song");
    require(p.snapshot()["mixScope"].toString() == "track", "Auto Master has no scope: it is the master");
    return;
  }
  quickListen(p);
  p.prepareToPlay(48000, 512);
  // The whole song chosen on the landing page: it needs no choice between a voice and an instrument.
  send(p, "scope", "song");
  require(p.snapshot()["mixScope"].toString() == "song" && p.snapshot()["mixKind"].toString() == "instrument" && bool(p.snapshot()["mixKindChosen"]) && !p.currentPlan().committed,
          "The whole song is chosen before any audio is heard, and with it the page leaves the landing");
  const bool committed = runLive({{&p, sine(.2f, 220)}}, [&] { return p.currentPlan().committed && p.currentStage() == PluginProcessor::Stage::Stable; });
  require(committed && has(p.currentPlan(), "Mixing the whole song") && p.currentPlan().settings.liveKind == 0 && p.currentPlan().settings.rider == 0 && p.currentPlan().rules == aa::rulesVersion,
          "On the song bus the sum is mixed, with nothing that belongs to one track");
  require(!aa::session::Registry::instance().find(p.node->id) && int(p.snapshot()["session"]["tracks"]) == 1 && !bool(p.snapshot()["session"]["coordinator"]),
          "An instance on a bus is not one of the tracks of the session");
  // Switched in the header: decided again at once from what was already heard.
  const auto version = p.currentPlan().version;
  send(p, "scope", "group");
  require(p.snapshot()["mixScope"].toString() == "group" && p.currentPlan().version == version + 1 && has(p.currentPlan(), "Mixing a group of instruments") && !has(p.currentPlan(), "Mixing the whole song"),
          "A group of instruments is decided again without new listening");
  send(p, "kind", "vocal");
  require(has(p.currentPlan(), "Mixing a group of voices") && p.currentPlan().version == version + 2 && !p.currentPlan().settings.declick, "With vocal mixing the group is a group of voices");
  send(p, "scope", "group");
  require(p.currentPlan().version == version + 2, "Choosing what is already chosen changes nothing");
  // Kept with the project.
  juce::MemoryBlock state;
  p.getStateInformation(state);
  {
    auto restored = std::make_unique<PluginProcessor>();
    restored->setStateInformation(state.getData(), int(state.getSize()));
    require(restored->snapshot()["mixScope"].toString() == "group" && restored->snapshot()["mixKind"].toString() == "vocal" && has(restored->currentPlan(), "Mixing a group of voices"),
            "The scope is saved with the project");
  }
  // Back on one track it joins the tracks again.
  send(p, "scope", "track");
  require(p.snapshot()["mixScope"].toString() == "track" && !has(p.currentPlan(), "Mixing a group") && has(p.currentPlan(), "Vocal mixing"), "One track again: decided as a track");
  runLive({{&p, sine(.2f, 220)}}, [&] { return bool(aa::session::Registry::instance().find(p.node->id)); }, 20000);
  require(bool(aa::session::Registry::instance().find(p.node->id)), "and it is a track of the session again");
  p.getStateInformation(state);
  {
    auto restored = std::make_unique<PluginProcessor>();
    restored->setStateInformation(state.getData(), int(state.getSize()));
    require(restored->snapshot()["mixScope"].toString() == "track", "A track is saved as a track");
  }
  send(p, "scope", "nonsense");
  require(p.snapshot()["mixScope"].toString() == "track", "An unknown scope is ignored");
}
// Vocal or instrument mixing (rules 17): chosen on the landing page before or after a pass, kept
// with the project, and read from the plan for a project saved before 2.4.0.
void kindTests() {
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  auto choose = [](PluginProcessor &q, const char *kind) {
    auto *d = new juce::DynamicObject();
    d->setProperty("type", "kind");
    d->setProperty("value", kind);
    q.command(d);
  };
  auto has = [](const aa::Plan &plan, const char *words) {
    for (auto &r : plan.reasons)
      if (r.find(words) != std::string::npos)
        return true;
    return false;
  };
  require(p.snapshot()["mixKind"].toString().isEmpty(), "A new instance has no kind of mixing yet");
  if (PluginProcessor::master) {
    choose(p, "vocal");
    require(p.snapshot()["mixKind"].toString().isEmpty(), "Auto Master has no kinds of mixing");
    return;
  }
  quickListen(p);
  p.prepareToPlay(48000, 512);
  // Chosen before anything was heard: it applies to the first pass.
  choose(p, "vocal");
  require(p.snapshot()["mixKind"].toString() == "vocal" && !p.currentPlan().committed, "The choice is taken before any audio is heard");
  const bool committed = runLive({{&p, sine(.04f, 440)}}, [&] { return p.currentPlan().committed && p.currentStage() == PluginProcessor::Stage::Stable; });
  require(committed && has(p.currentPlan(), "Vocal mixing") && p.currentPlan().settings.liveKind == 1 && p.currentPlan().settings.declick,
          "A track under vocal mixing is treated as a voice, whatever it measures like");
  require(p.snapshot()["character"].toString().startsWith("Voice"), "The description says voice");
  // Switched with the tab: decided again at once from what was already heard.
  const auto version = p.currentPlan().version;
  choose(p, "instrument");
  require(p.snapshot()["mixKind"].toString() == "instrument" && p.currentPlan().version == version + 1 && has(p.currentPlan(), "Instrument mixing") &&
              !has(p.currentPlan(), "Vocal mixing") && p.currentPlan().settings.liveKind != 1 && p.currentPlan().settings.deess == 0 && p.currentPlan().settings.breathDb == 0,
          "Switching to instrument mixing decides again without new listening and drops every voice treatment");
  require(!p.snapshot()["character"].toString().contains("Voice"), "The description no longer says voice");
  choose(p, "instrument");
  require(p.currentPlan().version == version + 1, "Choosing what is already chosen changes nothing");
  // The De-ess control acts on top of the plan.
  choose(p, "vocal");
  const float automatic = p.effectiveSettings().deess;
  setParam(p, "deEss", 1);
  require(p.effectiveSettings().deess >= automatic + .2f && p.currentControls().deess == 1, "De-ess up adds de-essing");
  setParam(p, "deEss", -1);
  require(p.effectiveSettings().deess == 0, "De-ess down removes it");
  setParam(p, "deEss", 0);
  // Kept with the project.
  juce::MemoryBlock state;
  p.getStateInformation(state);
  auto restored = std::make_unique<PluginProcessor>();
  restored->setStateInformation(state.getData(), int(state.getSize()));
  require(restored->snapshot()["mixKind"].toString() == "vocal", "The kind of mixing is saved with the project");
  // A project saved before 2.4.0 has none: the tab shows what its plan treated the track as, and nothing is decided again.
  if (auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()))) {
    xml->removeAttribute("mixKind");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary(*xml, old);
    auto older = std::make_unique<PluginProcessor>();
    older->setStateInformation(old.getData(), int(old.getSize()));
    require(older->snapshot()["mixKind"].toString() == "vocal" && !bool(older->snapshot()["mixKindChosen"]) && bool(restored->snapshot()["mixKindChosen"]) &&
                older->currentPlan().version == p.currentPlan().version,
            "An older project opens on the tab its plan belongs to, as something shown and not yet chosen, with its plan untouched");
  }
  // The landing page's hint: the name of the track says more than a few seconds of audio.
  auto named = std::make_unique<PluginProcessor>();
  juce::AudioProcessor::TrackProperties properties;
  properties.name = "Lead Vox";
  named->updateTrackProperties(properties);
  require(named->snapshot()["suggestedKind"].toString() == "vocal" && named->snapshot()["suggestedBy"].toString() == "name", "A track named like a voice is suggested as one");
  properties.name = "Kick";
  named->updateTrackProperties(properties);
  require(named->snapshot()["suggestedKind"].toString() == "instrument", "A track named like an instrument is suggested as one");
  p.releaseResources();
}
// Two tracks carry the same bass in opposite polarity (a DI and an amplifier wired the other way
// round): the one that joined later is turned over, the other is left alone (DSP revision 16).
void polarityTests() {
  if (PluginProcessor::master)
    return;
  auto a = std::make_unique<PluginProcessor>(), b = std::make_unique<PluginProcessor>(), c = std::make_unique<PluginProcessor>();
  for (auto *p : {a.get(), b.get(), c.get()})
    p->prepareToPlay(48000, 512);
  auto turned = [](PluginProcessor &p) { return bool(p.snapshot()["polarity"]); };
  auto bass = [](float sign) {
    return [=](int64_t n) {
      const double t = double(n) / 48000;
      return sign * (.1f * float(std::sin(2 * aa::pi * 82.4 * t)) + .04f * float(std::sin(2 * aa::pi * 164.8 * t + .7)));
    };
  };
  const bool done = runLive({{a.get(), bass(1)}, {b.get(), bass(-1)}, {c.get(), sine(.05f, 110)}}, [&] { return turned(*a) != turned(*b); }, 30000);
  require(done, "Of two tracks that cancel in the low end exactly one is turned over");
  require(!turned(*c), "An unrelated track keeps its polarity");
  // It stays that way, and it is saved with the project.
  const bool flippedA = turned(*a);
  runLive({{a.get(), bass(1)}, {b.get(), bass(-1)}, {c.get(), sine(.05f, 110)}}, [] { return false; }, 9000, 400);
  require(turned(*a) == flippedA && turned(*a) != turned(*b), "The corrected pair is stable");
  juce::MemoryBlock state;
  (flippedA ? a : b)->getStateInformation(state);
  auto restored = std::make_unique<PluginProcessor>();
  restored->setStateInformation(state.getData(), int(state.getSize()));
  require(bool(restored->snapshot()["polarity"]), "The polarity is saved with the project");
  for (auto *p : {a.get(), b.get(), c.get()})
    p->releaseResources();
}
// The result page is written, names the track and carries the decisions.
void reportTests() {
  auto p = std::make_unique<PluginProcessor>();
  quickListen(*p);
  p->prepareToPlay(48000, 512);
  runLive({{p.get(), sine(.05f, 440)}}, [&] { return p->currentPlan().committed; }, 20000);
  require(p->currentPlan().committed, "A plan is committed before the result page is written");
  const juce::File file = p->writeReport(false);
  require(file.existsAsFile(), "The result page is written");
  const juce::String html = file.loadFileAsString();
  require(html.contains("What was done, and why") && html.contains(PluginProcessor::master ? "Auto Master" : "Auto Mixer") && html.contains(aa::productVersion) &&
              html.contains(juce::String(p->currentPlan().reasons.front()).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").substring(0, 30)),
          "The result page names the product and carries the decisions in words");
  require(!html.contains("<script"), "The result page is a plain page without scripts");
  file.deleteFile();
  p->releaseResources();
}
// A track that carries the same source 2 ms earlier than another (a DI against a microphone) is
// delayed until the two line up; the late one is left alone (DSP revision 17).
void alignTests() {
  if (PluginProcessor::master)
    return;
  auto early = std::make_unique<PluginProcessor>(), late = std::make_unique<PluginProcessor>();
  for (auto *p : {early.get(), late.get()})
    p->prepareToPlay(48000, 512);
  auto source = [](int delay) {
    return [=](int64_t n) {
      const double t = double(n - delay) / 48000;
      return .1f * float(std::sin(2 * aa::pi * 98 * t)) + .05f * float(std::sin(2 * aa::pi * 247 * t + .4)) + .03f * float(std::sin(2 * aa::pi * 611 * t + 1.1));
    };
  };
  auto delayOf = [](PluginProcessor &p) { return double(p.snapshot()["alignMs"]); };
  const bool done = runLive({{early.get(), source(0)}, {late.get(), source(96)}}, [&] { return delayOf(*early) > .1; }, 30000, 700);
  require(done, "The track that arrives early is delayed");
  require(std::abs(delayOf(*early) - 2.0) < .12 && delayOf(*late) == 0, "It is delayed by the 2 ms it was early, and the late track is left alone");
  runLive({{early.get(), source(0)}, {late.get(), source(96)}}, [] { return false; }, 9000, 1100);
  require(std::abs(delayOf(*early) - 2.0) < .12 && delayOf(*late) == 0 && !bool(early->snapshot()["polarity"]) && !bool(late->snapshot()["polarity"]),
          "The aligned pair is stable and no polarity is turned");
  juce::MemoryBlock state;
  early->getStateInformation(state);
  auto restored = std::make_unique<PluginProcessor>();
  restored->setStateInformation(state.getData(), int(state.getSize()));
  require(std::abs(double(restored->snapshot()["alignMs"]) - delayOf(*early)) < .03, "The delay is saved with the project");
  for (auto *p : {early.get(), late.get()})
    p->releaseResources();
}
void sessionTests() {
  if (PluginProcessor::master)
    return;
  auto a = std::make_unique<PluginProcessor>(), b = std::make_unique<PluginProcessor>(),
       far = std::make_unique<PluginProcessor>();
  for (auto *p : {a.get(), b.get(), far.get()}) {
    quickListen(*p);
    p->prepareToPlay(48000, 512);
  }
  // `far` plays at another transport position: a different project, never grouped.
  std::vector<std::pair<PluginProcessor *, std::function<float(int64_t)>>> items = {
      {a.get(), sine(.04f, 440)}, {b.get(), sine(.02f, 3000)}};
  juce::AudioBuffer<float> farBuffer(2, 512);
  juce::MidiBuffer midi;
  bool done = runLive(items, [&] {
    for (int i = 0; i < 512; i++)
      farBuffer.setSample(0, i, .03f), farBuffer.setSample(1, i, .03f);
    far->setTransportForTests(900, true);
    far->processBlock(farBuffer, midi);
    return a->currentPlan().fromSession && b->currentPlan().fromSession &&
           a->currentStage() == PluginProcessor::Stage::Stable && b->currentStage() == PluginProcessor::Stage::Stable;
  }, 60000);
  if (!done) {
    dump("session a", *a);
    dump("session b", *b);
    dump("session far", *far);
  }
  require(done, "Co-playing instances discover each other and apply a session balance");
  require(!far->currentPlan().fromSession, "An instance at another transport position is never balanced with them");
  // The session reaches the interface as two figures (bridge 5): how many tracks play together and
  // whether this instance works out the balance.
  const juce::var viewA = a->snapshot(), viewB = b->snapshot(), viewFar = far->snapshot();
  if (int(viewA["session"]["tracks"]) != 2) {
    std::cerr << "tracks in a's view: " << int(viewA["session"]["tracks"]) << "\n";
    std::cerr << "ids: a=" << a->node->id << " b=" << b->node->id << " far=" << far->node->id << "\n";
    auto &reg = aa::session::Registry::instance();
    const auto now = juce::Time::currentTimeMillis();
    std::cerr << "registry size=" << reg.size() << " now=" << now << "\n";
    for (auto *p : {a.get(), b.get(), far.get()})
      if (auto s = reg.find(p->node->id))
        std::cerr << "  " << p->node->id << " heartbeat age=" << (now - s->heartbeatMs) << " transport=" << s->transportSeconds
                  << " playing=" << s->playing << " stable=" << s->stable << " planVersion=" << s->plan.version << "\n";
      else
        std::cerr << "  " << p->node->id << " NOT IN REGISTRY\n";
    auto g = reg.group(a->node->id, now);
    std::cerr << "group(a) size=" << g.size() << "\n";
  }
  require(int(viewA["session"]["tracks"]) == 2 && int(viewB["session"]["tracks"]) == 2 && int(viewFar["session"]["tracks"]) == 1,
          "Session view counts the co-playing tracks");
  require(bool(viewA["session"]["coordinator"]) != bool(viewB["session"]["coordinator"]) && !bool(viewFar["session"]["coordinator"]),
          "Exactly one instance of the session is elected coordinator");
  require(viewA["tracks"].isVoid(), "The list of tracks of bridge 4 is gone from the state");
  // The live state carries the meters and nothing that only a pass can change.
  {
    const juce::var live = a->liveSnapshot();
    require(bool(live["partial"]) && live["peaks"].size() == 4 && live["before"].isObject() && live["after"].isObject() && live.hasProperty("progress") &&
                live["controls"].isVoid() && live["fields"].isVoid() && live["reasons"].isVoid(),
            "The live state holds what moves with the audio, not controls, fields or reasons");
  }
  // A session pass runs once per configuration: plans stay fixed while playback continues.
  const auto va = a->currentPlan().version, vb = b->currentPlan().version;
  runLive(items, [] { return false; }, 500);
  require(a->currentPlan().version == va && b->currentPlan().version == vb, "Session balance does not repeat for an unchanged configuration");
  // A track joins: the session is balanced again for all three. A track the new balance leaves as
  // it was (within a tenth of a dB) is not committed, measured and verified all over again.
  {
    auto c = std::make_unique<PluginProcessor>();
    quickListen(*c);
    c->prepareToPlay(48000, 512);
    auto three = items;
    three.push_back({c.get(), sine(.03f, 1200)});
    const aa::Plan beforeA = a->currentPlan(), beforeB = b->currentPlan();
    const bool joined = runLive(three, [&] {
      return c->currentPlan().fromSession && c->currentStage() == PluginProcessor::Stage::Stable && a->currentStage() == PluginProcessor::Stage::Stable &&
             b->currentStage() == PluginProcessor::Stage::Stable && int(a->snapshot()["session"]["tracks"]) == 3;
    }, 60000);
    require(joined, "A third track joins the session and is balanced with it");
    auto kept = [](const PluginProcessor &p, const aa::Plan &before) {
      const auto &now = p.currentPlan();
      const bool sameSound = std::abs(now.settings.gainDb - before.settings.gainDb) < .1f && std::abs(now.settings.pan - before.settings.pan) < .004f &&
                             now.settings.dynamicDepth == before.settings.dynamicDepth;
      return now.fromSession && (!sameSound || now.version == before.version);
    };
    require(kept(*a, beforeA) && kept(*b, beforeB), "A track that the new balance leaves as it was keeps its pass: nothing is committed again");
    c->releaseResources();
  }
  // A track whose analysis is refined while a session balance plays hands the finer analysis to
  // the session and keeps playing the balance until the answer is there: it never falls back to
  // its own level in between. (b becomes 12 dB louder; after a minute more its analysis differs.)
  {
    // The third track has left: let the two that remain be balanced as a pair again first.
    runLive(items, [] { return false; }, 400);
    runLive(items, [&] { return int(a->snapshot()["session"]["tracks"]) == 2 && a->currentStage() == PluginProcessor::Stage::Stable &&
                                b->currentStage() == PluginProcessor::Stage::Stable; }, 20000);
    std::vector<std::pair<PluginProcessor *, std::function<float(int64_t)>>> louder = {{a.get(), sine(.04f, 440)}, {b.get(), sine(.08f, 3000)}};
    const auto versionB = b->currentPlan().version;
    const float gainB = b->currentPlan().settings.gainDb;
    bool fellBack = false;
    const bool refined = runLive(louder, [&] {
      fellBack = fellBack || !b->currentPlan().fromSession || !a->currentPlan().fromSession;
      return b->currentPlan().version != versionB && std::abs(b->currentPlan().settings.gainDb - gainB) > .5f && b->currentStage() == PluginProcessor::Stage::Stable &&
             a->currentStage() == PluginProcessor::Stage::Stable;
    }, 30000);
    if (!refined) {
      dump("refine a", *a);
      dump("refine b", *b);
    }
    require(refined, "A longer listen refines the track inside the session");
    require(!fellBack, "The session balance is never dropped while a refined analysis waits for the session's answer");
  }
  // Saved and opened again: the session works out the same balance and recognises it. No track is
  // committed, measured and verified again just because the project was opened.
  {
    juce::MemoryBlock stateA, stateB;
    a->getStateInformation(stateA);
    b->getStateInformation(stateB);
    const aa::Plan savedA = a->currentPlan(), savedB = b->currentPlan();
    for (auto *p : {a.get(), b.get(), far.get()})
      p->releaseResources();
    a.reset();
    b.reset();
    far.reset();
    auto a2 = std::make_unique<PluginProcessor>(), b2 = std::make_unique<PluginProcessor>();
    a2->setStateInformation(stateA.getData(), int(stateA.getSize()));
    b2->setStateInformation(stateB.getData(), int(stateB.getSize()));
    for (auto *p : {a2.get(), b2.get()})
      p->prepareToPlay(48000, 512);
    bool verifiedAgain = false;
    runLive({{a2.get(), sine(.04f, 440)}, {b2.get(), sine(.08f, 3000)}}, [&] {
      verifiedAgain = verifiedAgain || a2->currentStage() != PluginProcessor::Stage::Stable || b2->currentStage() != PluginProcessor::Stage::Stable;
      return false;
    }, 1500);
    require(int(a2->snapshot()["session"]["tracks"]) == 2, "The reopened tracks find each other");
    if (verifiedAgain || a2->currentPlan().version != savedA.version || b2->currentPlan().version != savedB.version)
      std::cerr << "reopened: a " << savedA.version << " -> " << a2->currentPlan().version << " gain " << savedA.settings.gainDb << " -> " << gainOf(*a2) << ", b "
                << savedB.version << " -> " << b2->currentPlan().version << " gain " << savedB.settings.gainDb << " -> " << gainOf(*b2) << "\n";
    require(!verifiedAgain && a2->currentPlan().version == savedA.version && b2->currentPlan().version == savedB.version && a2->currentPlan().fromSession &&
                std::abs(gainOf(*a2) - savedA.settings.gainDb) < .01f && std::abs(gainOf(*b2) - savedB.settings.gainDb) < .01f,
            "A reopened project keeps its balance without a new pass on any track");
    // Undo on one track holds it; the other keeps its balance.
    send(*a2, "undo");
    pump();
    require(a2->isHolding() && b2->currentPlan().fromSession, "Undo affects only its own instance");
    for (auto *p : {a2.get(), b2.get()})
      p->releaseResources();
  }
}
// Two Auto Mixers on one channel, one after the other: the second one hears, bit for bit, what the
// first one puts out. It stands by (never listens, takes no part in the session) and both say so;
// when the first one is gone it works again. A track that merely plays other audio is unaffected.
void sameChannelTests() {
  if (PluginProcessor::master)
    return;
  auto first = std::make_unique<PluginProcessor>(), second = std::make_unique<PluginProcessor>(), other = std::make_unique<PluginProcessor>();
  for (auto *p : {first.get(), second.get(), other.get()}) {
    quickListen(*p);
    p->prepareToPlay(48000, 512);
  }
  juce::AudioBuffer<float> chain(2, 512), apart(2, 512);
  juce::MidiBuffer midi;
  auto run = [&](int blocks, int64_t startBlock, bool chained, const std::function<bool()> &done) {
    for (int block = 0; block < blocks; ++block) {
      const int64_t n0 = (startBlock + block) * 512;
      for (int i = 0; i < 512; i++) {
        const float x = .05f * float(std::sin(2 * aa::pi * 330 * double(n0 + i) / 48000)) + .02f * float(std::sin(2 * aa::pi * 1210.7 * double(n0 + i) / 48000));
        const float y = .04f * float(std::sin(2 * aa::pi * 97.3 * double(n0 + i) / 48000));
        chain.setSample(0, i, x), chain.setSample(1, i, x);
        apart.setSample(0, i, y), apart.setSample(1, i, y);
      }
      const double t = 30 + double(n0) / 48000;
      for (auto *p : {first.get(), second.get(), other.get()})
        p->setTransportForTests(t, true);
      if (chained)
        first->processBlock(chain, midi); // what it puts out stays in the buffer the second one gets
      second->processBlock(chain, midi);
      other->processBlock(apart, midi);
      juce::Thread::sleep(1);
      juce::Timer::callPendingTimersSynchronously();
      if (done())
        return true;
    }
    return false;
  };
  const bool found = run(4000, 0, true, [&] { return second->isStandingBy() && bool(first->snapshot()["followed"]); });
  require(found, "The second of two instances on one channel stands by, and the first one knows it is followed");
  require(!first->isStandingBy() && !other->isStandingBy() && !bool(other->snapshot()["followed"]), "Only the instance that is fed by another one stands by");
  require(statusOf(*second) == "standby" && bool(second->snapshot()["standby"]), "Standing by is reported to the interface");
  // The first one and the unrelated track go through their passes; the second one never listens.
  const bool settled = run(60000, 4000, true, [&] {
    return first->currentPlan().committed && other->currentPlan().committed && first->currentStage() == PluginProcessor::Stage::Stable &&
           other->currentStage() == PluginProcessor::Stage::Stable && first->currentPlan().fromSession && other->currentPlan().fromSession;
  });
  if (!settled) {
    dump("first", *first);
    dump("second", *second);
    dump("other", *other);
  }
  require(settled, "The first instance and another track are balanced as a session of two");
  require(!second->currentPlan().committed && second->isStandingBy() && second->currentStage() == PluginProcessor::Stage::Idle,
          "The instance that stands by never listens and commits nothing");
  require(int(first->snapshot()["session"]["tracks"]) == 2 && int(second->snapshot()["session"]["tracks"]) == 1,
          "One channel counts once in the session, however many instances sit on it");
  require(double(first->snapshot()["alignMs"]) == 0 && !bool(first->snapshot()["polarity"]),
          "The first instance is not aligned against its own copy further down the channel");
  send(*second, "auto");
  require(!second->currentPlan().committed && statusOf(*second) == "standby", "Auto does not start a pass on an instance that stands by");
  // The first one is taken off the channel: the second one hears the track itself and works.
  const bool woke = run(60000, 70000, false, [&] { return !second->isStandingBy() && second->currentPlan().committed; });
  require(woke, "When nothing feeds it any more the instance listens and commits by itself");
  for (auto *p : {first.get(), second.get(), other.get()})
    p->releaseResources();
}
void fileTests() {
  if (!PluginProcessor::master)
    return;
  juce::TemporaryFile temp(".wav");
  auto file = temp.getFile();
  auto stream = file.createOutputStream();
  juce::WavAudioFormat wav;
  std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), 48000, 2, 24, {}, 0));
  require(writer != nullptr, "Create WAV fixture");
  stream.release();
  juce::AudioBuffer<float> source(2, 6 * 48000);
  for (int i = 0; i < source.getNumSamples(); ++i)
    for (int c = 0; c < 2; ++c)
      source.setSample(c, i, .06f * float(std::sin(2 * aa::pi * 997 * i / 48000)));
  require(writer->writeFromAudioSampleBuffer(source, 0, source.getNumSamples()), "Write full audio fixture");
  writer.reset();
  auto owner = std::make_unique<PluginProcessor>();
  auto &p = *owner;
  quickListen(p);
  p.prepareToPlay(48000, 512);
  auto finish = [&] {
    for (int i = 0; i < 3000 && p.node->fileBusy.load(); ++i)
      pump(10);
    pump(50);
    require(!p.node->fileBusy, "Complete-file analysis finished");
  };
  p.startFileJob(file, false);
  finish();
  auto report = p.snapshot()["fileReport"];
  require(report["kind"].toString() == "prediction", "Worker result reaches the snapshot");
  auto in = report["input"], out = report["output"];
  require(std::abs(double(out["seconds"]) - 6) < .0001, "Correct latency and file duration");
  require(int(report["trials"]) >= 1 && int(report["trials"]) <= 3, "Bounded candidate search");
  const float target = float(report["target"]);
  require(target >= -18 && target <= -9 && std::abs(float(out["lufs"]) - target) < std::abs(float(in["lufs"]) - target),
          "Measured candidate moves toward the audio-derived goal");
  require(bool(report["peakOk"]) && float(report["limiterPeakDb"]) < 10, "Peak ceiling and limiter budget honoured");
  require(p.currentPlan().committed && p.currentPlan().verified && bool(p.snapshot()["canUndo"]),
          "Complete-file plan commits with undo");
  send(p, "undo");
  pump();
  require(!p.currentPlan().committed, "Undo restores the previous (neutral) plan");
  p.startFileJob(file, true);
  finish();
  require(p.snapshot()["fileReport"]["kind"].toString() == "verification" && !p.currentPlan().committed,
          "Export check measures without changing settings");
  p.startFileJob(file.getSiblingFile("absent-autoaudio-verify-test.wav"), false);
  finish();
  require(!p.currentPlan().committed, "Invalid file applies nothing");
  std::cout << "Complete-file result " << float(in["lufs"]) << " -> " << float(out["lufs"]) << " LUFS, "
            << float(out["truePeak"]) << " dBTP, goal " << target << " LUFS.\n";
  p.releaseResources();
}

// ----------------------------------------------------------------------------- evaluation harness
// Real material: `--stem-info <folder>` describes every audio file in a folder; `--mix-session
// <folder> <outDir> [listenSeconds]` (Auto Mixer) listens to all stems together, balances them as a
// session, renders each processed stem and the summed mix, and writes a scorecard; `--master-file
// <in.wav> <out.wav>` (Auto Master) masters a complete file, renders it and measures the result.
namespace eval {
struct Stem {
  juce::File file;
  std::string name;
  double rate = 48000;
  juce::AudioBuffer<float> audio, out;
  std::unique_ptr<PluginProcessor> p;
  float peakIn = 0, peakOut = 0;
};
std::vector<Stem> loadStems(const juce::File &folder) {
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::vector<Stem> stems;
  for (auto &f : folder.findChildFiles(juce::File::findFiles, false)) {
    if (!f.hasFileExtension("wav;mp3;flac;aif;aiff;ogg;wma;m4a"))
      continue;
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));
    if (!r) {
      std::cerr << "cannot read " << f.getFileName() << "\n";
      continue;
    }
    Stem s;
    s.file = f;
    s.name = f.getFileNameWithoutExtension().upToFirstOccurrenceOf(" - ", false, false).trim().toStdString();
    s.rate = r->sampleRate;
    s.audio.setSize(2, int(r->lengthInSamples));
    r->read(&s.audio, 0, int(r->lengthInSamples), 0, true, true);
    if (r->numChannels == 1)
      s.audio.copyFrom(1, 0, s.audio, 0, 0, s.audio.getNumSamples());
    for (int c = 0; c < 2; c++)
      s.peakIn = std::max(s.peakIn, s.audio.getMagnitude(c, 0, s.audio.getNumSamples()));
    stems.push_back(std::move(s));
  }
  std::sort(stems.begin(), stems.end(), [](const Stem &a, const Stem &b) { return a.name < b.name; });
  return stems;
}
double rmsDb(const juce::AudioBuffer<float> &b) {
  double sum = 0;
  for (int c = 0; c < b.getNumChannels(); c++)
    for (int i = 0; i < b.getNumSamples(); i++)
      sum += double(b.getSample(c, i)) * b.getSample(c, i);
  return 10 * std::log10(std::max(1.e-20, sum / std::max(1, b.getNumChannels() * b.getNumSamples())));
}
void writeWav(const juce::File &file, const juce::AudioBuffer<float> &b, double rate) {
  file.deleteFile();
  juce::WavAudioFormat wav;
  std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
  std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), rate, 2, 32, {}, 0));
  if (!writer)
    throw std::runtime_error("cannot write " + file.getFullPathName().toStdString());
  stream.release();
  writer->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
juce::var measure(const juce::File &file) {
  juce::String error;
  auto ref = aa::measureFile(file, [] { return false; }, error);
  auto *o = new juce::DynamicObject();
  o->setProperty("lufs", ref.lufs);
  o->setProperty("lra", ref.lra);
  o->setProperty("crest", ref.crest);
  o->setProperty("correlation", ref.correlation);
  o->setProperty("sideRatio", ref.sideRatio);
  juce::Array<juce::var> spec;
  for (float v : ref.spectrum)
    spec.add(v);
  o->setProperty("spectrum", spec);
  if (error.isNotEmpty())
    o->setProperty("error", error);
  return o;
}
// Level uniformity and click / mouth-noise counts of one file (the user's vocal complaint).
int vocalScan(const juce::File &file) {
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(file));
  if (!r)
    throw std::runtime_error("cannot read " + file.getFullPathName().toStdString());
  const double sr = r->sampleRate;
  juce::AudioBuffer<float> a(2, int(r->lengthInSamples));
  r->read(&a, 0, int(r->lengthInSamples), 0, true, true);
  if (r->numChannels == 1)
    a.copyFrom(1, 0, a, 0, 0, a.getNumSamples());
  const int n = a.getNumSamples();
  const auto *x = a.getReadPointer(0);
  // 400 ms window levels of active audio (> -50 dBFS): spread = 90th - 10th percentile.
  std::vector<float> levels;
  const int win = int(sr * .4);
  for (int s0 = 0; s0 + win <= n; s0 += win / 2) {
    double e = 0;
    for (int i = s0; i < s0 + win; i++)
      e += double(x[i]) * x[i];
    const float lv = float(10 * std::log10(std::max(1.e-12, e / win)));
    if (lv > -50)
      levels.push_back(lv);
  }
  // Phrase level: 1 s windows above -40 dBFS.
  std::vector<float> phrase;
  const int win1 = int(sr);
  for (int s0 = 0; s0 + win1 <= n; s0 += win1 / 2) {
    double e = 0;
    for (int i = s0; i < s0 + win1; i++)
      e += double(x[i]) * x[i];
    const float lv = float(10 * std::log10(std::max(1.e-12, e / win1)));
    if (lv > -40)
      phrase.push_back(lv);
  }
  std::sort(phrase.begin(), phrase.end());
  const float q10 = phrase.empty() ? 0 : phrase[size_t(phrase.size() * .1)], q90 = phrase.empty() ? 0 : phrase[size_t(phrase.size() * .9)];
  std::sort(levels.begin(), levels.end());
  const float p10 = levels.empty() ? 0 : levels[size_t(levels.size() * .1)], p90 = levels.empty() ? 0 : levels[size_t(levels.size() * .9)];
  // Impulsive clicks (the analyser's criterion) and mouth-noise bursts (the reducer's criterion).
  double diffPower = 1.e-6, diffFast = 1.e-6, lp = 0, fastHf = 0, slowHf = 0, slowAll = 0;
  float p1 = 0, p2 = 0;
  const double diffRate = 1 - std::exp(-1 / (sr * .05)), fastRate = 1 - std::exp(-1 / (sr * .002));
  const double lpRate = 1 - std::exp(-2 * aa::pi * 4000 / sr), hfFast = 1 - std::exp(-1 / (sr * .0003)), hfSlow = 1 - std::exp(-1 / (sr * .04));
  const double tickLpRate = 1 - std::exp(-2 * aa::pi * 1500 / sr);
  double tickLp = 0, tickFast = 0, tickSlow = 0, tickPeak = 0, tickEnergy = 0, tickTotal = 0;
  int64_t tickStart = -1;
  aa::Biquad tickFilter;
  tickFilter.set(aa::Biquad::Highpass, sr, 2500);
  int ticks = 0, loudTicks = 0;
  int clicks = 0, bursts = 0, burstLen = 0, lastBurstEnd = -100000, spikeStart = -1, spikeLast = -100000;
  std::vector<double> clickTimes, clickDb;
  double eventPeak = 0;
  int durBins[5] = {0, 0, 0, 0, 0}, levelBins[4] = {0, 0, 0, 0}; // duration < 3, 3-6, 6-12, 12-25, > 25 ms; peak HF level < -40, -40..-30, -30..-20, > -20 dBFS
  double burstPeak = 0;
  const int maxBurst = int(sr * .012);
  for (int i = 0; i < n; i++) {
    const float v = x[i];
    const float d = v - 2 * p1 + p2;
    const double d2 = double(d) * d;
    const bool spike = d2 > 100 * diffPower && d2 > 100 * diffFast && std::abs(d) > .02f;
    if (spikeStart >= 0 && i - spikeLast > 32) {
      if (spikeLast - spikeStart < 16) {
        clicks++;
        if (clickTimes.size() < 40) {
          clickTimes.push_back(spikeStart / sr);
          clickDb.push_back(20 * std::log10(std::max(1.e-6, eventPeak)));
        }
      }
      spikeStart = -1;
      eventPeak = 0;
    }
    if (spike) {
      if (spikeStart < 0)
        spikeStart = i;
      eventPeak = std::max(eventPeak, double(std::abs(d)));
      spikeLast = i;
    } else
      diffPower += diffRate * (d2 - diffPower);
    diffFast += fastRate * (std::min(d2, 25 * diffFast + 1.e-9) - diffFast);
    p2 = p1;
    p1 = v;
    {
      // Short ticks at any level: bursts of the range above 1.5 kHz, 12 dB over its recent level,
      // that are over within 4 ms (what the mouth-click remover is built for).
      (void)tickLp;
      (void)tickLpRate;
      const double th = tickFilter.tick(float(v)), tp = th * th;
      tickFast += hfFast * (tp - tickFast);
      const bool above = tickFast > 16 * tickSlow + 1.e-9 && tickFast > 1.e-7;
      if (tickStart < 0) {
        if (above) {
          tickStart = i;
          tickPeak = 0;
          tickEnergy = 0;
        } else
          tickSlow += hfSlow * (tp - tickSlow);
      } else {
        tickPeak = std::max(tickPeak, tickFast);
        tickEnergy += tp;
        if (tickFast <= 4 * tickSlow + 1.e-9 || tickFast < tickPeak * .03 || i - tickStart > int(sr * .032)) {
          if (i - tickStart <= int(sr * .004)) {
            ticks++;
            tickTotal += tickEnergy;
            if (10 * std::log10(std::max(1.e-12, tickPeak)) > -45)
              loudTicks++;
          }
          tickStart = -1;
        }
        if (tickStart >= 0 && i - tickStart > int(sr * .004))
          tickSlow += hfSlow * (tp - tickSlow);
      }
    }
    lp += lpRate * (v - lp);
    const double hf = v - lp, p = hf * hf;
    fastHf += hfFast * (p - fastHf);
    slowAll += hfSlow * (double(v) * v - slowAll);
    const bool burst = fastHf > 16 * slowHf + 1.e-9 && slowAll < 4.e-4 && burstLen < maxBurst;
    if (burst) {
      if (burstLen == 0 && i - lastBurstEnd > int(sr * .02)) {
        bursts++;
        burstPeak = 0;
      }
      burstLen++;
      burstPeak = std::max(burstPeak, fastHf);
      lastBurstEnd = i;
    } else {
      if (burstLen > 0 && fastHf <= 4 * slowHf + 1.e-9) {
        const double ms = burstLen * 1000. / sr;
        durBins[ms < 3 ? 0 : ms < 6 ? 1 : ms < 12 ? 2 : ms < 25 ? 3 : 4]++;
        const double lv = 10 * std::log10(std::max(1.e-12, burstPeak));
        levelBins[lv < -40 ? 0 : lv < -30 ? 1 : lv < -20 ? 2 : 3]++;
        burstLen = 0;
      }
      slowHf += hfSlow * (p - slowHf);
    }
  }
  std::cout << "{\"file\":\"" << file.getFileName() << "\",\"seconds\":" << n / sr << ",\"activeWindows\":" << levels.size()
            << ",\"p10Db\":" << p10 << ",\"p90Db\":" << p90 << ",\"spreadDb\":" << (p90 - p10) << ",\"phraseSpreadDb\":" << (q90 - q10)
            << ",\"clicks\":" << clicks << ",\"ticks\":" << ticks << ",\"loudTicks\":" << loudTicks << ",\"tickEnergyDb\":" << 10 * std::log10(std::max(1.e-12, tickTotal)) << ",\"mouthBursts\":" << bursts << ",\"burstMs\":[" << durBins[0] << "," << durBins[1] << "," << durBins[2] << "," << durBins[3] << "," << durBins[4] << "],\"burstLevel\":[" << levelBins[0] << "," << levelBins[1] << "," << levelBins[2] << "," << levelBins[3] << "],\"clickTimes\":[";
  for (size_t k = 0; k < clickTimes.size(); k++)
    std::cout << (k ? "," : "") << int(clickTimes[k] * 1000) / 1000.;
  std::cout << "],\"clickDb\":[";
  for (size_t k = 0; k < clickDb.size(); k++)
    std::cout << (k ? "," : "") << int(clickDb[k]);
  std::cout << "]}" << std::endl;
  return 0;
}
int stemInfo(const juce::File &folder) {
  auto stems = loadStems(folder);
  if (stems.empty())
    throw std::runtime_error("no audio files in " + folder.getFullPathName().toStdString());
  const int n = int(stems.size());
  std::cout << "stems: " << n << "\n";
  for (auto &s : stems)
    std::cout << "  " << s.name << ": " << s.audio.getNumSamples() / s.rate << " s @ " << s.rate << " Hz, peak "
              << aa::db(s.peakIn) << " dBFS, rms " << rmsDb(s.audio) << " dBFS\n";
  // Correlation of each stem with the sum of the others (a sub-mix duplicating its parts shows up here).
  const int len = int(std::min_element(stems.begin(), stems.end(), [](const Stem &a, const Stem &b) { return a.audio.getNumSamples() < b.audio.getNumSamples(); })->audio.getNumSamples());
  for (int i = 0; i < n; i++) {
    double xy = 0, xx = 0, yy = 0;
    for (int k = 0; k < len; k += 4) {
      double x = stems[size_t(i)].audio.getSample(0, k), y = 0;
      for (int j = 0; j < n; j++)
        if (j != i)
          y += stems[size_t(j)].audio.getSample(0, k);
      xy += x * y;
      xx += x * x;
      yy += y * y;
    }
    std::cout << "  " << stems[size_t(i)].name << " vs sum of others: correlation " << (xy / std::sqrt(std::max(1.e-20, xx * yy))) << "\n";
  }
  // Time profile: level and share of energy below 180 Hz per 10 s (one-pole low-pass estimate).
  for (auto &s : stems) {
    std::cout << "  " << s.name << " per 10 s [rms dBFS / low share %]:";
    const double c = 1 - std::exp(-2 * aa::pi * 180 / s.rate);
    double lp = 0;
    const int seg = int(10 * s.rate);
    for (int start = 0; start + seg <= s.audio.getNumSamples(); start += seg) {
      double total = 0, low = 0;
      for (int k = start; k < start + seg; k++) {
        const double x = s.audio.getSample(0, k);
        lp += c * (x - lp);
        total += x * x;
        low += lp * lp;
      }
      std::cout << " " << int(std::round(10 * std::log10(std::max(1.e-12, total / seg)))) << "/" << int(std::round(100 * low / std::max(1.e-12, total)));
    }
    std::cout << "\n";
  }
  return 0;
}
int mixSession(const juce::File &folder, const juce::File &outDir, double listenSeconds, const std::vector<std::string> &exclude) {
  auto stems = loadStems(folder);
  stems.erase(std::remove_if(stems.begin(), stems.end(), [&](const Stem &s) { return std::find(exclude.begin(), exclude.end(), s.name) != exclude.end(); }), stems.end());
  if (stems.empty())
    throw std::runtime_error("no stems");
  outDir.createDirectory();
  const double rate = stems[0].rate;
  int length = stems[0].audio.getNumSamples();
  for (auto &s : stems) {
    if (std::abs(s.rate - rate) > 1)
      throw std::runtime_error("stems must share one sample rate");
    length = std::min(length, s.audio.getNumSamples());
    s.p = std::make_unique<PluginProcessor>();
    juce::AudioProcessor::TrackProperties tp;
    tp.name = juce::String(s.name);
    s.p->updateTrackProperties(tp);
    s.p->prepareToPlay(rate, 512);
  }
  std::cout << "mixing " << stems.size() << " stems, " << length / rate << " s at " << rate << " Hz\n";
  // Live phase: every instance hears its stem at the same transport position, like tracks in a
  // host. The pass runs until all instances have committed, verified and balanced, or the time runs out.
  juce::AudioBuffer<float> block(2, 512);
  juce::MidiBuffer midi;
  // Whole-song listening: the song plays once through, the transport stops (the instances decide
  // from everything heard), then it plays again for verification and the session balance.
  const int songBlocks = length / 512;
  const int maxBlocks = songBlocks + int(listenSeconds * rate / 512);
  int done = 0;
  for (int b = 0; b < maxBlocks; ++b) {
    const bool stopGap = b >= songBlocks && b < songBlocks + int(4 * rate / 512);
    const int start = int((int64_t(b) * 512) % std::max(512, length - 512));
    for (auto &s : stems) {
      block.clear();
      if (!stopGap) {
        block.copyFrom(0, 0, s.audio, 0, start, 512);
        block.copyFrom(1, 0, s.audio, 1, start, 512);
      }
      s.p->setTransportForTests(10 + start / rate, !stopGap);
      s.p->processBlock(block, midi);
    }
    juce::Thread::sleep(1);
    juce::Timer::callPendingTimersSynchronously();
    bool all = true;
    for (auto &s : stems)
      all = all && s.p->currentStage() == PluginProcessor::Stage::Stable && s.p->currentPlan().committed;
    if (all) {
      if (++done > int(8 * rate / 512)) // keep playing a few seconds so the session balance can settle
        break;
    } else
      done = 0;
  }
  // Render phase: the committed settings process the whole stem offline (no analysis restarts).
  juce::AudioBuffer<float> mixRaw(2, length), mix(2, length);
  mixRaw.clear();
  mix.clear();
  // All stems are rendered block by block side by side, as a host does, so the live interplay
  // between the instances (voice ducking, kick / bass, voice against the music) is part of the result.
  for (auto &s : stems) {
    s.p->setNonRealtime(true);
    s.out.setSize(2, length);
  }
  for (int start = 0; start < length; start += 512) {
    const int count = std::min(512, length - start);
    for (auto &s : stems) {
      block.clear();
      block.copyFrom(0, 0, s.audio, 0, start, count);
      block.copyFrom(1, 0, s.audio, 1, start, count);
      s.p->setTransportForTests(10 + start / rate, true);
      s.p->processBlock(block, midi);
      s.out.copyFrom(0, start, block, 0, 0, count);
      s.out.copyFrom(1, start, block, 1, 0, count);
    }
  }
  for (auto &s : stems) {
    for (int c = 0; c < 2; c++) {
      s.peakOut = std::max(s.peakOut, s.out.getMagnitude(c, 0, length));
      mixRaw.addFrom(c, 0, s.audio, c, 0, length);
      mix.addFrom(c, 0, s.out, c, 0, length);
    }
  }
  writeWav(outDir.getChildFile("mix_raw.wav"), mixRaw, rate);
  writeWav(outDir.getChildFile("mix.wav"), mix, rate);
  auto *card = new juce::DynamicObject();
  juce::Array<juce::var> tracks;
  for (auto &s : stems) {
    writeWav(outDir.getChildFile(juce::String(s.name) + ".wav"), s.out, rate);
    const juce::var snap = s.p->snapshot();
    auto *t = new juce::DynamicObject();
    t->setProperty("name", juce::String(s.name));
    t->setProperty("status", snap["status"]);
    t->setProperty("version", snap["version"]);
    t->setProperty("fromSession", snap["fromSession"]);
    t->setProperty("character", snap["character"]);
    t->setProperty("verification", snap["verification"]);
    t->setProperty("analysis", snap["analysis"]);
    t->setProperty("peakInDb", aa::db(s.peakIn));
    t->setProperty("peakOutDb", aa::db(s.peakOut));
    t->setProperty("rmsInDb", rmsDb(s.audio));
    t->setProperty("rmsOutDb", rmsDb(s.out));
    t->setProperty("before", measure(s.file));
    t->setProperty("after", measure(outDir.getChildFile(juce::String(s.name) + ".wav")));
    juce::Array<juce::var> reasons;
    for (auto &r : s.p->currentPlan().reasons)
      reasons.add(juce::String(r));
    t->setProperty("reasons", reasons);
    juce::Array<juce::var> fields;
    for (auto &f : aa::fields()) {
      auto *o = new juce::DynamicObject();
      o->setProperty("id", f.id);
      o->setProperty("value", f.get(s.p->effectiveSettings()));
      fields.add(o);
    }
    t->setProperty("settings", fields);
    tracks.add(t);
    s.p->releaseResources();
  }
  card->setProperty("tracks", tracks);
  card->setProperty("mixRaw", measure(outDir.getChildFile("mix_raw.wav")));
  card->setProperty("mix", measure(outDir.getChildFile("mix.wav")));
  card->setProperty("mixRawPeakDb", aa::db(std::max(mixRaw.getMagnitude(0, 0, length), mixRaw.getMagnitude(1, 0, length))));
  card->setProperty("mixPeakDb", aa::db(std::max(mix.getMagnitude(0, 0, length), mix.getMagnitude(1, 0, length))));
  const juce::String json = juce::JSON::toString(juce::var(card));
  outDir.getChildFile("scorecard_mix.json").replaceWithText(json);
  std::cout << json << std::endl;
  return 0;
}
int masterFile(const juce::File &in, const juce::File &out, const juce::File &reference = {}) {
  auto processor = std::make_unique<PluginProcessor>();
  if (reference.existsAsFile()) { // match loudness and tone toward this recording (album mode)
    processor->setReferenceFile(reference);
    while (processor->node->referenceBusy.load())
      pump(10);
    pump(50);
  }
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(in));
  if (!r)
    throw std::runtime_error("cannot read " + in.getFullPathName().toStdString());
  const double rate = r->sampleRate;
  processor->prepareToPlay(rate, 512);
  processor->startFileJob(in, false); // false = master the file (true would only verify it)
  while (processor->node->fileBusy.load())
    pump(10);
  pump(50);
  auto result = processor->snapshot()["fileReport"];
  if (!result.isObject())
    throw std::runtime_error(processor->snapshot()["message"].toString().toStdString());
  juce::Array<juce::var> reasons;
  for (auto &rr : processor->currentPlan().reasons)
    reasons.add(juce::String(rr));
  result.getDynamicObject()->setProperty("reasons", reasons);
  // Render the committed master through the live chain (limiter included) and measure the file.
  juce::AudioBuffer<float> audio(2, int(r->lengthInSamples)), rendered(2, int(r->lengthInSamples));
  r->read(&audio, 0, int(r->lengthInSamples), 0, true, true);
  if (r->numChannels == 1)
    audio.copyFrom(1, 0, audio, 0, 0, audio.getNumSamples());
  processor->setNonRealtime(true);
  processor->prepareToPlay(rate, 512);
  juce::AudioBuffer<float> block(2, 512);
  juce::MidiBuffer midi;
  const int length = audio.getNumSamples();
  // Warm the smoothing before the first sample so the rendered file starts at the settled values.
  for (int i = 0; i < 40; i++) {
    block.clear();
    block.copyFrom(0, 0, audio, 0, 0, 512);
    block.copyFrom(1, 0, audio, 1, 0, 512);
    processor->processBlock(block, midi);
  }
  for (int start = 0; start < length; start += 512) {
    const int count = std::min(512, length - start);
    block.clear();
    block.copyFrom(0, 0, audio, 0, start, count);
    block.copyFrom(1, 0, audio, 1, start, count);
    processor->processBlock(block, midi);
    rendered.copyFrom(0, start, block, 0, 0, count);
    rendered.copyFrom(1, start, block, 1, 0, count);
  }
  writeWav(out, rendered, rate);
  result.getDynamicObject()->setProperty("renderedPeakDb", aa::db(std::max(rendered.getMagnitude(0, 0, length), rendered.getMagnitude(1, 0, length))));
  result.getDynamicObject()->setProperty("rendered", measure(out));
  result.getDynamicObject()->setProperty("source", measure(in));
  juce::Array<juce::var> fields;
  for (auto &f : aa::fields()) {
    auto *o = new juce::DynamicObject();
    o->setProperty("id", f.id);
    o->setProperty("value", f.get(processor->effectiveSettings()));
    fields.add(o);
  }
  result.getDynamicObject()->setProperty("settings", fields);
  const juce::String json = juce::JSON::toString(result);
  out.getSiblingFile("scorecard_master.json").replaceWithText(json);
  std::cout << json << std::endl;
  return 0;
}
// Full measurement of one file with the plugin's own listening engine (rescue scorecards).
aa::Features analyse(const juce::AudioBuffer<float> &b, double rate) {
  aa::Analysis a;
  a.reset(rate, 2);
  std::vector<float> inter(2 * 4096);
  const int n = b.getNumSamples();
  for (int start = 0; start < n; start += 4096) {
    const int count = std::min(4096, n - start);
    for (int i = 0; i < count; ++i) {
      inter[size_t(2 * i)] = b.getSample(0, start + i);
      inter[size_t(2 * i + 1)] = b.getSample(b.getNumChannels() > 1 ? 1 : 0, start + i);
    }
    a.add(inter.data(), size_t(count));
  }
  return a.get();
}
int featuresOf(const juce::File &file) {
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(file));
  if (!r)
    throw std::runtime_error("cannot read " + file.getFullPathName().toStdString());
  juce::AudioBuffer<float> audio(2, int(r->lengthInSamples));
  r->read(&audio, 0, int(r->lengthInSamples), 0, true, true);
  if (r->numChannels == 1)
    audio.copyFrom(1, 0, audio, 0, 0, audio.getNumSamples());
  const aa::Features f = analyse(audio, r->sampleRate);
  const aa::Traits t = aa::traits(f);
  auto *o = new juce::DynamicObject();
  o->setProperty("file", file.getFileName());
  o->setProperty("lufs", f.lufs);
  o->setProperty("truePeak", f.truePeak);
  o->setProperty("crest", f.crest);
  o->setProperty("lra", f.lra);
  o->setProperty("levelSpread", f.levelSpread);
  o->setProperty("balanceDb", f.balanceDb);
  o->setProperty("tailMs", f.tailMs);
  o->setProperty("decayDb", f.decayDb);
  o->setProperty("correlation", f.correlation);
  o->setProperty("sideRatio", f.sideRatio);
  o->setProperty("brightness", aa::brightnessDb(f));
  o->setProperty("clarity", aa::clarityDb(f));
  o->setProperty("lowMid", aa::lowMidExcessDb(f));
  o->setProperty("lowRatio", aa::lowRatioDb(f));
  o->setProperty("tilt", aa::tiltDbPerOctave(f));
  o->setProperty("vocalLike", t.vocalLike);
  o->setProperty("flatness", f.flatness);
  o->setProperty("density", t.density);
  o->setProperty("centroid", f.centroid);
  o->setProperty("activity", f.activity);
  o->setProperty("transientDensity", f.transientDensity);
  o->setProperty("mixLike", t.mixLike);
  o->setProperty("clipRuns", double(f.clipRuns));
  o->setProperty("noiseFloor", f.noiseFloor);
  o->setProperty("character", juce::String(aa::describe(f)));
  juce::Array<juce::var> spec;
  for (float v : f.spectrum)
    spec.add(v);
  o->setProperty("spectrum", spec);
  std::cout << juce::JSON::toString(juce::var(o), true) << std::endl;
  return 0;
}
// Do the stems add up to the full export? Aligns the sum of the stems to the song (lag search on a
// 20 s excerpt), fits one gain, and reports what is left over, overall and per band, plus how much
// each stem resembles every other stem (bleed between stems shows as correlation).
int stemCheck(const juce::File &song, const juce::File &folder, const std::vector<std::string> &exclude) {
  auto stems = loadStems(folder);
  const std::string songName = song.getFileNameWithoutExtension().toStdString();
  stems.erase(std::remove_if(stems.begin(), stems.end(), [&](const Stem &s) {
                return std::find(exclude.begin(), exclude.end(), s.name) != exclude.end() || s.file == song;
              }), stems.end());
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(song));
  if (!r || stems.empty())
    throw std::runtime_error("cannot read the song or no stems");
  juce::AudioBuffer<float> full(2, int(r->lengthInSamples));
  r->read(&full, 0, int(r->lengthInSamples), 0, true, true);
  const double rate = r->sampleRate;
  int n = full.getNumSamples();
  for (auto &s : stems)
    n = std::min(n, s.audio.getNumSamples());
  juce::AudioBuffer<float> sum(2, n);
  sum.clear();
  for (auto &s : stems)
    for (int c = 0; c < 2; ++c)
      sum.addFrom(c, 0, s.audio, c, 0, n);
  auto mono = [&](const juce::AudioBuffer<float> &b, int i) { return .5f * (b.getSample(0, i) + b.getSample(1, i)); };
  // Lag: best correlation of a 20 s excerpt from the middle within +/- 0.25 s.
  const int span = int(20 * rate), mid = n / 2 - span / 2, maxLag = int(.25 * rate);
  int bestLag = 0;
  double best = -1;
  for (int lag = -maxLag; lag <= maxLag; ++lag) {
    double xy = 0;
    for (int i = 0; i < span; i += 7)
      xy += double(mono(full, mid + i)) * mono(sum, mid + i + lag);
    if (xy > best) {
      best = xy;
      bestLag = lag;
    }
  }
  const int a = std::max(0, -bestLag), b = std::min(n, n - bestLag) - 1;
  double ff = 0, ss = 0, fs = 0;
  for (int i = a; i < b; ++i) {
    const double f = mono(full, i), s = mono(sum, i + bestLag);
    ff += f * f;
    ss += s * s;
    fs += f * s;
  }
  const double g = fs / std::max(1.e-12, ss), corr = fs / std::sqrt(std::max(1.e-20, ff * ss));
  juce::AudioBuffer<float> residual(2, b - a), aligned(2, b - a), songPart(2, b - a);
  for (int c = 0; c < 2; ++c)
    for (int i = a; i < b; ++i) {
      residual.setSample(c, i - a, full.getSample(c, i) - float(g) * sum.getSample(c, i + bestLag));
      aligned.setSample(c, i - a, float(g) * sum.getSample(c, i + bestLag));
      songPart.setSample(c, i - a, full.getSample(c, i));
    }
  const aa::Features fFull = analyse(songPart, rate), fSum = analyse(aligned, rate), fRes = analyse(residual, rate);
  auto *o = new juce::DynamicObject();
  o->setProperty("song", song.getFileName());
  o->setProperty("stems", int(stems.size()));
  o->setProperty("lagSamples", bestLag);
  o->setProperty("gainDb", 20 * std::log10(std::max(1.e-9, g)));
  o->setProperty("correlation", corr);
  o->setProperty("residualDb", rmsDb(residual) - rmsDb(songPart));
  o->setProperty("songLufs", fFull.lufs);
  o->setProperty("sumLufs", fSum.lufs);
  o->setProperty("songCrest", fFull.crest);
  o->setProperty("sumCrest", fSum.crest);
  o->setProperty("songTruePeak", fFull.truePeak);
  juce::Array<juce::var> bandsOut, songSpec;
  for (int k = 0; k < aa::bands; ++k) {
    bandsOut.add(fRes.spectrum[size_t(k)] - fFull.spectrum[size_t(k)]);
    songSpec.add(fFull.spectrum[size_t(k)]);
  }
  o->setProperty("residualByBandDb", bandsOut);
  o->setProperty("songSpectrum", songSpec);
  juce::Array<juce::var> pairs;
  for (size_t i = 0; i < stems.size(); ++i)
    for (size_t j = i + 1; j < stems.size(); ++j) {
      double xx = 0, yy = 0, xy = 0;
      for (int k = 0; k < n; ++k) {
        const double x = mono(stems[i].audio, k), y = mono(stems[j].audio, k);
        xx += x * x;
        yy += y * y;
        xy += x * y;
      }
      auto *p = new juce::DynamicObject();
      p->setProperty("a", juce::String(stems[i].name));
      p->setProperty("b", juce::String(stems[j].name));
      p->setProperty("correlation", xy / std::sqrt(std::max(1.e-20, xx * yy)));
      pairs.add(p);
    }
  o->setProperty("stemPairs", pairs);
  std::cout << juce::JSON::toString(juce::var(o), true) << std::endl;
  return 0;
}
// Deliberately bad stems: the faults a careless first mix carries (wrong levels, lopsided channels,
// dull or boxy tone, a washy room, clipping). Deterministic, so the rescue can be scored against the
// result from the clean stems.
// Album mode: `--album <folder> <out>`. Every song is mastered on its own first. The song whose
// master lies closest to the average tone of all of them becomes the anchor, and the others are
// mastered again with the anchor's master as their reference, which brings them to its loudness
// and, within 3 dB, toward its tone. In the plugin the same is done by choosing the anchor's
// master as the reference recording on the other songs.
int album(const juce::File &folder, const juce::File &outDir) {
  std::vector<juce::File> songs;
  for (auto &f : folder.findChildFiles(juce::File::findFiles, false))
    if (f.hasFileExtension("wav;flac;aif;aiff;mp3;ogg"))
      songs.push_back(f);
  std::sort(songs.begin(), songs.end(), [](const juce::File &a, const juce::File &b) { return a.getFileName() < b.getFileName(); });
  if (songs.size() < 2)
    throw std::runtime_error("album mode needs at least two songs in the folder");
  const juce::File first = outDir.getChildFile("single");
  first.createDirectory();
  auto tone = [](const juce::File &f, float &lufs) {
    juce::String error;
    const aa::Reference r = aa::measureFile(f, [] { return false; }, error);
    if (!r.valid)
      throw std::runtime_error(error.toStdString());
    lufs = r.lufs;
    std::array<float, aa::bands> s = r.spectrum;
    float mean = 0;
    int count = 0;
    for (int b = 0; b < aa::bands; ++b)
      if (aa::bandHz(b) >= 60 && aa::bandHz(b) <= 12000) {
        mean += s[size_t(b)];
        ++count;
      }
    for (auto &v : s)
      v -= mean / float(count);
    return s;
  };
  auto distance = [](const std::array<float, aa::bands> &a, const std::array<float, aa::bands> &b) {
    double sum = 0;
    int count = 0;
    for (int k = 0; k < aa::bands; ++k)
      if (aa::bandHz(k) >= 60 && aa::bandHz(k) <= 12000) {
        sum += double(a[size_t(k)] - b[size_t(k)]) * (a[size_t(k)] - b[size_t(k)]);
        ++count;
      }
    return float(std::sqrt(sum / count));
  };
  std::vector<std::array<float, aa::bands>> tones(songs.size());
  std::vector<float> loud(songs.size());
  std::array<float, aa::bands> average{};
  for (size_t i = 0; i < songs.size(); ++i) {
    const juce::File out = first.getChildFile(songs[i].getFileNameWithoutExtension() + ".wav");
    masterFile(songs[i], out);
    tones[i] = tone(out, loud[i]);
    for (int b = 0; b < aa::bands; ++b)
      average[size_t(b)] += tones[i][size_t(b)] / float(songs.size());
  }
  size_t anchor = 0;
  for (size_t i = 1; i < songs.size(); ++i)
    if (distance(tones[i], average) < distance(tones[anchor], average))
      anchor = i;
  const juce::File anchorFile = first.getChildFile(songs[anchor].getFileNameWithoutExtension() + ".wav");
  std::cout << "\nALBUM anchor: " << songs[anchor].getFileName() << " (" << loud[anchor] << " LUFS)\n";
  float worstLoudBefore = 0, worstLoudAfter = 0, toneBefore = 0, toneAfter = 0;
  for (size_t i = 0; i < songs.size(); ++i) {
    const juce::File out = outDir.getChildFile(songs[i].getFileNameWithoutExtension() + ".wav");
    float after = loud[i];
    std::array<float, aa::bands> afterTone = tones[i];
    if (i == anchor)
      anchorFile.copyFileTo(out);
    else {
      masterFile(songs[i], out, anchorFile);
      afterTone = tone(out, after);
    }
    worstLoudBefore = std::max(worstLoudBefore, std::abs(loud[i] - loud[anchor]));
    worstLoudAfter = std::max(worstLoudAfter, std::abs(after - loud[anchor]));
    toneBefore = std::max(toneBefore, distance(tones[i], tones[anchor]));
    toneAfter = std::max(toneAfter, distance(afterTone, tones[anchor]));
    std::cout << "ALBUM " << songs[i].getFileName() << ": " << loud[i] << " -> " << after << " LUFS, tone from the anchor " << distance(tones[i], tones[anchor]) << " -> "
              << distance(afterTone, tones[anchor]) << " dB rms\n";
  }
  std::cout << "ALBUM largest loudness difference to the anchor " << worstLoudBefore << " -> " << worstLoudAfter << " LU; largest tonal difference " << toneBefore << " -> "
            << toneAfter << " dB rms" << std::endl;
  return 0;
}
int degrade(const juce::File &folder, const juce::File &outDir, const std::vector<std::string> &exclude) {
  auto stems = loadStems(folder);
  stems.erase(std::remove_if(stems.begin(), stems.end(), [&](const Stem &s) { return std::find(exclude.begin(), exclude.end(), s.name) != exclude.end(); }), stems.end());
  outDir.createDirectory();
  for (auto &s : stems) {
    auto &a = s.audio;
    const int n = a.getNumSamples();
    const juce::String name = juce::String(s.name).toLowerCase();
    auto filter = [&](aa::Biquad::Kind kind, double hz, double dB, double q) {
      for (int c = 0; c < 2; ++c) {
        aa::Biquad f;
        f.set(kind, s.rate, hz, dB, q);
        float *x = a.getWritePointer(c);
        for (int i = 0; i < n; ++i)
          x[i] = float(f.tick(x[i]));
      }
    };
    std::string what;
    if (name.contains("vocal")) {
      filter(aa::Biquad::HighShelf, 3000, -9, .7);
      // a washy room: four feedback combs per channel, RT60 about 1.2 s, 40 % wet
      for (int c = 0; c < 2; ++c) {
        const int delays[4] = {1557 + 23 * c, 1617 + 23 * c, 1491 + 23 * c, 1422 + 23 * c};
        std::vector<std::vector<float>> lines(4);
        std::vector<float> wet(size_t(n), 0.f);
        float *x = a.getWritePointer(c);
        for (int k = 0; k < 4; ++k) {
          const int d = int(delays[k] * s.rate / 44100.);
          lines[size_t(k)].assign(size_t(d), 0.f);
          const float g = std::pow(10.f, float(-3. * d / (1.2 * s.rate)));
          size_t pos = 0;
          for (int i = 0; i < n; ++i) {
            const float y = lines[size_t(k)][pos];
            lines[size_t(k)][pos] = x[i] + g * y;
            pos = (pos + 1) % size_t(d);
            wet[size_t(i)] += .25f * y;
          }
        }
        for (int i = 0; i < n; ++i)
          x[i] = x[i] + .4f * wet[size_t(i)];
      }
      a.applyGain(aa::gain(-12));
      a.applyGain(1, 0, n, aa::gain(-6));
      what = "-12 dB, right channel a further -6 dB, -9 dB above 3 kHz, washy room (RT60 1.2 s, 40 %)";
    } else if (name.contains("bass")) {
      filter(aa::Biquad::Bell, 250, 8, 1);
      a.applyGain(aa::gain(8));
      for (int c = 0; c < 2; ++c) {
        float *x = a.getWritePointer(c);
        for (int i = 0; i < n; ++i)
          x[i] = std::clamp(x[i], -.98f, .98f);
      }
      what = "+8 dB into hard clipping, +8 dB boom at 250 Hz";
    } else if (name.contains("drum")) {
      filter(aa::Biquad::Bell, 400, 9, 1);
      a.applyGain(aa::gain(-16));
      what = "-16 dB, +9 dB boxiness at 400 Hz";
    } else {
      filter(aa::Biquad::Bell, 3500, 8, 1);
      a.applyGain(0, 0, n, aa::gain(-5));
      a.applyGain(aa::gain(-4));
      what = "-4 dB, left channel a further -5 dB, +8 dB harshness at 3.5 kHz";
    }
    writeWav(outDir.getChildFile(juce::String(s.name) + " - damaged.wav"), a, s.rate);
    std::cout << s.name << ": " << what << "\n";
  }
  return 0;
}
} // namespace eval
int main(int argc, char **argv) {
  try {
    juce::ScopedJuceInitialiser_GUI init;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    if (argc >= 3 && std::string(argv[1]) == "--stem-info")
      return eval::stemInfo(cwd.getChildFile(argv[2]));
    if (argc >= 4 && std::string(argv[1]) == "--stem-check") {
      std::vector<std::string> exclude;
      for (int i = 4; i < argc; ++i)
        exclude.push_back(argv[i]);
      return eval::stemCheck(cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]), exclude);
    }
    if (argc >= 3 && std::string(argv[1]) == "--features")
      return eval::featuresOf(cwd.getChildFile(argv[2]));
    if (argc >= 4 && std::string(argv[1]) == "--degrade") {
      std::vector<std::string> exclude;
      for (int i = 4; i < argc; ++i)
        exclude.push_back(argv[i]);
      return eval::degrade(cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]), exclude);
    }
    if (argc >= 3 && std::string(argv[1]) == "--vocal-scan")
      return eval::vocalScan(cwd.getChildFile(argv[2]));
    if (argc >= 4 && std::string(argv[1]) == "--mix-session" && !PluginProcessor::master) {
      std::vector<std::string> exclude;
      for (int i = 5; i < argc; i++)
        exclude.push_back(argv[i]);
      return eval::mixSession(cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]), argc >= 5 ? std::atof(argv[4]) : 120., exclude);
    }
    if (argc >= 4 && std::string(argv[1]) == "--album" && PluginProcessor::master)
      return eval::album(cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]));
    if (argc == 4 && std::string(argv[1]) == "--master-file" && PluginProcessor::master)
      return eval::masterFile(cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]));
    if (argc == 3 && std::string(argv[1]) == "--file-report" && PluginProcessor::master) {
      auto processor = std::make_unique<PluginProcessor>();
      processor->prepareToPlay(48000, 512);
      processor->startFileJob(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]), false);
      while (processor->node->fileBusy.load())
        pump(10);
      pump(50);
      auto result = processor->snapshot()["fileReport"];
      if (!result.isObject())
        throw std::runtime_error(processor->snapshot()["message"].toString().toStdString());
      juce::Array<juce::var> reasons;
      for (auto &r : processor->currentPlan().reasons)
        reasons.add(juce::String(r));
      result.getDynamicObject()->setProperty("reasons", reasons);
      std::cout << juce::JSON::toString(result) << std::endl;
      return 0;
    }
    exhaustiveTests();
    sidechainTests();
    autonomousTests();
    controlTests();
    kindTests();
    scopeTests();
    reportTests();
    sessionTests();
    sameChannelTests();
    polarityTests();
    alignTests();
    fileTests();
    auto processorOwner = std::make_unique<PluginProcessor>();
    auto &processor = *processorOwner;
    processor.setNonRealtime(true);
    // Offline rendering never starts analysis; the committed (here neutral) settings process.
    for (double sr : {44100., 48000., 96000.})
      for (int channels : {1, 2}) {
        auto layout = processor.getBusesLayout();
        layout.inputBuses.set(0, channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        layout.outputBuses.set(0, layout.inputBuses[0]);
        require(processor.setBusesLayout(layout), "layout accepted");
        processor.prepareToPlay(sr, 256);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> b(channels, 8193);
        for (int pass = 0; pass < 12; pass++) {
          for (int c = 0; c < channels; c++)
            for (int i = 0; i < b.getNumSamples(); i++)
              b.setSample(c, i, .5f * float(std::sin(2 * aa::pi * 997 * (i + pass * b.getNumSamples()) / sr)));
          audioAllocations = 0;
          trackAllocations = true;
          processor.processBlock(b, midi);
          trackAllocations = false;
          require(audioAllocations == 0, "No C++ allocations in processBlock");
          require(b.getMagnitude(0, b.getNumSamples()) > 1.e-5f, "Processed output is not silent");
          if (PluginProcessor::master)
            require(b.getMagnitude(0, b.getNumSamples()) < 1.01f, "Master sample peaks remain bounded");
          for (int c = 0; c < channels; c++)
            for (int i = 0; i < b.getNumSamples(); i++)
              require(std::isfinite(b.getSample(c, i)), "Finite output on oversized block");
          juce::Timer::callPendingTimersSynchronously();
        }
        require(processor.currentStage() == PluginProcessor::Stage::Idle, "Offline rendering never starts analysis");
        const int repairLook = std::max(8, int(std::round(sr * aa::limits::repairLookaheadSeconds))) + (std::max(16, int(std::round(sr * aa::limits::mouthLookaheadSeconds))) + std::max(8, int(std::round(sr * .001)))) + aa::Saturator::latencySamples;
        require(PluginProcessor::master ? processor.getLatencySamples() > repairLook
                                        : processor.getLatencySamples() == repairLook,
                "Reported latency includes the repair lookahead");
        processor.bypassParam->setValueNotifyingHost(1);
        for (int pass = 0; pass < 12; pass++) {
          b.clear();
          for (int c = 0; c < channels; c++)
            for (int i = 0; i < b.getNumSamples(); i++)
              b.setSample(c, i, .123f);
          processor.processBlock(b, midi);
        }
        require(std::abs(b.getSample(0, 8192) - .123f) < 1.e-4f, "Bypass settles to original");
        processor.bypassParam->setValueNotifyingHost(0);
        processor.releaseResources();
      }
    auto otherOwner = std::make_unique<PluginProcessor>();
    require(processor.node->id != otherOwner->node->id, "Unique live instance IDs");
    std::cout << "PASS " << processor.getName()
              << ": autonomous listen/commit/verify, hold/undo, re-analysis, control layer (parameters, styles / "
                 "profiles / roles, manual fields, locks, snapshots, reference), schema 6 + migration, "
                 "session coordination, mono/stereo at 44.1/48/96 kHz, oversized buffers, zero audio-thread "
                 "allocations, latency-preserving bypass.\n";
    return 0;
  } catch (const std::exception &e) {
    trackAllocations = false;
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
  }
}
