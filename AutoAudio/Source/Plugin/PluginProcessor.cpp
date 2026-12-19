#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
namespace {
// Module masks: bit = index of the group in aa::groups(); persisted as space-separated ids.
int groupIndexOf(const char *group) {
  int i = 0;
  for (auto *g : aa::groups()) {
    if (std::strcmp(g, group) == 0)
      return i;
    ++i;
  }
  return -1;
}
juce::String maskToIds(uint32_t mask) {
  juce::StringArray out;
  int i = 0;
  for (auto *g : aa::groups()) {
    if ((mask >> i) & 1u)
      out.add(g);
    ++i;
  }
  return out.joinIntoString(" ");
}
uint32_t idsToMask(const juce::String &ids) {
  juce::StringArray parts;
  parts.addTokens(ids, " ", "");
  uint32_t m = 0;
  int i = 0;
  for (auto *g : aa::groups()) {
    if (parts.contains(g))
      m |= 1u << i;
    ++i;
  }
  return m;
}
var features(const aa::Features &f) {
  auto *d = new DynamicObject();
  d->setProperty("seconds", f.seconds);
  d->setProperty("activeSeconds", f.activeSeconds);
  d->setProperty("lufs", f.lufs);
  d->setProperty("shortTerm", f.shortTerm);
  d->setProperty("momentary", f.momentary);
  d->setProperty("peak", f.peak);
  d->setProperty("livePeak", f.livePeak);
  d->setProperty("truePeak", f.truePeak);
  d->setProperty("rms", f.rms);
  d->setProperty("correlation", f.correlation);
  d->setProperty("lowCorrelation", f.lowCorrelation);
  d->setProperty("sideRatio", f.sideRatio);
  d->setProperty("centroid", f.centroid);
  d->setProperty("flatness", f.flatness);
  d->setProperty("crest", f.crest);
  d->setProperty("levelSpread", f.levelSpread);
  d->setProperty("activity", f.activity);
  d->setProperty("transientDensity", f.transientDensity);
  d->setProperty("noiseFloor", f.noiseFloor);
  d->setProperty("tempo", f.tempo);
  d->setProperty("tempoStrength", f.tempoStrength);
  d->setProperty("dcDb", f.dcDb);
  d->setProperty("lra", f.lra);
  d->setProperty("decayDb", f.decayDb);
  d->setProperty("balanceDb", f.balanceDb);
  d->setProperty("tailMs", f.tailMs);
  d->setProperty("plosiveRate", f.plosiveRate);
  d->setProperty("clickRate", f.clickRate);
  d->setProperty("clipRuns", double(f.clipRuns));
  d->setProperty("humHz", f.humHz);
  d->setProperty("humDb", f.humDb);
  d->setProperty("valid", f.valid);
  Array<var> a;
  for (float x : f.spectrum)
    a.add(x);
  d->setProperty("spectrum", a);
  return d;
}
String join(const std::vector<std::string> &items, const char *separator) {
  String out;
  for (size_t i = 0; i < items.size(); ++i)
    out += (i ? String(separator) : String()) + String(items[i]);
  return out;
}
std::vector<std::string> split(const String &text) {
  std::vector<std::string> out;
  for (auto &line : StringArray::fromLines(text))
    if (line.isNotEmpty())
      out.push_back(line.toStdString());
  return out;
}
float clampedFloat(const var &v, float fallback, float lo, float hi) {
  const float x = v.isVoid() ? fallback : float(v);
  return std::isfinite(x) ? std::clamp(x, lo, hi) : fallback;
}
template <size_t N>
std::array<float, N> numbers(const var &v, std::array<float, N> fallback, float lo, float hi) {
  auto parts = StringArray::fromTokens(v.toString(), ",", "");
  for (int i = 0; i < int(N) && i < parts.size(); ++i) {
    const float x = parts[i].getFloatValue();
    if (std::isfinite(x))
      fallback[size_t(i)] = std::clamp(x, lo, hi);
  }
  return fallback;
}
template <size_t N> String numbersString(const std::array<float, N> &a) {
  String s;
  for (size_t i = 0; i < N; ++i)
    s += (i ? "," : "") + String(a[i], 4);
  return s;
}
bool materiallyDifferent(const aa::Settings &a, const aa::Settings &b) {
  if (std::abs(a.gainDb - b.gainDb) >= .75f || std::abs(a.ratio - b.ratio) >= .3f ||
      std::abs(a.hpf - b.hpf) >= 15 || std::abs(a.bodyDb - b.bodyDb) >= 1 ||
      std::abs(a.highDb - b.highDb) >= 1 || std::abs(a.lowDb - b.lowDb) >= 1 ||
      std::abs(a.deess - b.deess) >= .15f || std::abs(a.expandDb - b.expandDb) >= 1.5f ||
      a.lowMono != b.lowMono)
    return true;
  for (size_t i = 0; i < 4; ++i)
    if ((a.dynamicDepth[i] > 0) != (b.dynamicDepth[i] > 0))
      return true;
  return false;
}
// The same to the ear: every value within a five-hundredth of its range (a tenth of a dB of gain)
// and every switch equal. A session balance that asks for this again is not applied again.
bool sameSettings(const aa::Settings &a, const aa::Settings &b) {
  if (std::memcmp(&a, &b, sizeof(aa::Settings)) == 0)
    return true;
  for (auto &f : aa::fields()) {
    const float x = f.get(a), y = f.get(b);
    if (f.flag ? (x >= .5f) != (y >= .5f) : std::abs(x - y) > (f.hi - f.lo) * .002f)
      return false;
  }
  auto near = [](float x, float y, float tolerance) { return std::abs(x - y) <= tolerance; };
  return near(a.sustainDb, b.sustainDb, .1f) && a.liveKind == b.liveKind && a.livePriority == b.livePriority &&
         near(a.voiceDuckDb, b.voiceDuckDb, .1f) && near(a.kickDuckDb, b.kickDuckDb, .1f) && near(a.leadRideDb, b.leadRideDb, .1f) &&
         near(a.unmaskDb, b.unmaskDb, .1f) && near(a.spacePreMs, b.spacePreMs, 1) && near(a.spaceHighHz, b.spaceHighHz, 100) &&
         near(a.sideHighDb, b.sideHighDb, .1f) && near(a.deessHz, b.deessHz, 50) && near(a.sectionDb, b.sectionDb, .05f) &&
         near(a.sectionWidth, b.sectionWidth, .01f) && near(a.sectionSpace, b.sectionSpace, .01f) && near(a.breathDb, b.breathDb, .1f) &&
         a.hitAware == b.hitAware && near(a.noteHz[0], b.noteHz[0], 1) && near(a.noteHz[1], b.noteHz[1], 1) &&
         near(a.noteDb[0], b.noteDb[0], .1f) && near(a.noteDb[1], b.noteDb[1], .1f) && a.ditherBits == b.ditherBits;
}
bool sameControls(const aa::Controls &a, const aa::Controls &b) { return std::memcmp(&a, &b, sizeof(aa::Controls)) == 0; }
StringArray names(int count, const char *(*name)(int)) {
  StringArray s;
  for (int i = 0; i < count; ++i)
    s.add(name(i));
  return s;
}
const char *roleAt(int i) { return aa::roleName(aa::Role(i)); }
const char *styleAt(int i) { return aa::styleName(aa::Style(i)); }
const char *profileAt(int i) { return aa::profileName(aa::Profile(i)); }
} // namespace
// ----------------------------------------------------------------------------- parameters
RangedAudioParameter *PluginProcessor::addControl(const char *id, const String &name, float lo, float hi, float def,
                                                  const String &unit) {
  auto range = NormalisableRange<float>(lo, hi);
  if (hi / std::max(lo, 1.f) > 20)
    range.setSkewForCentre(std::sqrt(lo * hi)); // frequencies
  auto *p = new AudioParameterFloat(ParameterID{id, 1}, name, range, def,
                                    AudioParameterFloatAttributes().withLabel(unit));
  addParameter(p);
  params.push_back({id, p});
  return p;
}
RangedAudioParameter *PluginProcessor::addChoice(const char *id, const String &name, const StringArray &choices) {
  auto *p = new AudioParameterChoice(ParameterID{id, 1}, name, choices, 0);
  addParameter(p);
  params.push_back({id, p});
  return p;
}
RangedAudioParameter *PluginProcessor::addToggle(const char *id, const String &name, bool def) {
  auto *p = new AudioParameterBool(ParameterID{id, 1}, name, def);
  addParameter(p);
  params.push_back({id, p});
  return p;
}
RangedAudioParameter *PluginProcessor::parameter(const char *id) const {
  for (auto &p : params)
    if (std::strcmp(p.id, id) == 0)
      return p.parameter;
  return nullptr;
}
// Tracks offer an optional sidechain input bus (disabled until the host routes something to it).
AudioProcessor::BusesProperties PluginProcessor::busesFor() {
  auto b = AudioProcessor::BusesProperties()
               .withInput("Input", AudioChannelSet::stereo(), true)
               .withOutput("Output", AudioChannelSet::stereo(), true);
  if (!PluginProcessor::master)
    b = b.withInput("Sidechain", AudioChannelSet::stereo(), false);
  return b;
}
PluginProcessor::PluginProcessor(bool offline)
    : AudioProcessor(busesFor()), worker(*this), rendererOnly(offline) {
  addParameter(bypassParam = new AudioParameterBool(ParameterID{"bypass", 1}, "Bypass", false));
  // Controls (rules 6). Every default is neutral: the automatic plan plays unchanged.
  addControl("intensity", "Intensity", 0, 2, 1, "x");
  addControl("input", "Input trim", -12, 12, 0, "dB");
  addControl("output", "Output trim", -12, master ? 0.f : 12.f, 0, "dB");
  addControl("width", "Width", -1, 1, 0);
  addControl("air", "Air", -1, 1, 0);
  addToggle("dcFilter", "DC filter", false);
  if (!master) {
    addControl("focus", "Focus", -1, 1, 0);
    addControl("punch", "Punch", -1, 1, 0);
    addControl("warmth", "Warmth", -1, 1, 0);
    addControl("reverb", "Room", -1, 1, 0);
    addControl("delay", "Delay", -1, 1, 0);
    addChoice("role", "Track role", names(aa::roleCount, roleAt));
    addControl("deEss", "De-ess", -1, 1, 0); // 2.4.0, added at the end so existing automation keeps its place
  } else {
    addChoice("style", "Style", names(aa::styleCount, styleAt));
    addChoice("profile", "Delivery profile", names(aa::profileCount, profileAt));
    addControl("targetLufs", "Custom loudness", -30, -5, -14, "LUFS");
    addControl("ceiling", "Custom ceiling", -3, 0, aa::limits::masterCeilingDbTP, "dBTP");
    addControl("loud", "Loud", -6, 6, 0, "dB");
    addControl("low", "Low", -6, 6, 0, "dB");
    addControl("mid", "Mid", -6, 6, 0, "dB");
    addControl("midHz", "Mid frequency", 100, 8000, 800, "Hz");
    addControl("high", "High", -8, 8, 0, "dB");
    addControl("presence", "Presence", -1, 1, 0);
    addControl("body", "Body", -1, 1, 0);
    addControl("calm", "Calm", 0, 1, 0);
    addControl("dynamics", "Dynamics", -1, 1, 0);
    addControl("lowComp", "Low band", 0, 2, 1, "x");
    addControl("midComp", "Mid band", 0, 2, 1, "x");
    addControl("highComp", "High band", 0, 2, 1, "x");
    addControl("thick", "Thick", 0, 1, 0);
    addChoice("monoBass", "Mono bass", {"Auto", "On", "Off"});
    addToggle("truePeak", "True-peak limiting", true);
    addToggle("unity", "Loudness-matched compare", false);
    addToggle("softClip", "Soft clip", false);
    addToggle("limiter", "Limiter", true);
    addChoice("dither", "Dither", {"Off", "16 bit", "24 bit"});
  }
  node->name = master ? "Stereo mix" : "This track";
  published.write(aa::Settings{});
  if (offline)
    setNonRealtime(true);
  else
    startTimerHz(20);
}
PluginProcessor::~PluginProcessor() {
  stopTimer();
  worker.signalThreadShouldExit();
  worker.stopThread(-1);
  if (!master && !rendererOnly)
    aa::session::Registry::instance().remove(node->id);
  aa::session::SongMap::clear(liveSlot);
  aa::session::LowTap::clear(liveSlot);
  aa::session::LiveBus::release(liveSlot);
  liveSlot = -1;
}
bool PluginProcessor::isBusesLayoutSupported(const BusesLayout &l) const {
  const bool mainOk = (l.getMainInputChannelSet() == AudioChannelSet::mono() ||
                       l.getMainInputChannelSet() == AudioChannelSet::stereo()) &&
                      l.getMainOutputChannelSet() == l.getMainInputChannelSet();
  if (!mainOk)
    return false;
  if (l.inputBuses.size() > 1) { // sidechain: off, mono or stereo
    const auto &sc = l.inputBuses.getReference(1);
    return sc.isDisabled() || sc == AudioChannelSet::mono() || sc == AudioChannelSet::stereo();
  }
  return true;
}
void PluginProcessor::prepareToPlay(double sr, int block) {
  worker.signalThreadShouldExit();
  worker.stopThread(-1);
  rate = sr;
  displayRate.store(sr);
  channels = getMainBusNumInputChannels();
  keyEnvelope = 0;
  if (!master && !rendererOnly && liveSlot < 0)
    liveSlot = aa::session::LiveBus::claim(uint64_t(reinterpret_cast<uintptr_t>(this)));
  liveVoiceFilter[0].reset();
  liveVoiceFilter[1].reset();
  liveLowFilter.reset();
  liveVoiceFilter[0].set(aa::Biquad::Highpass, sr, 1000);
  liveVoiceFilter[1].set(aa::Biquad::Lowpass, sr, 4000);
  liveLowFilter.set(aa::Biquad::Lowpass, sr, 120);
  tapFilter.reset();
  tapFilter.set(aa::Biquad::Lowpass, sr, 1500);
  tapFactor = std::max(1, int(std::round(sr / 5600.)));
  for (auto &line : alignLine)
    line.assign(size_t(sr * aa::limits::maxAlignMs / 1000) + 8, 0.f);
  alignPos = 0;
  alignFrom = alignTo = std::clamp(alignSamples.load(), 0, int(alignLine[0].size()) - 2);
  alignMix = 1;
  polarityNow = polarityFlip.load() ? -1.f : 1.f;
  liveVoiceEnv = liveLowEnv = livePower = 0;
  keyDb.store(-100);
  sidechainActive.store(false);
  maxBlock = std::max(64, block);
  displayBlock.store(maxBlock);
  fifo.clear();
  engine.prepare(sr, master);
  published.read(live);
  engine.settle(live);
  work.setSize(2, maxBlock);
  dry.setSize(2, maxBlock);
  int latency = engine.latency(); // de-click / de-clip lookahead, both products
  if (master) {
    oversampling = std::make_unique<dsp::Oversampling<float>>(
        2, 2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing(size_t(maxBlock));
    oversampling->reset();
    int lookahead = int(std::ceil(sr * .0015)) * 4;
    limiter.prepare(sr * 4, lookahead);
    plainLimiter.prepare(sr, lookahead / 4);
    latency += int(std::round(oversampling->getLatencyInSamples())) + lookahead / 4;
  }
  for (auto &d : bypassDelay)
    d.prepare(std::max(1, latency));
  setLatencySamples(latency);
  bypassMix = bypassParam->get() ? 1.f : 0.f;
  reserveGain = master ? aa::gain(-live.peakReserve) : 1.f;
  outputGain = master ? aa::gain(std::min(0.f, live.outputDb)) : 1.f;
  matchGain = aa::gain(live.matchDb);
  if (!rendererOnly) {
    if (stage == Stage::Listening)
      stopListening("Audio configuration changed. Listening restarts automatically.", false);
    worker.startThread();
  }
}
void PluginProcessor::releaseResources() {
  worker.signalThreadShouldExit();
  worker.stopThread(-1);
  aa::session::SongMap::clear(liveSlot);
  aa::session::LowTap::clear(liveSlot);
  aa::session::LiveBus::release(liveSlot);
  liveSlot = -1;
  if (node->fileBusy.exchange(false)) {
    node->fileCancel = true;
    std::lock_guard lock(node->mutex);
    node->fileRequest.clear();
    node->filePlan.reset();
  }
}
void PluginProcessor::processBlock(AudioBuffer<float> &audio, MidiBuffer &midi) {
  ScopedNoDenormals noDenormals;
  const int64 started = Time::getHighResolutionTicks();
  midi.clear();
  for (int c = getTotalNumInputChannels(); c < audio.getNumChannels(); c++)
    audio.clear(c, 0, audio.getNumSamples());
  if (audio.getNumChannels() < 1 || audio.getNumSamples() == 0)
    return;
  float tempo = 0;
  if (auto *playHead = getPlayHead())
    if (auto position = playHead->getPosition()) {
      if (auto bpm = position->getBpm())
        tempo = float(*bpm);
      if (!rendererOnly) {
        // Transport position identifies co-playing instances (Session.h). Unknown stays -1.
        auto t = position->getTimeInSeconds();
        transportSeconds.store(t ? *t : -1.0, std::memory_order_relaxed);
        auto samples = position->getTimeInSamples();
        transportSample.store(samples ? *samples : int64_t(-1), std::memory_order_relaxed);
        transportPlaying.store(position->getIsPlaying(), std::memory_order_relaxed);
      }
    }
  hostTempo.store(tempo, std::memory_order_relaxed);
  if (published.read(live))
    engine.set(live);
  if (resetLimiterStats.exchange(false, std::memory_order_relaxed)) {
    limiter.resetStatistics();
    plainLimiter.resetStatistics();
  }
  const float reserveTarget = master ? aa::gain(-live.peakReserve) : 1.f;
  const float outputTarget = master ? aa::gain(std::min(0.f, live.outputDb)) : 1.f;
  const float matchTarget = aa::gain(std::clamp(live.matchDb, -24.f, 24.f));
  const uint32_t epoch = node->requested.load(std::memory_order_relaxed);
  const bool analysing = !isNonRealtime();
  node->offline.store(!analysing, std::memory_order_relaxed);
  const float wanted = (hostBypass || bypassParam->get()) ? 1.f : 0.f;
  const float ramp = float(1 - std::exp(-1 / (rate * .02)));
  const float ceiling = aa::gain(live.ceiling - .15f);
  float blockLimiterDb = 0;
  // Sidechain key (tracks): the bus must be enabled by the host and carry a signal.
  const bool keyBus = !master && getBusCount(true) > 1 && getBus(true, 1)->isEnabled() && getChannelCountOfBus(true, 1) > 0;
  const int keyChannels = keyBus ? getChannelCountOfBus(true, 1) : 0;
  const int keyOffset = keyBus ? getChannelIndexInProcessBlockBuffer(true, 1, 0) : 0;
  const float keyDecay = float(std::exp(-1 / (rate * 1.5)));
  // Live interplay: what the other tracks of the project are doing right now.
  const int64_t liveNow = int64_t(Time::getMillisecondCounter());
  const double liveTransport = transportSeconds.load(std::memory_order_relaxed);
  const bool livePlaying = transportPlaying.load(std::memory_order_relaxed);
  if (!master && liveSlot >= 0) {
    // An instance that stands by is the same track as the one before it: it takes no part.
    // So does an instance on a bus: it carries the tracks, it is not one of them.
    const auto view = fedByInstance.load(std::memory_order_relaxed) || onBus.load(std::memory_order_relaxed)
                          ? aa::session::LiveView{}
                          : aa::session::LiveBus::view(liveSlot, liveTransport, livePlaying, liveNow, int(live.livePriority + .5f));
    engine.live(view.voice, view.kick, view.musicPower, view.peers > 0);
    engine.liveBandsAbove(view.above);
    engine.section(livePlaying ? sectionIntensity.load(std::memory_order_relaxed) : 0.f);
    engine.masterAsks(aa::session::MasterLink::asked(liveTransport, livePlaying && wanted < .5f, aa::session::MasterLink::now()), view.all);
  }
  // Two on one channel: a block that begins with exactly the sample another instance of the same
  // channel has just put out, at the same place in the song, is that instance's output. 150 such
  // blocks in a row make this one stand by; 50 that differ end it. Silent blocks say nothing.
  const int64_t signKey = transportSample.load(std::memory_order_relaxed);
  if (!master && liveSlot >= 0) {
    const float first = audio.getSample(0, 0);
    if (std::abs(first) > 1.e-6f) {
      const int from = aa::session::LiveBus::upstream(liveSlot, signKey, first);
      if (from >= 0) {
        feedMisses = 0;
        if (++feedHits >= 150) {
          feedHits = 150;
          fedByInstance.store(true, std::memory_order_relaxed);
          aa::session::LiveBus::slots()[size_t(from)].followedMs.store(liveNow, std::memory_order_relaxed);
        }
      } else {
        feedHits = 0;
        if (++feedMisses >= 50) {
          feedMisses = 50;
          fedByInstance.store(false, std::memory_order_relaxed);
        }
      }
    }
  }
  const bool fed = fedByInstance.load(std::memory_order_relaxed) || onBus.load(std::memory_order_relaxed);
  const bool polarityWanted = polarityFlip.load(std::memory_order_relaxed);
  const int alignWanted = std::clamp(alignSamples.load(std::memory_order_relaxed), 0, int(alignLine[0].size()) - 2);
  const int64_t tapStart = (!master && liveSlot >= 0 && livePlaying && !fed) ? signKey : int64_t(-1);
  const float ditherStep = master && live.ditherBits >= 8 ? std::pow(2.f, 1 - live.ditherBits) : 0.f;
  const float liveVoiceDecay = float(std::exp(-1 / (rate * .1))), liveLowDecay = float(std::exp(-1 / (rate * .06)));
  const float livePowerRate = float(1 - std::exp(-1 / (rate * 3.)));
  for (int off = 0; off < audio.getNumSamples(); off += maxBlock) {
    int count = std::min(maxBlock, audio.getNumSamples() - off);
    auto *wl = work.getWritePointer(0);
    auto *wr = work.getWritePointer(1);
    auto *dl = dry.getWritePointer(0);
    auto *dr = dry.getWritePointer(1);
    auto batch = fifo.begin();
    for (int i = 0; i < count; i++) {
      dl[i] = aa::finite(audio.getSample(0, off + i));
      dr[i] = channels > 1 ? aa::finite(audio.getSample(1, off + i)) : dl[i];
      wl[i] = dl[i];
      wr[i] = dr[i];
      float key = 0;
      for (int c = 0; c < keyChannels; c++)
        key = std::max(key, std::abs(aa::finite(audio.getSample(keyOffset + c, off + i))));
      keyEnvelope = std::max(key, keyEnvelope * keyDecay);
      engine.key(key, keyBus && keyEnvelope > 1.e-4f);
      if (!master) {
        // Polarity: a track found to cancel a related one is turned over (through zero in 20 ms).
        polarityNow += ramp * ((polarityWanted ? -1.f : 1.f) - polarityNow);
        wl[i] *= polarityNow;
        wr[i] *= polarityNow;
        // Alignment: the delay of a track that arrives early (a change cross-fades in 20 ms).
        if (alignMix >= 1 && alignWanted != alignTo) {
          alignFrom = alignTo;
          alignTo = alignWanted;
          alignMix = 0;
        }
        if (alignTo > 0 || alignFrom > 0) {
          const int size = int(alignLine[0].size());
          alignLine[0][size_t(alignPos)] = wl[i];
          alignLine[1][size_t(alignPos)] = wr[i];
          alignMix = std::min(1.f, alignMix + ramp * .5f);
          const int a = (alignPos + size - alignFrom) % size, b = (alignPos + size - alignTo) % size;
          wl[i] = alignLine[0][size_t(a)] + alignMix * (alignLine[0][size_t(b)] - alignLine[0][size_t(a)]);
          wr[i] = alignLine[1][size_t(a)] + alignMix * (alignLine[1][size_t(b)] - alignLine[1][size_t(a)]);
          alignPos = (alignPos + 1) % size;
        } else
          alignMix = 1;
        if (tapStart >= 0) {
          const float low = float(tapFilter.tick(.5f * (wl[i] + wr[i])));
          const int64_t at = tapStart + off + i;
          if (at % tapFactor == 0)
            aa::session::LowTap::write(liveSlot, at / tapFactor, low);
        }
      }
      engine.process(wl[i], wr[i]);
      if (liveSlot >= 0) {
        const float m = .5f * (wl[i] + wr[i]);
        const float band = float(liveVoiceFilter[1].tick(liveVoiceFilter[0].tick(m)));
        liveVoiceEnv = std::max(std::abs(band), liveVoiceEnv * liveVoiceDecay);
        liveLowEnv = std::max(std::abs(float(liveLowFilter.tick(m))), liveLowEnv * liveLowDecay);
        livePower += livePowerRate * (.5f * (wl[i] * wl[i] + wr[i] * wr[i]) - livePower);
        mapEnergy += .5 * (double(wl[i]) * wl[i] + double(wr[i]) * wr[i]);
        ++mapSamples;
      }
    }
    engine.clipOutside(master && live.limiterOn);
    if (master && live.limiterOn) {
      // Limiter: 4x oversampled true-peak detection, or sample-peak detection at the base rate.
      // With the limiter switched off by the user the chain output passes unlimited.
      if (live.truePeak && oversampling) {
        auto sub = dsp::AudioBlock<float>(work).getSubBlock(0, size_t(count));
        auto up = oversampling->processSamplesUp(sub);
        auto *l = up.getChannelPointer(0);
        auto *r = up.getChannelPointer(1);
        const bool clip = engine.wantsClip();
        for (size_t i = 0; i < up.getNumSamples(); i++) {
          if (clip) { // soft clipping at four times the rate: its harmonics do not fold back
            l[i] = aa::softClip(l[i], .85f);
            r[i] = aa::softClip(r[i], .85f);
          }
          limiter.process(l[i], r[i], ceiling);
        }
        oversampling->processSamplesDown(sub);
        blockLimiterDb = std::max(blockLimiterDb, limiter.peakReductionDb());
      } else {
        const bool clip = engine.wantsClip();
        for (int i = 0; i < count; i++) {
          if (clip) {
            wl[i] = aa::softClip(wl[i], .85f);
            wr[i] = aa::softClip(wr[i], .85f);
          }
          plainLimiter.process(wl[i], wr[i], ceiling);
        }
        blockLimiterDb = std::max(blockLimiterDb, plainLimiter.peakReductionDb());
      }
    }
    for (int i = 0; i < count; i++) {
      float originalL = bypassDelay[0].tick(dl[i]), originalR = bypassDelay[1].tick(dr[i]);
      bypassMix += ramp * (wanted - bypassMix);
      reserveGain += ramp * (reserveTarget - reserveGain);
      outputGain += ramp * (outputTarget - outputGain);
      matchGain += ramp * (matchTarget - matchGain);
      float wetL = wl[i], wetR = wr[i];
      if (master) {
        // Measured output reserve and the user's output trim (never above 0 dB) follow the limiter.
        wetL *= reserveGain * outputGain;
        wetR *= reserveGain * outputGain;
      }
      const float comparedL = originalL * matchGain, comparedR = originalR * matchGain;
      float l = wetL + bypassMix * (comparedL - wetL), r = wetR + bypassMix * (comparedR - wetR);
      l = aa::finite(l);
      r = aa::finite(r);
      if (ditherStep > 0) {
        // Dither for a fixed-point file: triangular noise of one step peak to peak on each side,
        // so that the rounding of the host's export adds noise instead of distortion.
        auto next = [this] {
          ditherSeed = ditherSeed * 1664525u + 1013904223u;
          return float(ditherSeed >> 8) * (1.f / 16777216.f);
        };
        l += (next() - next()) * ditherStep;
        r += (next() - next()) * ditherStep;
      }
      audio.setSample(0, off + i, l);
      if (channels > 1)
        audio.setSample(1, off + i, r);
      if (analysing && !fifo.put(batch, {dl[i], dr[i], wetL, wetR, epoch}))
        dropped.fetch_add(1, std::memory_order_relaxed);
    }
    fifo.end(batch);
  }
  if (master) {
    limiterPeakDb.store(live.truePeak ? limiter.peakReductionDb() : plainLimiter.peakReductionDb(), std::memory_order_relaxed);
    limiterNowDb.store(blockLimiterDb, std::memory_order_relaxed);
  }
  if (!master && liveSlot >= 0) {
    // The song map: the mean power of this track's output goes into the cell of the song it is at.
    const int cell = livePlaying && liveTransport >= 0 && wanted < .5f && !fed ? int(liveTransport / aa::session::SongMap::cellSeconds) : -1;
    if (cell != mapCell) {
      if (mapCell >= 0 && mapSamples > int64_t(rate * .5))
        aa::session::SongMap::write(liveSlot, mapCell, float(mapEnergy / double(mapSamples)));
      mapCell = cell;
      mapEnergy = 0;
      mapSamples = 0;
    }
    if (cell < 0) {
      mapEnergy = 0;
      mapSamples = 0;
    }
  }
  if (liveSlot >= 0)
    aa::session::LiveBus::publishBands(liveSlot, engine.bandPowers().data(), int(live.livePriority + .5f));
  if (liveSlot >= 0)
    aa::session::LiveBus::publish(liveSlot, liveVoiceEnv, liveLowEnv, livePower, int(live.liveKind + .5f), liveTransport,
                                  livePlaying && wanted < .5f && !fed, liveNow);
  if (liveSlot >= 0)
    aa::session::LiveBus::sign(liveSlot, signKey, audio.getSample(0, 0));
  compressorDb.store(engine.reduction(), std::memory_order_relaxed);
  keyDb.store(keyBus && keyEnvelope > 1.e-5f ? aa::db(keyEnvelope) : -100.f, std::memory_order_relaxed);
  sidechainActive.store(keyBus && keyEnvelope > 1.e-4f, std::memory_order_relaxed);
  expanderDb.store(engine.expansion(), std::memory_order_relaxed);
  riderGainDb.store(engine.riderDb(), std::memory_order_relaxed);
  glueDb.store(engine.glueReduction(), std::memory_order_relaxed);
  deesserDb.store(engine.deesserReduction(), std::memory_order_relaxed);
  for (int i = 0; i < 4; ++i)
    dynamicGrDb[size_t(i)].store(engine.adaptiveReduction(i), std::memory_order_relaxed);
  for (int i = 0; i < 3; ++i)
    bandGrDb[size_t(i)].store(engine.bandReduction(i), std::memory_order_relaxed);
  const double elapsed = Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - started);
  const float load = float(elapsed / (audio.getNumSamples() / rate));
  cpuLoad.store(cpuLoad.load(std::memory_order_relaxed) * .9f + load * .1f, std::memory_order_relaxed);
}
void PluginProcessor::processBlockBypassed(AudioBuffer<float> &b, MidiBuffer &m) {
  hostBypass = true;
  processBlock(b, m);
  hostBypass = false;
}
void PluginProcessor::configureOffline(const aa::Settings &s) {
  jassert(rendererOnly);
  published.write(s);
}
// ----------------------------------------------------------------------------- controls
void PluginProcessor::readControls() {
  aa::Controls c = controls;
  auto value = [&](const char *id, float fallback) {
    auto *p = parameter(id);
    return p ? p->convertFrom0to1(p->getValue()) : fallback;
  };
  c.intensity = value("intensity", 1);
  c.inputDb = value("input", 0);
  c.outputDb = value("output", 0);
  c.width = value("width", 0);
  c.air = value("air", 0);
  c.dcFilter = value("dcFilter", 0) >= .5f;
  if (!master) {
    c.focus = value("focus", 0);
    c.punch = value("punch", 0);
    c.warmth = value("warmth", 0);
    c.reverb = value("reverb", 0);
    c.delay = value("delay", 0);
    c.deess = value("deEss", 0);
    c.role = int(std::round(value("role", 0)));
  } else {
    c.style = int(std::round(value("style", 0)));
    c.profile = int(std::round(value("profile", 0)));
    c.targetLufs = value("targetLufs", -14);
    c.ceilingDb = value("ceiling", aa::limits::masterCeilingDbTP);
    c.loud = value("loud", 0);
    c.low = value("low", 0);
    c.mid = value("mid", 0);
    c.midHz = value("midHz", 800);
    c.high = value("high", 0);
    c.presence = value("presence", 0);
    c.body = value("body", 0);
    c.calm = value("calm", 0);
    c.dynamics = value("dynamics", 0);
    c.lowComp = value("lowComp", 1);
    c.midComp = value("midComp", 1);
    c.highComp = value("highComp", 1);
    c.thick = value("thick", 0);
    c.monoBass = int(std::round(value("monoBass", 0)));
    c.truePeak = value("truePeak", 1) >= .5f;
    c.unity = value("unity", 0) >= .5f;
    c.softClipOn = value("softClip", 0) >= .5f;
    c.limiter = value("limiter", 1) >= .5f;
    c.dither = int(std::round(value("dither", 0)));
  }
  if (sameControls(c, controls))
    return;
  const bool contextChanged = c.role != controls.role || c.style != controls.style || c.profile != controls.profile ||
                              (c.profile == int(aa::Profile::Custom) &&
                               (c.targetLufs != controls.targetLufs || c.ceilingDb != controls.ceilingDb));
  controls = c;
  context.role = aa::Role(std::clamp(c.role, 0, aa::roleCount - 1));
  context.style = aa::Style(std::clamp(c.style, 0, aa::styleCount - 1));
  context.profile = aa::Profile(std::clamp(c.profile, 0, aa::profileCount - 1));
  context.customLufs = c.targetLufs;
  context.customCeiling = c.ceilingDb;
  if (contextChanged && plan.committed && !hold)
    redecide(master ? std::string("Re-decided for style ") + aa::styleName(context.style) + ", profile " +
                          aa::profileName(context.profile) + "."
                    : std::string("Re-decided for role ") + aa::roleName(context.role) + ".");
  else
    publishEffective();
}
void PluginProcessor::writeControls(const aa::Controls &c) {
  auto set = [&](const char *id, float v) {
    if (auto *p = parameter(id)) {
      p->beginChangeGesture();
      p->setValueNotifyingHost(p->convertTo0to1(v));
      p->endChangeGesture();
    }
  };
  set("intensity", c.intensity);
  set("input", c.inputDb);
  set("output", c.outputDb);
  set("width", c.width);
  set("air", c.air);
  set("dcFilter", c.dcFilter ? 1.f : 0.f);
  set("focus", c.focus);
  set("punch", c.punch);
  set("warmth", c.warmth);
  set("reverb", c.reverb);
  set("delay", c.delay);
  set("deEss", c.deess);
  set("role", float(c.role));
  set("style", float(c.style));
  set("profile", float(c.profile));
  set("targetLufs", c.targetLufs);
  set("ceiling", c.ceilingDb);
  set("loud", c.loud);
  set("low", c.low);
  set("mid", c.mid);
  set("midHz", c.midHz);
  set("high", c.high);
  set("presence", c.presence);
  set("body", c.body);
  set("calm", c.calm);
  set("dynamics", c.dynamics);
  set("lowComp", c.lowComp);
  set("midComp", c.midComp);
  set("highComp", c.highComp);
  set("thick", c.thick);
  set("monoBass", float(c.monoBass));
  set("dither", float(c.dither));
  set("truePeak", c.truePeak ? 1.f : 0.f);
  set("unity", c.unity ? 1.f : 0.f);
  set("softClip", c.softClipOn ? 1.f : 0.f);
  set("limiter", c.limiter ? 1.f : 0.f);
}
void PluginProcessor::publishEffective() {
  aa::Features in, out;
  {
    std::lock_guard lock(node->mutex);
    in = node->input;
    out = node->output;
  }
  // Auto Master leaves half of its tonal cuts to the tracks while Auto Mixer instances play.
  const aa::Settings base = master && delegating ? aa::delegated(plan.settings) : plan.settings;
  aa::Settings s = aa::applyManual(aa::applyControls(base, controls, analysisFeatures, master), manual);
  s.matchDb = (controls.unity && in.valid && out.valid) ? std::clamp(out.lufs - in.lufs, -24.f, 24.f) : 0.f;
  effective = s;
  published.write(effective);
}
void PluginProcessor::note(const String &kind, const String &text) {
  log.push_back({Time::currentTimeMillis(), kind, text});
  while (log.size() > 40)
    log.pop_front();
}
aa::Plan PluginProcessor::decide(const aa::Features &features) const {
  aa::Context ctx = context;
  ctx.hostTempo = hostTempo.load();
  {
    std::lock_guard lock(node->mutex);
    ctx.trackName = node->name;
  }
  aa::Features f = features;
  f.sidechainDb = keyDb.load();
  return master ? aa::decideMaster(f, ctx) : aa::decideTrack(f, ctx);
}
// ----------------------------------------------------------------------------- decisions
void PluginProcessor::setStage(Stage next) {
  if (stage != next)
    stateDirty = true;
  stage = next;
}
void PluginProcessor::commit(aa::Plan p, bool ownAnalysis, bool recordUndo) {
  registered = false; // the session gets the full snapshot again
  stateDirty = true;
  node->metersWanted = true; // the pass is verified against the meters
  if (recordUndo) {
    previous = plan;
    hasPrevious = true;
  }
  p.version = plan.version + 1;
  p.committed = true;
  p.rules = aa::rulesVersion;
  plan = p;
  if (ownAnalysis) {
    analysisPlan = plan;
    ++analysisVersion;
  }
  publishEffective();
  node->resetMeters = true;
  resetLimiterStats = true;
  note(ownAnalysis ? "pass" : (p.fromSession ? "session" : "adjust"),
       "Pass " + String(int(plan.version)) + ": " + (p.reasons.empty() ? String("committed") : String(p.reasons.front())));
}
void PluginProcessor::startListening() {
  listenEpoch = node->requested.fetch_add(1) + 1;
  {
    std::lock_guard lock(node->mutex);
    node->learn = node->full = aa::Features{};
  }
  node->learning = true;
  node->progress = 0;
  refinedSeconds = 0;
  songEnded = false;
  stage = Stage::Listening;
  stageStartMs = Time::getMillisecondCounterHiRes();
  verification.clear();
  message = master ? "Listening to the mix. Keep the song playing."
                   : "Listening to this track. Keep the song playing.";
  stateDirty = true;
  note("listen", "Listening started");
}
void PluginProcessor::stopListening(const std::string &why, bool keepHold) {
  node->learning = false;
  node->requested.fetch_add(1);
  node->progress = 0;
  refinedSeconds = 1.e9;
  stage = plan.committed ? Stage::Stable : Stage::Idle;
  hold = keepHold;
  message = why;
}
void PluginProcessor::undo() {
  if (stage == Stage::Listening)
    stopListening("", true);
  if (!hasPrevious)
    return;
  aa::Plan restored = previous;
  restored.version = plan.version + 1;
  plan = restored;
  analysisPlan = restored;
  ++analysisVersion;
  hasPrevious = false;
  hold = true;
  refinedSeconds = 1.e9;
  registered = false;
  ownPending = false;
  stateDirty = true;
  publishEffective();
  node->resetMeters = true;
  resetLimiterStats = true;
  stage = plan.committed ? Stage::Stable : Stage::Idle;
  verification.clear();
  message = "Previous settings restored. Automatic analysis stays paused until you press Auto.";
  note("undo", "Previous pass restored");
}
void PluginProcessor::redecide(const std::string &why) {
  if (!analysisFeatures.valid || analysisFeatures.lufs < -65) {
    message = why + " It applies to the next analysis pass.";
    publishEffective();
    return;
  }
  aa::Plan p = decide(analysisFeatures);
  p.reasons.push_back(why);
  if (master)
    limiterBudget = aa::loudnessGoal(analysisFeatures, context).limiterBudgetDb;
  commit(p, true, true);
  stage = Stage::Applied;
  stageStartMs = Time::getMillisecondCounterHiRes();
  verification.clear();
  message = "Settings re-decided from the stored analysis. Verifying the processed audio.";
}
void PluginProcessor::runVerification(const aa::Features &before, const aa::Features &after) {
  auto v = aa::verify(plan, before, after, master, limiterPeakDb.load(), limiterBudget);
  verification = join(v.notes, " ").toStdString();
  note("verify", verification);
  if (!v.measured)
    return;
  if (!v.adjusted) {
    // Nothing regressed: the committed plan is verified as it stands.
    plan.verified = true;
    if (!plan.fromSession)
      analysisPlan.verified = true;
    return;
  }
  aa::Plan p = v.plan;
  p.reasons = plan.reasons;
  p.reasons.insert(p.reasons.end(), v.notes.begin(), v.notes.end());
  const bool own = !plan.fromSession;
  commit(p, false, false);
  if (own) {
    analysisPlan.settings = plan.settings; // the session builds on the verified track plan
    registered = false;
  }
}
void PluginProcessor::refine(const aa::Features &full) {
  const float before = analysisPlan.coverageSeconds;
  refinedSeconds = full.activeSeconds;
  aa::Plan p = decide(full);
  if (!full.valid || full.lufs < -65 || !materiallyDifferent(p.settings, analysisPlan.settings)) {
    verification += std::string(verification.empty() ? "" : " ") + "Analysis over " +
                    aa::number(float(full.activeSeconds), 0) + " s confirmed the committed settings.";
    return;
  }
  p.reasons.push_back("Refined from " + aa::number(float(full.activeSeconds), 0) +
                      " active seconds of the song; the previous decision used " + aa::number(before, 0) + " s.");
  if (master)
    limiterBudget = aa::loudnessGoal(full, context).limiterBudgetDb;
  analysisFeatures = full;
  if (!master && plan.fromSession && Time::getMillisecondCounterHiRes() - sessionSeenMs < 3000 && !ownPending) {
    // A session balance is playing. The finer analysis goes to the session first and what plays
    // changes once, with the balance in it: the track never falls back to its own level meanwhile.
    p.version = plan.version;
    p.committed = true;
    p.rules = aa::rulesVersion;
    analysisPlan = p;
    ++analysisVersion;
    registered = false;
    ownPending = true;
    ownPendingMs = Time::getMillisecondCounterHiRes();
    note("pass", "Finer analysis handed to the session: " + String(p.reasons.back()));
    return;
  }
  commit(p, true, true);
  stage = Stage::Applied;
  stageStartMs = Time::getMillisecondCounterHiRes();
  verification.clear();
}
void PluginProcessor::publishSnapshot(int64_t nowMs) {
  auto &registry = aa::session::Registry::instance();
  std::string name;
  {
    std::lock_guard lock(node->mutex);
    name = node->name;
  }
  const bool stable = stage == Stage::Stable && plan.committed;
  // The full snapshot (measurements, plan and its reasons) only when it changed; otherwise the few
  // values that move are written in place.
  const bool same = registered && publishedVersion == analysisVersion && publishedRole == int(context.role) + 100 * int(context.kind) &&
                    publishedValid == analysisFeatures.valid && publishedName == name;
  if (same && registry.beat(node->id, transportSeconds.load(), transportPlaying.load(), stable, hold, appliedBatch, nowMs))
    return;
  aa::session::Snapshot s;
  s.id = node->id;
  s.name = name;
  s.features = analysisFeatures;
  s.plan = analysisPlan;
  s.plan.version = analysisVersion;
  s.role = int(context.role);
  s.kind = int(context.kind);
  s.transportSeconds = transportSeconds.load();
  s.playing = transportPlaying.load();
  s.stable = stable;
  s.holding = hold;
  s.heartbeatMs = nowMs;
  s.sessionBatch = appliedBatch;
  registry.publish(s);
  registered = true;
  publishedVersion = analysisVersion;
  publishedRole = int(context.role) + 100 * int(context.kind);
  publishedValid = analysisFeatures.valid;
  publishedName = name;
}
// The scope changed (or was read from a project). An instance on a bus leaves the session of the
// tracks: it is taken out of the registry, and it neither reads nor writes the live interplay.
void PluginProcessor::setScope() {
  const bool bus = !master && context.scope != aa::MixScope::Track;
  onBus.store(bus, std::memory_order_relaxed);
  if (!bus)
    return;
  if (node)
    aa::session::Registry::instance().remove(node->id);
  aa::session::LowTap::clear(liveSlot);
  aa::session::SongMap::clear(liveSlot);
  registered = false;
  ownPending = false;
  sessionNow = {};
  stateDirty = true;
}
void PluginProcessor::coordinate(int64_t nowMs) {
  // Read in place first: only the coordinator of a settled group whose make-up changed copies it.
  if (sessionNow.size < 2 || !sessionNow.coordinator || !sessionNow.allStable || sessionNow.configuration == sessionDone)
    return;
  auto &registry = aa::session::Registry::instance();
  auto group = registry.group(node->id, nowMs);
  if (group.size() < 2 || aa::session::Registry::coordinator(group) != node->id)
    return;
  for (auto &member : group)
    if (!member.stable || !member.features.valid)
      return;
  const uint64_t configuration = aa::session::Registry::configuration(group);
  if (configuration == sessionDone)
    return;
  std::vector<aa::SessionTrack> tracks;
  for (auto &member : group)
    tracks.push_back({member.id, member.name, member.features, member.plan, aa::Role(std::clamp(member.role, 0, aa::roleCount - 1)),
                      aa::MixKind(std::clamp(member.kind, 0, 2))});
  auto plans = aa::balanceSession(tracks);
  const uint64_t batch = registry.newBatch();
  for (size_t i = 0; i < group.size(); ++i) {
    if (group[i].holding)
      continue;
    aa::session::Command c;
    c.batch = batch;
    c.basePlanVersion = group[i].plan.version;
    c.settings = plans[i].settings;
    c.reasons = plans[i].reasons;
    if (c.reasons.empty())
      c.reasons.push_back("Session balance across " + std::to_string(group.size()) +
                          " co-playing tracks left this track unchanged.");
    c.coordinator = node->id;
    registry.post(group[i].id, c);
  }
  sessionDone = configuration;
}
void PluginProcessor::applySessionCommand(const aa::session::Command &c) {
  if (hold || stage != Stage::Stable || c.basePlanVersion != analysisVersion || c.protocol != aa::sessionProtocol)
    return;
  ownPending = false;
  appliedBatch = c.batch;
  // The session is balanced again whenever any of its tracks changes. A track the new balance
  // leaves as it was gets the same answer again: nothing is committed, measured anew or verified.
  if (plan.fromSession && sessionSettingsValid && sessionBase == analysisVersion && sameSettings(c.settings, sessionSettings))
    return;
  sessionSettings = c.settings;
  sessionBase = analysisVersion;
  sessionSettingsValid = true;
  aa::Plan p = analysisPlan;
  p.settings = c.settings;
  p.fromSession = true;
  p.reasons.insert(p.reasons.end(), c.reasons.begin(), c.reasons.end());
  if (sameSettings(c.settings, plan.settings)) {
    // The balance asks for what already plays: it is noted, and the audio is left alone.
    p.version = plan.version;
    p.committed = true;
    p.verified = plan.verified;
    plan = p;
    stateDirty = true;
    return;
  }
  commit(p, false, true);
  stage = Stage::Applied;
  stageStartMs = Time::getMillisecondCounterHiRes();
  verification.clear();
  message = "Whole-song balance applied; verifying the result.";
}
// Polarity and alignment against the tracks that play along (every two seconds while playing).
// Polarity: a pair is the same source when its low bands correlate strongly within 1.5 ms; when
// that correlation is negative three checks in a row, the track that claimed its slot later is
// turned over (so two tracks never both turn). Alignment: against every related track of the same
// polarity (0.7 or more); a track that arrives 0.1 to 6 ms early three checks in a row is delayed
// by that much, a late one does nothing. One correlation per pair serves both. A pair found
// unrelated three times running is looked at again every 16 s only: in a session of many tracks
// nearly every pair is unrelated, and this is what keeps the check from growing with their square.
void PluginProcessor::relateTracks(int64_t nowMs) {
  if (master || liveSlot < 0 || standby || !transportPlaying.load() || nowMs - polarityCheckedMs < 2000)
    return;
  polarityCheckedMs = nowMs;
  ++relationRound;
  auto &bus = aa::session::LiveBus::slots();
  const int reach = std::max(1, int(std::round(.0015 * rate / tapFactor)));
  bool cancels = false;
  float earlyMs = 0;
  for (int other = 0; other < aa::session::LiveBus::capacity; ++other) {
    if (other == liveSlot)
      continue;
    const uint64_t owner = bus[size_t(other)].owner.load(std::memory_order_relaxed);
    if (owner != peerOwner[size_t(other)]) {
      peerOwner[size_t(other)] = owner;
      peerMisses[size_t(other)] = 0;
    }
    if (owner == 0 || (peerMisses[size_t(other)] >= 3 && (relationRound + uint32_t(other)) % 8 != 0))
      continue;
    const auto r = aa::session::LowTap::relation(liveSlot, other);
    if (!r.valid)
      continue; // silent or at another place of the song: neither related nor unrelated
    if (std::abs(r.correlation) < .5f) {
      if (peerMisses[size_t(other)] < 3)
        ++peerMisses[size_t(other)];
      continue;
    }
    peerMisses[size_t(other)] = 0;
    if (other < liveSlot && r.correlation <= -.6f && std::abs(r.lag) <= reach)
      cancels = true;
    if (r.correlation >= .7f)
      earlyMs = std::max(earlyMs, float(r.lagFine * tapFactor * 1000 / rate));
  }
  flipVotes = cancels ? flipVotes + 1 : 0;
  if (flipVotes >= 3) {
    flipVotes = 0;
    polarityFlip.store(!polarityFlip.load());
    stateDirty = true;
    note("polarity", "Polarity turned over: below 350 Hz this track was cancelling a track that carries the same source.");
    message = "Polarity turned over: this track was cancelling a related track in the low end.";
  }
  if (flipVotes != 0)
    return;
  const float already = float(alignSamples.load() * 1000 / rate);
  if (earlyMs >= .1f && already + earlyMs <= aa::limits::maxAlignMs) {
    alignVotes = std::abs(earlyMs - alignCandidateMs) < .15f ? alignVotes + 1 : 1;
    alignCandidateMs = earlyMs;
    if (alignVotes >= 3) {
      alignVotes = 0;
      alignSamples.store(alignSamples.load() + int(std::lround(earlyMs * rate / 1000)));
      stateDirty = true;
      note("align", "Delayed by " + String(already + earlyMs, 2) + " ms: this track arrived earlier than a track that carries the same source.");
      message = "Aligned with a related track (" + aa::number(already + earlyMs, 2) + " ms).";
    }
  } else
    alignVotes = 0;
}
void PluginProcessor::timerCallback() {
  if (rendererOnly)
    return;
  const int64_t nowMs = Time::currentTimeMillis();
  const double nowHi = Time::getMillisecondCounterHiRes();
  readControls();
  if (!master) {
    // Two on one channel: the instance that is fed by the other stands by. It keeps what it had
    // set, stops listening and takes no part in the session; the first one does the work.
    const bool fed = fedByInstance.load();
    if (fed != standby) {
      standby = fed;
      stateDirty = true;
      if (standby) {
        if (stage == Stage::Listening)
          stopListening("", false);
        aa::session::Registry::instance().remove(node->id);
        aa::session::LowTap::clear(liveSlot);
        aa::session::SongMap::clear(liveSlot);
        registered = false;
        ownPending = false;
        note("standby", "Another Auto Mixer comes before this one on the same channel: this one stands by.");
      } else
        note("standby", "No other Auto Mixer feeds this one any more: it works again.");
    }
    const bool wasFollowed = followed;
    followed = liveSlot >= 0 && int64_t(Time::getMillisecondCounter()) -
                                        aa::session::LiveBus::slots()[size_t(liveSlot)].followedMs.load(std::memory_order_relaxed) < 1500;
    if (followed != wasFollowed)
      stateDirty = true;
    // The channel's name, for the instances after this one.
    std::string name;
    {
      std::lock_guard lock(node->mutex);
      name = node->name;
    }
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : name)
      h = (h ^ c) * 1099511628211ull;
    if (h != nameHash || liveSlot >= 0) {
      nameHash = h;
      if (liveSlot >= 0)
        aa::session::LiveBus::slots()[size_t(liveSlot)].nameHash.store(h, std::memory_order_relaxed);
    }
  }
  // The meters are kept for whoever reads them; nobody does on a settled track with its window shut.
  node->metersWanted.store(master || editorVisible.load() || stage == Stage::Applied || controls.unity);
  {
    // Collect worker results under the lock, act on them after releasing it (commit() and
    // publishEffective() take the same mutex).
    std::optional<aa::Plan> filePlan;
    std::optional<aa::Reference> reference;
    aa::Features fileFeatures;
    std::string fileMessage, referenceError;
    {
      std::lock_guard lock(node->mutex);
      if (node->filePlan) {
        filePlan = *node->filePlan;
        fileFeatures = node->learn;
        node->filePlan.reset();
      }
      fileMessage = std::exchange(node->fileMessage, std::string{});
      if (node->referenceResult) {
        reference = *node->referenceResult;
        node->referenceResult.reset();
      }
      referenceError = std::exchange(node->referenceError, std::string{});
    }
    if (filePlan && !hold) {
      analysisFeatures = fileFeatures;
      commit(*filePlan, true, true);
      stage = Stage::Stable;
      refinedSeconds = 1.e9;
      verification = "Verified by complete-file candidate renders.";
    }
    if (!fileMessage.empty())
      message = fileMessage;
    if (reference) {
      context.reference = *reference;
      referencePending = true;
      note("reference", "Reference loaded: " + String(context.reference.name) + " (" +
                            String(context.reference.lufs, 1) + " LUFS)");
      message = "Reference recording measured: " + context.reference.name + ".";
    }
    if (!referenceError.empty()) {
      message = referenceError;
      note("reference", String(message));
    }
  }
  if (referencePending && stage != Stage::Listening) {
    referencePending = false;
    if (plan.committed && !hold)
      redecide("Matched toward the reference recording " + context.reference.name + ".");
  }
  if (isNonRealtime()) {
    if (stage == Stage::Listening)
      stopListening("Offline render: analysis is suspended; the committed settings continue.", false);
    return;
  }
  aa::Features input, output, learn, full;
  {
    std::lock_guard lock(node->mutex);
    input = node->input;
    output = node->output;
    learn = node->learn;
    full = node->full;
  }
  if (nowMs - lastHistoryMs >= 250) {
    lastHistoryMs = nowMs;
    const aa::Features &source = output.valid ? output : input;
    loudnessHistory.push_back(nowMs - node->lastAudio.load() < 300 ? source.shortTerm : -100.f);
    while (loudnessHistory.size() > 240)
      loudnessHistory.pop_front();
    if (controls.unity)
      publishEffective(); // keep the loudness-matched comparison gain current
  }
  const bool active = nowMs - node->lastActive.load() < 500;
  // End of the song: the transport stopped after playing, or the audio has been silent for 3 s
  // after at least 20 active seconds were heard.
  const bool playing = transportPlaying.load(std::memory_order_relaxed);
  const bool stopped = wasPlaying && !playing;
  wasPlaying = playing;
  const aa::Features &fullNow = full;
  const bool silent = nowMs - node->lastActive.load() > 3000;
  const bool ended = fullNow.valid && fullNow.activeSeconds >= aa::limits::fastAnalysisSeconds && (stopped || silent) && !songEnded;
  if (ended)
    songEnded = true;
  if (active && !silent)
    songEnded = false;
  switch (stage) {
  case Stage::Idle:
    if (standby)
      message = "";
    else if (!hold && !plan.committed && active)
      startListening();
    else if (!hold)
      message = plan.committed ? "" : "Waiting for audio. Play the song to start automatically.";
    break;
  case Stage::Listening: {
    const bool finished = node->finished.load() >= listenEpoch;
    const bool whole = listenMode == "whole";
    // Quick: decide after 20 active seconds (or 2 minutes). Whole song: wait for the song to end
    // (or 12 minutes), then decide from everything heard.
    const bool timeout = whole ? (nowHi - stageStartMs > 720000 && fullNow.valid && fullNow.activeSeconds >= 3)
                               : (nowHi - stageStartMs > 120000 && learn.valid);
    const bool decideNow = whole ? ((finished && ended) || timeout) : (finished || timeout);
    if (whole && finished && !ended && !timeout)
      message = "Listening to the whole song (" + std::to_string(int(fullNow.activeSeconds)) + " s heard). Settings apply when it ends or you stop.";
    if (decideNow) {
      const aa::Features &basis = whole && fullNow.valid && fullNow.activeSeconds >= learn.activeSeconds ? fullNow : learn;
      aa::Plan p = decide(basis);
      if (basis.valid && basis.lufs > -65) {
        if (timeout && !whole)
          p.reasons.push_back("Committed after " + aa::number(float(basis.activeSeconds), 0) +
                              " active seconds, fewer than the 20 preferred: a starting point.");
        if (whole)
          p.reasons.push_back("Decided from the whole song: " + aa::number(float(basis.activeSeconds), 0) + " active seconds heard before the first setting was applied.");
        if (master)
          limiterBudget = aa::loudnessGoal(basis, context).limiterBudgetDb;
        analysisFeatures = basis;
        refinedSeconds = basis.activeSeconds;
        commit(p, true, true);
        stage = Stage::Applied;
        stageStartMs = nowHi;
        message = "Settings applied. Verifying the processed audio.";
      } else
        startListening();
    }
    break;
  }
  case Stage::Applied:
    if (output.valid && output.activeSeconds >= 8 && input.valid) {
      runVerification(input, output);
      stage = Stage::Stable;
      stageStartMs = nowHi;
      message = "";
    } else if (nowHi - stageStartMs > 180000) {
      verification = "Verification skipped: no processed audio arrived within three minutes.";
      stage = Stage::Stable;
    }
    break;
  case Stage::Stable:
    // Keep learning: refine after every further minute of the song and once more when it ends,
    // whenever the fuller picture materially differs from the decision that plays.
    if (!standby && full.valid && (full.activeSeconds >= std::max(double(aa::limits::fullAnalysisSeconds), refinedSeconds + 60) ||
                                   (ended && full.activeSeconds > refinedSeconds + 5)))
      refine(full);
    break;
  }
  if (master && !rendererOnly) {
    // Ask the tracks for half of the tonal cuts and see whether any track is there to take them.
    const int64_t linkNow = aa::session::MasterLink::now();
    std::array<float, aa::liveBands> ask{};
    if (plan.committed && !hold && transportPlaying.load())
      ask = aa::masterRequest(plan.settings);
    aa::session::MasterLink::request(ask, transportSeconds.load(), linkNow);
    const bool wanted = plan.committed && transportPlaying.load() && aa::session::MasterLink::tracksPresent(linkNow) &&
                        *std::max_element(ask.begin(), ask.end()) > .01f;
    if (wanted != delegating) {
      delegating = wanted;
      publishEffective();
      note("link", delegating ? "Auto Mixer tracks are playing: half of the tonal cuts is handed to the tracks that cause them."
                              : "No Auto Mixer track is playing: the tonal cuts are made here in full.");
    }
  }
  if (!master && !standby && context.scope == aa::MixScope::Track) {
    publishSnapshot(nowMs);
    sessionNow = aa::session::Registry::instance().summary(node->id, nowMs);
    if (sessionNow.size >= 2)
      sessionSeenMs = nowHi;
    relateTracks(nowMs);
    if (nowMs - sectionCheckedMs >= 500) { // how full the section of the song is that plays now
      sectionCheckedMs = nowMs;
      sectionIntensity.store(transportPlaying.load() ? aa::session::SongMap::intensityShared(transportSeconds.load(), nowMs) : 0.f, std::memory_order_relaxed);
    }
    if (stage == Stage::Stable)
      coordinate(nowMs);
    if (auto c = aa::session::Registry::instance().take(node->id))
      applySessionCommand(*c);
    // A finer analysis waits for the session's answer. When the session has gone, or does not
    // answer within half a minute, the track applies it by itself.
    if (ownPending && stage == Stage::Stable && !hold && (nowHi - sessionSeenMs > 3000 || nowHi - ownPendingMs > 30000)) {
      ownPending = false;
      commit(aa::Plan(analysisPlan), true, true);
      stage = Stage::Applied;
      stageStartMs = nowHi;
      verification.clear();
    }
  } else if (!master)
    sessionNow = {};
  {
    // The figure the interface shows: it rises at once and falls after two seconds of fewer tracks.
    const int tracks = master || standby || context.scope != aa::MixScope::Track ? 1 : std::max(1, sessionNow.size);
    if (tracks >= tracksShown || standby || nowHi - tracksLowerMs > 2000) {
      if (tracks != tracksShown)
        stateDirty = true;
      tracksShown = tracks;
      tracksLowerMs = nowHi;
    }
  }
  const int stageNow = int(stage) * 4 + (hold ? 1 : 0) + (standby ? 2 : 0);
  if (stageNow != stageSent) {
    stageSent = stageNow;
    stateDirty = true;
  }
}
// ----------------------------------------------------------------------------- result page
// One page in plain words: what was measured, what was done and why, what was checked, and for a
// track the other tracks it plays with. Written to Documents/Auto Audio/Reports and returned.
File PluginProcessor::writeReport(bool open) {
  auto text = [](const String &s) { return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;"); };
  String name;
  aa::Features in, out;
  {
    std::lock_guard lock(node->mutex);
    name = node->name;
    in = node->input;
    out = node->output;
  }
  const String product = master ? "Auto Master" : "Auto Mixer";
  String h;
  h << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    << "<title>" << text(name) << " - " << product << " result</title><style>"
    << ":root{--bg:#0f1115;--card:#171a21;--line:#262b36;--text:#e8eaf0;--dim:#9aa3b5;--accent:" << (master ? "#c9a25e" : "#5ec9b0") << "}"
    << "@media(prefers-color-scheme:light){:root{--bg:#f5f6f8;--card:#fff;--line:#dfe3ea;--text:#1a1d24;--dim:#5b6475}}"
    << "body{margin:0;background:var(--bg);color:var(--text);font:15px/1.55 system-ui,Segoe UI,sans-serif}main{max-width:820px;margin:0 auto;padding:28px 16px 48px}"
    << "h1{font-size:22px;margin:0 0 2px}h2{font-size:13px;letter-spacing:.08em;text-transform:uppercase;color:var(--accent);margin:0 0 10px}"
    << ".sub{color:var(--dim);margin:0 0 22px}section{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:16px 18px;margin:0 0 14px}"
    << "ul{margin:0;padding-left:18px}li{margin:0 0 7px}table{border-collapse:collapse;width:100%}td,th{text-align:left;padding:5px 10px 5px 0;border-bottom:1px solid var(--line)}"
    << "th{color:var(--dim);font-weight:500}td.n{font-variant-numeric:tabular-nums;white-space:nowrap}.dim{color:var(--dim)}</style></head><body><main>";
  h << "<h1>" << text(name) << "</h1><p class=\"sub\">" << product << " " << aa::productVersion << " &middot; "
    << Time::getCurrentTime().toString(true, true, false, true) << "</p>";
  if (!plan.committed) {
    h << "<section><h2>Nothing decided yet</h2><p>" << text(String(message.empty() ? "Play the song so the plugin can listen." : message)) << "</p></section>";
  } else {
    h << "<section><h2>What was heard</h2><p>" << text(String(aa::describe(analysisFeatures, context.kind))) << ".</p><table><tr><th></th><th>Before</th><th>After</th></tr>";
    auto row = [&](const char *label, float a, float b, const char *unit, int digits) {
      auto value = [&](float v) { return v > -99 && std::isfinite(v) ? String(v, digits) + " " + unit : String("&mdash;"); };
      h << "<tr><td>" << label << "</td><td class=\"n\">" << value(a) << "</td><td class=\"n\">" << value(b) << "</td></tr>";
    };
    const aa::Features &before = in.valid ? in : analysisFeatures;
    row("Loudness", before.lufs, out.valid ? out.lufs : -100.f, "LUFS", 1);
    row("True peak", before.truePeak, out.valid ? out.truePeak : -100.f, "dBTP", 1);
    row("Peak to average", before.crest, out.valid ? out.crest : -100.f, "dB", 1);
    row("Loudness range", before.lra, out.valid ? out.lra : -100.f, "LU", 1);
    if (master)
      row("Peak after a lossy encoder's cut", before.codecPeak, out.valid ? out.codecPeak : -100.f, "dBTP", 1);
    h << "</table></section><section><h2>What was done, and why</h2><ul>";
    for (auto &r : plan.reasons)
      h << "<li>" << text(String(r)) << "</li>";
    h << "</ul></section>";
    if (!verification.empty())
      h << "<section><h2>What was checked afterwards</h2><p>" << text(String(verification)) << "</p></section>";
    String notes;
    if (!master && polarityFlip.load())
      notes << "<li>Polarity turned over: the track was cancelling a related track in the low end.</li>";
    if (!master && alignSamples.load() > 0)
      notes << "<li>Delayed by " << String(double(alignSamples.load()) * 1000 / rate, 2) << " ms to line up with a related track.</li>";
    if (master && delegating)
      notes << "<li>Half of the tonal cuts is being made on the Auto Mixer tracks that cause them, the other half here.</li>";
    if (master && effective.ditherBits > 0)
      notes << "<li>Dither for a " << int(effective.ditherBits) << "-bit file is on.</li>";
    if (hold)
      notes << "<li>Automatic changes are paused (Hold).</li>";
    if (notes.isNotEmpty())
      h << "<section><h2>Also</h2><ul>" << notes << "</ul></section>";
  }
  if (!master) {
    const auto group = aa::session::Registry::instance().group(node->id, Time::currentTimeMillis());
    if (group.size() > 1) {
      h << "<section><h2>Playing together</h2><table><tr><th>Track</th><th>Taken as</th><th>Level</th><th>Last session decision</th></tr>";
      for (auto &m : group) {
        const aa::Part part = aa::partFor(m.features, m.name, aa::Role(std::clamp(m.role, 0, aa::roleCount - 1)), aa::MixKind(std::clamp(m.kind, 0, 2)));
        String last = "&mdash;";
        for (auto it = m.plan.reasons.rbegin(); it != m.plan.reasons.rend(); ++it)
          if (it->rfind("Character:", 0) != 0) {
            last = text(String(*it));
            break;
          }
        h << "<tr><td>" << text(String(m.name)) << (m.id == node->id ? " <span class=\"dim\">(this track)</span>" : "") << "</td><td>" << aa::partName(part)
          << "</td><td class=\"n\">" << (m.features.valid ? String(m.features.lufs + m.plan.settings.gainDb, 1) + " LUFS" : String("&mdash;")) << "</td><td>" << last << "</td></tr>";
      }
      h << "</table></section>";
    }
  }
  h << "<p class=\"dim\">Every figure on this page was measured by the plugin on this computer. Nothing was sent anywhere.</p></main></body></html>";
  const File folder = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Auto Audio").getChildFile("Reports");
  folder.createDirectory();
  const File file = folder.getChildFile(File::createLegalFileName(name + " - " + product + " - " + Time::getCurrentTime().formatted("%Y-%m-%d %H%M%S") + ".html"));
  if (!file.replaceWithText(h, false, false, "\n"))
    return {};
  if (open)
    file.startAsProcess();
  return file;
}
// ----------------------------------------------------------------------------- bridge
void PluginProcessor::command(const var &v) {
  const auto type = v["type"].toString();
  stateDirty = true; // whatever the command changes is shown at once
  if (type == "ready") {
    uiReadyMs.store(Time::currentTimeMillis());
    uiLog("ready: bridge " + v["bridge"].toString());
  } else if (type == "error") {
    uiError = v["message"].toString();
    uiLog("page error: " + uiError);
  } else if (type == "auto" && standby) {
    message = "Another Auto Mixer comes before this one on the same track. Remove one of the two.";
  } else if (type == "auto") {
    if (stage == Stage::Listening)
      stopListening("Analysis cancelled. Press Auto to listen again.", true);
    else {
      // A pressed Auto listens afresh and re-decides everything the user has not locked or
      // bypassed: plain manual tweaks are released so the new pass can set them.
      const auto &f = aa::fields();
      for (size_t i = 0; i < f.size(); ++i) {
        const int gi = groupIndexOf(f[i].group);
        if (gi >= 0 && !(((lockMask | offMask) >> gi) & 1u))
          manual.hold(int(i), false);
      }
      hold = false;
      startListening();
    }
  } else if (type == "report") {
    const File file = writeReport(!bool(v["quiet"]));
    message = file == File() ? "The result page could not be written." : "Result page written to " + file.getFullPathName().toStdString() + ".";
    note("report", String(message));
  } else if (type == "undo")
    undo();
  else if (type == "bypass") {
    bypassParam->beginChangeGesture();
    bypassParam->setValueNotifyingHost(bool(v["value"]) ? 1.f : 0.f);
    bypassParam->endChangeGesture();
  } else if (type == "param") {
    if (auto *p = parameter(v["id"].toString().toRawUTF8())) {
      const float value = float(v["value"]);
      if (std::isfinite(value)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
        readControls();
      }
    }
  } else if (type == "set") {
    const int index = aa::fieldIndex(v["field"].toString().toStdString());
    const float value = float(v["value"]);
    if (index >= 0 && std::isfinite(value)) {
      const auto &f = aa::fields()[size_t(index)];
      const int gi = groupIndexOf(f.group);
      if (gi >= 0 && ((offMask >> gi) & 1u)) { // a tweak brings a bypassed module back
        for (size_t j = 0; j < aa::fields().size(); ++j)
          if (std::strcmp(aa::fields()[j].group, f.group) == 0)
            manual.hold(int(j), false);
        offMask &= ~(1u << gi);
      }
      const float autoValue = f.get(plan.settings);
      const bool logScale = std::strcmp(f.unit, "Hz") == 0 && f.lo > 0 && autoValue > 0 && value > 0;
      const bool nearAuto = logScale ? std::abs(std::log(value / autoValue)) <= std::log(f.hi / f.lo) / 150.f
                                     : std::abs(value - autoValue) <= (f.hi - f.lo) / 150.f;
      if (nearAuto) { // back at the automatic value: release
        manual.hold(index, false);
        publishEffective();
        return;
      }
      f.set(manual.values, value);
      manual.hold(index, true);
      publishEffective();
      note("manual", String(f.label) + " set to " + String(f.get(manual.values), 2) + " " + f.unit);
    }
  } else if (type == "release") {
    const int index = aa::fieldIndex(v["field"].toString().toStdString());
    if (index >= 0) {
      manual.hold(index, false);
      const int gi = groupIndexOf(aa::fields()[size_t(index)].group);
      if (gi >= 0)
        lockMask &= ~(1u << gi); // a lock no longer covers every field
      publishEffective();
    }
  } else if (type == "lock") {
    const auto group = v["group"].toString().toStdString();
    aa::lockGroup(manual, effective, group, bool(v["value"]));
    if (const int gi = groupIndexOf(group.c_str()); gi >= 0) {
      if (bool(v["value"])) {
        lockMask |= 1u << gi;
        offMask &= ~(1u << gi);
      } else
        lockMask &= ~(1u << gi);
    }
    publishEffective();
    note("lock", String(group) + (bool(v["value"]) ? " locked at its current values" : " unlocked"));
  } else if (type == "module") {
    // Module off = every field of the group held at its neutral value; on = released to the plan.
    const auto group = v["group"].toString().toStdString();
    const bool on = bool(v["value"]);
    const auto &f = aa::fields();
    for (size_t i = 0; i < f.size(); ++i)
      if (group == f[i].group) {
        if (!on)
          f[i].set(manual.values, aa::bypassedValue(f[i]));
        manual.hold(int(i), !on);
      }
    if (const int gi = groupIndexOf(group.c_str()); gi >= 0) {
      if (on)
        offMask &= ~(1u << gi);
      else {
        offMask |= 1u << gi;
        lockMask &= ~(1u << gi);
      }
    }
    publishEffective();
    note("module", String(group) + (on ? " enabled" : " bypassed"));
  } else if (type == "slot") {
    const int next = std::clamp(int(v["value"]), 0, 2);
    slots[size_t(slot)] = controls;
    slot = next;
    writeControls(slots[size_t(slot)]);
    readControls();
    note("snapshot", String("Snapshot ") + String::charToString(juce_wchar('A' + slot)) + " selected");
  } else if (type == "mode") {
    const auto m = v["value"].toString();
    if (m == "simple" || m == "advanced" || m == "expert")
      uiMode = m;
  } else if (type == "listen") {
    const auto m = v["value"].toString();
    if (m == "whole" || m == "quick")
      listenMode = m;
  } else if (type == "kind" && !master) {
    // Vocal or instrument mixing, chosen on the landing page or with the tabs. A committed plan is
    // decided again from the stored measurements; otherwise the choice applies to the first pass.
    const auto m = v["value"].toString();
    const aa::MixKind next = m == "vocal" ? aa::MixKind::Vocal : m == "instrument" ? aa::MixKind::Instrument : context.kind;
    if (next != context.kind) {
      context.kind = next;
      registered = false;
      note("kind", next == aa::MixKind::Vocal ? "Vocal mixing chosen" : "Instrument mixing chosen");
      if (plan.committed && !hold && stage != Stage::Listening)
        redecide(next == aa::MixKind::Vocal ? "Decided again for vocal mixing." : "Decided again for instrument mixing.");
    }
  } else if (type == "scope" && !master) {
    // What the instance stands on: one track, a group of tracks, or the whole song (rules 18). On a
    // bus it leaves the session of the tracks (it carries them, it is not one of them) and decides
    // from the sum it hears. The whole song is neither a voice nor one instrument.
    const auto m = v["value"].toString();
    const aa::MixScope next = m == "group" ? aa::MixScope::Group : m == "song" ? aa::MixScope::Song : m == "track" ? aa::MixScope::Track : context.scope;
    if (next != context.scope) {
      context.scope = next;
      if (next == aa::MixScope::Song && context.kind == aa::MixKind::Unset)
        context.kind = aa::MixKind::Instrument;
      setScope();
      note("scope", next == aa::MixScope::Song ? "Mixing the whole song" : next == aa::MixScope::Group ? "Mixing a group of tracks" : "Mixing one track");
      if (plan.committed && !hold && stage != Stage::Listening)
        redecide(next == aa::MixScope::Song ? "Decided again for the whole song." : next == aa::MixScope::Group ? "Decided again for a group of tracks." : "Decided again for one track.");
    }
  } else if (type == "reset") {
    writeControls(aa::Controls{});
    manual = aa::Manual{};
    lockMask = offMask = 0;
    readControls();
    publishEffective();
    note("reset", "Controls and manual values reset to automatic");
  } else if (type == "clearReference")
    clearReference();
}
void PluginProcessor::setReferenceFile(const File &file) {
  {
    std::lock_guard lock(node->mutex);
    node->referenceRequest = file.getFullPathName();
    node->referenceError.clear();
    node->referenceResult.reset();
    node->referenceBusy = true;
  }
  message = "Measuring the reference recording " + file.getFileName().toStdString() + ".";
  if (!worker.isThreadRunning() && !rendererOnly)
    worker.startThread();
  worker.notify();
}
void PluginProcessor::clearReference() {
  if (!context.reference.valid)
    return;
  context.reference = aa::Reference{};
  note("reference", "Reference cleared");
  if (plan.committed && !hold)
    redecide("Reference recording removed; decisions return to the audio alone.");
}
var PluginProcessor::snapshot() {
  auto *d = new DynamicObject();
  d->setProperty("bridge", aa::bridgeVersion);
  d->setProperty("product", aa::productVersion);
  d->setProperty("mode", master ? "master" : "mixer");
  aa::Features input, output, learn;
  String name;
  bool fileBusy = node->fileBusy.load(), referenceBusy = node->referenceBusy.load();
  {
    std::lock_guard lock(node->mutex);
    input = node->input;
    output = node->output;
    learn = node->learn;
    name = node->name;
    d->setProperty("fileReport", node->fileReport);
  }
  const bool signal = Time::currentTimeMillis() - node->lastActive.load() < 500;
  if (Time::currentTimeMillis() - node->lastAudio.load() > 300)
    input.livePeak = output.livePeak = -100;
  String status = stage == Stage::Listening  ? "listening"
                  : stage == Stage::Applied  ? "verifying"
                  : stage == Stage::Stable   ? "ready"
                  : hold                     ? "paused"
                                             : "waiting";
  if (fileBusy)
    status = "listening";
  // Two on one channel (bridge 5): this one stands by, or another one stands by after this one.
  d->setProperty("standby", standby);
  d->setProperty("followed", followed);
  d->setProperty("name", name);
  d->setProperty("status", standby ? String("standby") : status);
  d->setProperty("holding", hold);
  d->setProperty("signal", signal);
  d->setProperty("bypass", bypassParam->get());
  d->setProperty("polarity", polarityFlip.load());
  d->setProperty("alignMs", double(alignSamples.load()) * 1000 / rate);
  d->setProperty("delegating", delegating);
  d->setProperty("message", String(message));
  d->setProperty("verification", String(verification));
  d->setProperty("character", String(aa::describe(plan.committed ? analysisFeatures : input, context.kind)));
  // Vocal or instrument mixing (bridge 6): what was chosen ("" until the user chooses) and what
  // the track looks like, from its name first and from the audio once enough was heard.
  {
    // What the tabs show. A plan made without a choice (a project saved before 2.4.0, or an
    // instance whose window was never opened) shows the tab of what it treated the track as; the
    // rules keep inferring, exactly as before, until the user chooses.
    aa::MixKind shown = context.kind;
    if (!master && shown == aa::MixKind::Unset && plan.committed) {
      const bool voice = context.role == aa::Role::Vocal || (analysisFeatures.valid && aa::traits(analysisFeatures).vocalLike >= .6f) || plan.settings.liveKind == 1 ||
                         plan.settings.deess > 0 || plan.settings.breathDb > 0 || plan.settings.leadRideDb > 0;
      shown = voice ? aa::MixKind::Vocal : aa::MixKind::Instrument;
    }
    d->setProperty("mixKind", master ? "" : shown == aa::MixKind::Vocal ? "vocal" : shown == aa::MixKind::Instrument ? "instrument" : "");
    d->setProperty("mixKindChosen", !master && context.kind != aa::MixKind::Unset);
    d->setProperty("mixScope", master || context.scope == aa::MixScope::Track ? "track" : context.scope == aa::MixScope::Group ? "group" : "song");
  }
  {
    String suggested, by;
    if (!master) {
      const aa::Part named = aa::partFromName(name.toStdString());
      const aa::Features &heard = plan.committed ? analysisFeatures : learn.valid ? learn : input;
      if (named != aa::Part::Unknown) {
        suggested = named == aa::Part::LeadVocal || named == aa::Part::BackingVocal ? "vocal" : "instrument";
        by = "name";
      } else if (heard.valid) {
        suggested = aa::traits(heard).vocalLike >= .6f ? "vocal" : "instrument";
        by = "sound";
      }
    }
    d->setProperty("suggestedKind", suggested);
    d->setProperty("suggestedBy", by); // "name", "sound" or "": what the suggestion rests on
  }
  d->setProperty("before", features(input));
  d->setProperty("after", features(output));
  d->setProperty("analysis", features(analysisFeatures));
  d->setProperty("progress", stage == Stage::Listening
                                 ? std::min(1.f, float(learn.activeSeconds / aa::limits::fastAnalysisSeconds))
                             : stage == Stage::Applied ? std::min(1.f, float(output.activeSeconds / 8))
                             : fileBusy               ? node->progress.load()
                                                      : (plan.committed ? 1.f : 0.f));
  Array<var> reasons;
  for (auto &r : plan.reasons)
    reasons.add(String(r));
  d->setProperty("reasons", reasons);
  d->setProperty("version", int(plan.version));
  d->setProperty("rules", plan.rules);
  d->setProperty("committed", plan.committed);
  d->setProperty("verified", plan.verified);
  d->setProperty("fromSession", plan.fromSession);
  d->setProperty("confidence", plan.confidence);
  d->setProperty("coverage", plan.coverageSeconds);
  d->setProperty("canUndo", hasPrevious && stage != Stage::Listening && !fileBusy);
  d->setProperty("target", effective.target);
  d->setProperty("ceiling", effective.ceiling);
  d->setProperty("limiterPeakDb", limiterPeakDb.load());
  d->setProperty("limiterNowDb", limiterNowDb.load());
  d->setProperty("compressorDb", compressorDb.load());
  d->setProperty("sidechainDb", keyDb.load());
  d->setProperty("sidechainBus", sidechainActive.load());
  d->setProperty("expanderDb", expanderDb.load());
  d->setProperty("riderDb", riderGainDb.load());
  d->setProperty("glueDb", glueDb.load());
  d->setProperty("deesserDb", deesserDb.load());
  {
    Array<var> dyn, bands, peaks;
    for (auto &x : dynamicGrDb)
      dyn.add(x.load());
    for (auto &x : bandGrDb)
      bands.add(x.load());
    d->setProperty("dynamicGr", dyn);
    d->setProperty("bandGr", bands);
    const bool fresh = Time::currentTimeMillis() - node->lastAudio.load() < 300;
    for (float x : {node->inPeakL.load(), node->inPeakR.load(), node->outPeakL.load(), node->outPeakR.load()})
      peaks.add(fresh ? aa::db(x) : -100.f);
    d->setProperty("peaks", peaks); // input L, input R, output L, output R in dBFS
  }
  d->setProperty("latency", getLatencySamples());
  d->setProperty("codecRisk", master && plan.committed && output.valid && output.truePeak > -1.5f);
  d->setProperty("sampleRate", displayRate.load());
  d->setProperty("blockSize", displayBlock.load());
  d->setProperty("dropped", double(dropped.load()));
  d->setProperty("cpu", cpuLoad.load());
  d->setProperty("uiMode", uiMode);
  d->setProperty("listenMode", listenMode);
  {
    std::lock_guard lock(node->mutex);
    d->setProperty("heardSeconds", node->full.valid ? node->full.activeSeconds : 0.);
  }
  d->setProperty("slot", slot);
  d->setProperty("matchDb", effective.matchDb);
  d->setProperty("referenceBusy", referenceBusy);
  // Controls (host parameters) with their ranges, for the interface.
  {
    Array<var> list;
    for (auto &p : params) {
      auto *o = new DynamicObject();
      o->setProperty("id", p.id);
      o->setProperty("name", p.parameter->getName(64));
      o->setProperty("unit", p.parameter->getLabel());
      const auto &range = p.parameter->getNormalisableRange();
      o->setProperty("lo", range.start);
      o->setProperty("hi", range.end);
      o->setProperty("value", p.parameter->convertFrom0to1(p.parameter->getValue()));
      o->setProperty("default", p.parameter->convertFrom0to1(p.parameter->getDefaultValue()));
      if (auto *choice = dynamic_cast<AudioParameterChoice *>(p.parameter)) {
        Array<var> c;
        for (auto &s : choice->choices)
          c.add(s);
        o->setProperty("choices", c);
      }
      o->setProperty("toggle", dynamic_cast<AudioParameterBool *>(p.parameter) != nullptr);
      list.add(o);
    }
    d->setProperty("controls", list);
  }
  // Fields (Advanced / Expert): automatic value, effective value, held flag.
  {
    Array<var> list;
    const auto &f = aa::fields();
    for (size_t i = 0; i < f.size(); ++i) {
      auto *o = new DynamicObject();
      o->setProperty("id", f[i].id);
      o->setProperty("group", f[i].group);
      o->setProperty("label", f[i].label);
      o->setProperty("unit", f[i].unit);
      o->setProperty("lo", f[i].lo);
      o->setProperty("hi", f[i].hi);
      o->setProperty("flag", f[i].flag);
      o->setProperty("auto", f[i].get(plan.settings));
      o->setProperty("value", f[i].get(effective));
      o->setProperty("held", manual.held(int(i)));
      list.add(o);
    }
    d->setProperty("fields", list);
    Array<var> groups;
    const aa::Settings neutral;
    for (auto *g : aa::groups()) {
      auto *o = new DynamicObject();
      o->setProperty("id", g);
      bool active = false, held = false;
      for (size_t i = 0; i < f.size(); ++i)
        if (std::strcmp(f[i].group, g) == 0) {
          const float value = f[i].get(effective);
          if (std::abs(value - f[i].get(neutral)) > 1.e-4f)
            active = true;
          if (manual.held(int(i)))
            held = true;
        }
      const int gi = groupIndexOf(g);
      const bool off = gi >= 0 && ((offMask >> gi) & 1u), locked = gi >= 0 && ((lockMask >> gi) & 1u);
      o->setProperty("active", active);
      o->setProperty("locked", locked);
      o->setProperty("off", off);
      o->setProperty("manual", held && !off && !locked);
      groups.add(o);
    }
    d->setProperty("groups", groups);
  }
  // Context: role / style / profile / reference.
  {
    auto *o = new DynamicObject();
    o->setProperty("role", aa::roleName(context.role));
    o->setProperty("style", aa::styleName(context.style));
    o->setProperty("profile", aa::profileName(context.profile));
    if (context.profile != aa::Profile::Auto) {
      const auto rule = aa::deliveryRule(context.profile, context.customLufs, context.customCeiling);
      o->setProperty("profileLufs", rule.lufs);
      o->setProperty("profileCeiling", rule.ceiling);
      o->setProperty("profileNote", rule.note);
    }
    auto *r = new DynamicObject();
    r->setProperty("valid", context.reference.valid);
    r->setProperty("name", String(context.reference.name));
    r->setProperty("lufs", context.reference.lufs);
    r->setProperty("lra", context.reference.lra);
    r->setProperty("crest", context.reference.crest);
    r->setProperty("correlation", context.reference.correlation);
    r->setProperty("sideRatio", context.reference.sideRatio);
    Array<var> spec;
    for (float x : context.reference.spectrum)
      spec.add(x);
    r->setProperty("spectrum", spec);
    o->setProperty("reference", var(r));
    d->setProperty("context", var(o));
  }
  // Planned tonal curve: the input spectrum shaped by the effective static EQ (target spectrum).
  {
    Array<var> target;
    const aa::Features &base = plan.committed ? analysisFeatures : input;
    for (int b = 0; b < aa::bands; ++b)
      target.add(base.spectrum[size_t(b)] + (plan.committed ? float(aa::eqResponseDb(effective, aa::bandHz(b), displayRate.load())) : 0.f));
    d->setProperty("targetSpectrum", target);
  }
  {
    Array<var> h;
    for (float x : loudnessHistory)
      h.add(x);
    d->setProperty("history", h);
    Array<var> l;
    for (auto &e : log) {
      auto *o = new DynamicObject();
      o->setProperty("t", double(e.timeMs));
      o->setProperty("kind", e.kind);
      o->setProperty("text", e.text);
      l.add(o);
    }
    d->setProperty("log", l);
    Array<var> order;
    for (auto *g : aa::groups())
      order.add(g);
    d->setProperty("order", order);
  }
  // The session in two figures (bridge 5; the list of tracks of bridge 4 is gone): how many
  // tracks play this song together, counting this one, and whether this one works out the balance.
  {
    auto *o = new DynamicObject();
    o->setProperty("tracks", tracksShown);
    o->setProperty("coordinator", !master && !standby && tracksShown >= 2 && sessionNow.coordinator);
    d->setProperty("session", var(o));
  }
  return d;
}
// The values that move while audio plays. Everything else in the state changes with a pass, a
// command or a host parameter and travels with the full state (see PluginEditor::timerCallback).
var PluginProcessor::liveSnapshot() {
  auto *d = new DynamicObject();
  d->setProperty("partial", true);
  aa::Features input, output, learn;
  double heard = 0;
  {
    std::lock_guard lock(node->mutex);
    input = node->input;
    output = node->output;
    learn = node->learn;
    heard = node->full.valid ? node->full.activeSeconds : 0.;
  }
  const auto now = Time::currentTimeMillis();
  const bool fresh = now - node->lastAudio.load() < 300;
  if (!fresh)
    input.livePeak = output.livePeak = -100;
  const bool fileBusy = node->fileBusy.load();
  d->setProperty("signal", now - node->lastActive.load() < 500);
  d->setProperty("before", features(input));
  d->setProperty("after", features(output));
  d->setProperty("progress", stage == Stage::Listening
                                 ? std::min(1.f, float(learn.activeSeconds / aa::limits::fastAnalysisSeconds))
                             : stage == Stage::Applied ? std::min(1.f, float(output.activeSeconds / 8))
                             : fileBusy               ? node->progress.load()
                                                      : (plan.committed ? 1.f : 0.f));
  d->setProperty("heardSeconds", heard);
  d->setProperty("limiterPeakDb", limiterPeakDb.load());
  d->setProperty("limiterNowDb", limiterNowDb.load());
  d->setProperty("compressorDb", compressorDb.load());
  d->setProperty("sidechainDb", keyDb.load());
  d->setProperty("sidechainBus", sidechainActive.load());
  d->setProperty("expanderDb", expanderDb.load());
  d->setProperty("riderDb", riderGainDb.load());
  d->setProperty("glueDb", glueDb.load());
  d->setProperty("deesserDb", deesserDb.load());
  Array<var> dyn, bands, peaks;
  for (auto &x : dynamicGrDb)
    dyn.add(x.load());
  for (auto &x : bandGrDb)
    bands.add(x.load());
  for (float x : {node->inPeakL.load(), node->inPeakR.load(), node->outPeakL.load(), node->outPeakR.load()})
    peaks.add(fresh ? aa::db(x) : -100.f);
  d->setProperty("dynamicGr", dyn);
  d->setProperty("bandGr", bands);
  d->setProperty("peaks", peaks);
  d->setProperty("codecRisk", master && plan.committed && output.valid && output.truePeak > -1.5f);
  d->setProperty("cpu", cpuLoad.load());
  d->setProperty("dropped", double(dropped.load()));
  return d;
}
void PluginProcessor::updateTrackProperties(const TrackProperties &t) {
  std::lock_guard lock(node->mutex);
  node->name = t.name.value_or(master ? "Stereo mix" : "This track").toStdString();
}
// ----------------------------------------------------------------------------- state (schema 6)
ValueTree PluginProcessor::planToTree(const aa::Plan &p, const Identifier &tag) const {
  ValueTree t(tag);
  const auto &s = p.settings;
  for (auto &f : aa::fields())
    t.setProperty(f.id, f.get(s), nullptr);
  // Automatic-only values (no control, not in the field table): optional properties, schema 6.
  t.setProperty("sustainDb", s.sustainDb, nullptr);
  t.setProperty("liveKind", s.liveKind, nullptr);
  t.setProperty("voiceDuckDb", s.voiceDuckDb, nullptr);
  t.setProperty("kickDuckDb", s.kickDuckDb, nullptr);
  t.setProperty("leadRideDb", s.leadRideDb, nullptr);
  t.setProperty("livePriority", s.livePriority, nullptr);
  t.setProperty("spacePreMs", s.spacePreMs, nullptr);
  t.setProperty("sideHighDb", s.sideHighDb, nullptr);
  t.setProperty("deessHz", s.deessHz, nullptr);
  t.setProperty("sectionDb", s.sectionDb, nullptr);
  t.setProperty("sectionWidth", s.sectionWidth, nullptr);
  t.setProperty("sectionSpace", s.sectionSpace, nullptr);
  t.setProperty("breathDb", s.breathDb, nullptr);
  t.setProperty("hitAware", s.hitAware, nullptr);
  for (int k = 0; k < 2; ++k) {
    t.setProperty("noteHz" + String(k), s.noteHz[size_t(k)], nullptr);
    t.setProperty("noteDb" + String(k), s.noteDb[size_t(k)], nullptr);
  }
  t.setProperty("spaceHighHz", s.spaceHighHz, nullptr);
  t.setProperty("unmaskDb", s.unmaskDb, nullptr);
  t.setProperty("version", int(p.version), nullptr);
  t.setProperty("rules", p.rules, nullptr);
  t.setProperty("coverage", p.coverageSeconds, nullptr);
  t.setProperty("confidence", p.confidence, nullptr);
  t.setProperty("committed", p.committed, nullptr);
  t.setProperty("verified", p.verified, nullptr);
  t.setProperty("fromSession", p.fromSession, nullptr);
  t.setProperty("limited", p.limited, nullptr);
  t.setProperty("reasons", join(p.reasons, "\n"), nullptr);
  return t;
}
aa::Plan PluginProcessor::planFromTree(const ValueTree &t) {
  aa::Plan p;
  if (!t.isValid())
    return p;
  auto &s = p.settings;
  if (t.hasProperty("dynamicHz")) {
    // Schema 4/5 (0.2.0 / 0.3.0): three dynamic bands stored as comma lists.
    aa::Settings n;
    s.dynamicHz = numbers<4>(t["dynamicHz"], n.dynamicHz, 80, 12000);
    s.dynamicQ = numbers<4>(t["dynamicQ"], n.dynamicQ, .5f, 8);
    s.dynamicDepth = numbers<4>(t["dynamicDepth"], n.dynamicDepth, 0, 6);
    s.dynamicThreshold = numbers<4>(t["dynamicThreshold"], n.dynamicThreshold, -36, -1);
  }
  for (auto &f : aa::fields())
    if (t.hasProperty(f.id))
      f.set(s, clampedFloat(t[f.id], f.get(s), f.lo, f.hi));
  if (s.humHz != 0 && s.humHz != 50 && s.humHz != 60)
    s.humHz = 0;
  s.sustainDb = clampedFloat(t["sustainDb"], 0, -aa::limits::maxSustainCutDb, 0);
  s.liveKind = clampedFloat(t["liveKind"], 0, 0, 3);
  s.voiceDuckDb = clampedFloat(t["voiceDuckDb"], 0, 0, 6);
  s.kickDuckDb = clampedFloat(t["kickDuckDb"], 0, 0, 6);
  s.leadRideDb = clampedFloat(t["leadRideDb"], 0, 0, 6);
  s.livePriority = clampedFloat(t["livePriority"], 0, 0, 4);
  s.spacePreMs = clampedFloat(t["spacePreMs"], 12, 0, 120);
  s.sideHighDb = clampedFloat(t["sideHighDb"], 0, -3, 3);
  s.deessHz = clampedFloat(t["deessHz"], 7000, 4000, 11000);
  s.sectionDb = clampedFloat(t["sectionDb"], 0, 0, 2);
  s.sectionWidth = clampedFloat(t["sectionWidth"], 0, 0, .2f);
  s.sectionSpace = clampedFloat(t["sectionSpace"], 0, 0, .5f);
  s.breathDb = clampedFloat(t["breathDb"], 0, 0, aa::limits::maxBreathDb);
  s.hitAware = clampedFloat(t["hitAware"], 0, 0, 1);
  for (int k = 0; k < 2; ++k) {
    s.noteHz[size_t(k)] = clampedFloat(t["noteHz" + String(k)], k ? 120.f : 80.f, 30, 300);
    s.noteDb[size_t(k)] = clampedFloat(t["noteDb" + String(k)], 0, -aa::limits::maxNoteCutDb, 0);
  }
  s.spaceHighHz = clampedFloat(t["spaceHighHz"], 9000, 2000, 20000);
  s.unmaskDb = clampedFloat(t["unmaskDb"], 0, 0, aa::limits::maxUnmaskDb);
  p.version = uint32_t(std::max(0, int(t.getProperty("version", 0))));
  p.rules = int(t.getProperty("rules", aa::rulesVersion));
  p.coverageSeconds = clampedFloat(t["coverage"], 0, 0, 1.e6f);
  p.confidence = clampedFloat(t["confidence"], 0, 0, 1);
  p.committed = bool(t.getProperty("committed", false));
  p.verified = bool(t.getProperty("verified", false));
  p.fromSession = bool(t.getProperty("fromSession", false));
  p.limited = bool(t.getProperty("limited", false));
  p.reasons = split(t["reasons"].toString());
  return p;
}
// Projects saved by 0.1.0 (schemas 1-3) stored their processing as host parameters.
aa::Plan PluginProcessor::legacyPlan(const ValueTree &state, int schema) {
  aa::Plan p;
  auto &s = p.settings;
  auto value = [&](const char *id, float fallback, float lo, float hi) {
    auto child = state.getChildWithProperty("id", id);
    return child.isValid() ? clampedFloat(child["value"], fallback, lo, hi) : fallback;
  };
  s.gainDb = value("gain_db", 0, aa::limits::minGainDb, 24);
  s.hpf = value("hpf_hz", 20, 20, 250);
  s.lowDb = value("low_db", 0, -6, 6);
  s.midDb = value("mid_db", 0, -6, 6);
  s.midHz = value("mid_hz", 350, 100, 8000);
  s.highDb = value("high_db", 0, -6, 6);
  s.threshold = value("threshold_db", 0, -48, 0);
  s.ratio = value("ratio", 1, 1, 6);
  s.attack = value("attack_ms", 20, 1, 80);
  s.release = value("release_ms", 160, 40, 600);
  s.width = value("width", 1, 0, 1.5f);
  s.deess = value("deess", 0, 0, 1);
  s.space = value("space", 0, 0, 1);
  s.rider = value("rider", 0, 0, 1);
  s.peakReserve = value("peak_reserve", 0, 0, 3);
  s.ceiling = value("ceiling_db", -1, -3, 0);
  s.target = value("target_lufs", -14, -30, -5);
  for (size_t i = 0; i < 3; ++i) {
    const std::string prefix = "dyn" + std::to_string(i + 1) + "_";
    s.dynamicHz[i] = value((prefix + "hz").c_str(), s.dynamicHz[i], 80, 12000);
    s.dynamicQ[i] = value((prefix + "q").c_str(), s.dynamicQ[i], .5f, 8);
    s.dynamicDepth[i] = value((prefix + "depth").c_str(), 0, 0, 4);
    s.dynamicThreshold[i] = value((prefix + "threshold").c_str(), -12, -36, -1);
  }
  s.eqOn = value("eq_on", 1, 0, 1) > .5f;
  s.compOn = value("comp_on", 1, 0, 1) > .5f;
  s.spaceOn = value("space_on", 1, 0, 1) > .5f;
  s.widthOn = value("width_on", 1, 0, 1) > .5f;
  const aa::Settings neutral;
  p.committed = std::abs(s.gainDb - neutral.gainDb) > .01f || s.hpf != neutral.hpf || s.midDb != 0 ||
                s.lowDb != 0 || s.highDb != 0 || s.ratio > 1.01f || s.deess > 0 || s.space > 0 ||
                s.rider > 0 || s.width != 1 || s.dynamicDepth[0] > 0 || s.dynamicDepth[1] > 0 ||
                s.dynamicDepth[2] > 0;
  p.version = 1;
  p.rules = 3;
  if (p.committed)
    p.reasons.push_back("Restored processing settings from a project saved by version 0.1.0 (state schema " +
                        std::to_string(schema) + "). Press Auto to analyse again with rules " +
                        std::to_string(aa::rulesVersion) + ".");
  return p;
}
ValueTree PluginProcessor::controlsToTree(const aa::Controls &c, const Identifier &tag) const {
  ValueTree t(tag);
  t.setProperty("intensity", c.intensity, nullptr);
  t.setProperty("inputDb", c.inputDb, nullptr);
  t.setProperty("outputDb", c.outputDb, nullptr);
  t.setProperty("width", c.width, nullptr);
  t.setProperty("air", c.air, nullptr);
  t.setProperty("focus", c.focus, nullptr);
  t.setProperty("punch", c.punch, nullptr);
  t.setProperty("warmth", c.warmth, nullptr);
  t.setProperty("reverb", c.reverb, nullptr);
  t.setProperty("delay", c.delay, nullptr);
  t.setProperty("deEss", c.deess, nullptr);
  t.setProperty("role", c.role, nullptr);
  t.setProperty("style", c.style, nullptr);
  t.setProperty("profile", c.profile, nullptr);
  t.setProperty("targetLufs", c.targetLufs, nullptr);
  t.setProperty("ceilingDb", c.ceilingDb, nullptr);
  t.setProperty("loud", c.loud, nullptr);
  t.setProperty("low", c.low, nullptr);
  t.setProperty("mid", c.mid, nullptr);
  t.setProperty("high", c.high, nullptr);
  t.setProperty("midHz", c.midHz, nullptr);
  t.setProperty("presence", c.presence, nullptr);
  t.setProperty("body", c.body, nullptr);
  t.setProperty("calm", c.calm, nullptr);
  t.setProperty("dynamics", c.dynamics, nullptr);
  t.setProperty("lowComp", c.lowComp, nullptr);
  t.setProperty("midComp", c.midComp, nullptr);
  t.setProperty("highComp", c.highComp, nullptr);
  t.setProperty("thick", c.thick, nullptr);
  t.setProperty("monoBass", c.monoBass, nullptr);
  t.setProperty("dither", c.dither, nullptr);
  t.setProperty("truePeak", c.truePeak, nullptr);
  t.setProperty("dcFilter", c.dcFilter, nullptr);
  t.setProperty("unity", c.unity, nullptr);
  t.setProperty("softClipOn", c.softClipOn, nullptr);
  t.setProperty("limiter", c.limiter, nullptr);
  return t;
}
aa::Controls PluginProcessor::controlsFromTree(const ValueTree &t) {
  aa::Controls c;
  if (!t.isValid())
    return c;
  c.intensity = clampedFloat(t["intensity"], 1, 0, 2);
  c.inputDb = clampedFloat(t["inputDb"], 0, -12, 12);
  c.outputDb = clampedFloat(t["outputDb"], 0, -12, 12);
  c.width = clampedFloat(t["width"], 0, -1, 1);
  c.air = clampedFloat(t["air"], 0, -1, 1);
  c.focus = clampedFloat(t["focus"], 0, -1, 1);
  c.punch = clampedFloat(t["punch"], 0, -1, 1);
  c.warmth = clampedFloat(t["warmth"], 0, -1, 1);
  c.reverb = clampedFloat(t["reverb"], 0, -1, 1);
  c.delay = clampedFloat(t["delay"], 0, -1, 1);
  c.deess = clampedFloat(t["deEss"], 0, -1, 1);
  c.role = std::clamp(int(t.getProperty("role", 0)), 0, aa::roleCount - 1);
  c.style = std::clamp(int(t.getProperty("style", 0)), 0, aa::styleCount - 1);
  c.profile = std::clamp(int(t.getProperty("profile", 0)), 0, aa::profileCount - 1);
  c.targetLufs = clampedFloat(t["targetLufs"], -14, -30, -5);
  c.ceilingDb = clampedFloat(t["ceilingDb"], aa::limits::masterCeilingDbTP, -3, 0);
  c.loud = clampedFloat(t["loud"], 0, -6, 6);
  c.low = clampedFloat(t["low"], 0, -6, 6);
  c.mid = clampedFloat(t["mid"], 0, -6, 6);
  c.high = clampedFloat(t["high"], 0, -8, 8);
  c.midHz = clampedFloat(t["midHz"], 800, 100, 8000);
  c.presence = clampedFloat(t["presence"], 0, -1, 1);
  c.body = clampedFloat(t["body"], 0, -1, 1);
  c.calm = clampedFloat(t["calm"], 0, 0, 1);
  c.dynamics = clampedFloat(t["dynamics"], 0, -1, 1);
  c.lowComp = clampedFloat(t["lowComp"], 1, 0, 2);
  c.midComp = clampedFloat(t["midComp"], 1, 0, 2);
  c.highComp = clampedFloat(t["highComp"], 1, 0, 2);
  c.thick = clampedFloat(t["thick"], 0, 0, 1);
  c.monoBass = std::clamp(int(t.getProperty("monoBass", 0)), 0, 2);
  c.dither = std::clamp(int(t.getProperty("dither", 0)), 0, 2);
  c.truePeak = bool(t.getProperty("truePeak", true));
  c.dcFilter = bool(t.getProperty("dcFilter", false));
  c.unity = bool(t.getProperty("unity", false));
  c.softClipOn = bool(t.getProperty("softClipOn", false));
  c.limiter = bool(t.getProperty("limiter", true));
  return c;
}
void PluginProcessor::getStateInformation(MemoryBlock &dest) {
  ValueTree state("AutoAudio");
  state.setProperty("schema", aa::stateSchema, nullptr);
  state.setProperty("product", aa::productVersion, nullptr);
  state.setProperty("bypass", bypassParam->get(), nullptr);
  state.setProperty("hold", hold, nullptr);
  state.setProperty("polarity", polarityFlip.load(), nullptr);
  state.setProperty("alignMs", double(alignSamples.load()) * 1000 / rate, nullptr);
  state.setProperty("analysisVersion", int(analysisVersion), nullptr);
  state.setProperty("uiMode", uiMode, nullptr);
  state.setProperty("listenMode", listenMode, nullptr);
  if (!master && context.kind != aa::MixKind::Unset)
    state.setProperty("mixKind", context.kind == aa::MixKind::Vocal ? "vocal" : "instrument", nullptr);
  if (!master && context.scope != aa::MixScope::Track)
    state.setProperty("mixScope", context.scope == aa::MixScope::Group ? "group" : "song", nullptr);
  state.setProperty("slot", slot, nullptr);
  {
    std::lock_guard lock(node->mutex);
    state.setProperty("trackName", String(node->name), nullptr);
  }
  state.addChild(planToTree(plan, "plan"), -1, nullptr);
  state.addChild(planToTree(analysisPlan, "analysis"), -1, nullptr);
  if (sessionSettingsValid && sessionBase == analysisVersion && plan.fromSession) {
    // What the session last asked of this track (optional, schema 6): after a reload the same
    // answer is recognised and the track is not balanced, measured and verified all over again.
    aa::Plan asked;
    asked.settings = sessionSettings;
    state.addChild(planToTree(asked, "asked"), -1, nullptr);
  }
  if (hasPrevious)
    state.addChild(planToTree(previous, "previous"), -1, nullptr);
  state.addChild(controlsToTree(controls, "controls"), -1, nullptr);
  for (int i = 0; i < 3; ++i)
    state.addChild(controlsToTree(i == slot ? controls : slots[size_t(i)], Identifier("slot" + String(i))), -1, nullptr);
  {
    ValueTree m("manual");
    for (size_t i = 0; i < aa::fields().size(); ++i)
      if (manual.held(int(i)))
        m.setProperty(aa::fields()[i].id, aa::fields()[i].get(manual.values), nullptr);
    state.addChild(m, -1, nullptr);
  }
  state.setProperty("lockGroups", maskToIds(lockMask), nullptr);
  state.setProperty("offGroups", maskToIds(offMask), nullptr);
  if (context.reference.valid) {
    ValueTree r("reference");
    r.setProperty("name", String(context.reference.name), nullptr);
    r.setProperty("lufs", context.reference.lufs, nullptr);
    r.setProperty("lra", context.reference.lra, nullptr);
    r.setProperty("crest", context.reference.crest, nullptr);
    r.setProperty("correlation", context.reference.correlation, nullptr);
    r.setProperty("sideRatio", context.reference.sideRatio, nullptr);
    r.setProperty("spectrum", numbersString(context.reference.spectrum), nullptr);
    state.addChild(r, -1, nullptr);
  }
  {
    // Analysis features needed to re-decide after reload (role / style changes without new audio).
    ValueTree a("features");
    const auto &f = analysisFeatures;
    a.setProperty("valid", f.valid, nullptr);
    a.setProperty("seconds", f.seconds, nullptr);
    a.setProperty("activeSeconds", f.activeSeconds, nullptr);
    a.setProperty("lufs", f.lufs, nullptr);
    a.setProperty("peak", f.peak, nullptr);
    a.setProperty("truePeak", f.truePeak, nullptr);
    a.setProperty("rms", f.rms, nullptr);
    a.setProperty("crest", f.crest, nullptr);
    a.setProperty("correlation", f.correlation, nullptr);
    a.setProperty("lowCorrelation", f.lowCorrelation, nullptr);
    a.setProperty("sideRatio", f.sideRatio, nullptr);
    a.setProperty("centroid", f.centroid, nullptr);
    a.setProperty("flatness", f.flatness, nullptr);
    a.setProperty("levelSpread", f.levelSpread, nullptr);
    a.setProperty("activity", f.activity, nullptr);
    a.setProperty("transientDensity", f.transientDensity, nullptr);
    a.setProperty("noiseFloor", f.noiseFloor, nullptr);
    a.setProperty("tempo", f.tempo, nullptr);
    a.setProperty("tempoStrength", f.tempoStrength, nullptr);
    a.setProperty("dcDb", f.dcDb, nullptr);
    a.setProperty("lra", f.lra, nullptr);
    a.setProperty("decayDb", f.decayDb, nullptr);
    a.setProperty("balanceDb", f.balanceDb, nullptr);
    a.setProperty("tailMs", f.tailMs, nullptr);
    a.setProperty("plosiveRate", f.plosiveRate, nullptr);
    a.setProperty("clickRate", f.clickRate, nullptr);
    a.setProperty("clipRuns", double(f.clipRuns), nullptr);
    a.setProperty("clipLevel", f.clipLevel, nullptr);
    a.setProperty("humHz", f.humHz, nullptr);
    a.setProperty("humDb", f.humDb, nullptr);
    a.setProperty("spectrum", numbersString(f.spectrum), nullptr);
    a.setProperty("resonanceHz", numbersString(f.resonanceHz), nullptr);
    a.setProperty("resonanceDb", numbersString(f.resonanceDb), nullptr);
    state.addChild(a, -1, nullptr);
  }
  if (auto xml = state.createXml())
    copyXmlToBinary(*xml, dest);
}
void PluginProcessor::setStateInformation(const void *data, int size) {
  if (size <= 0 || size > 4194304)
    return;
  auto xml = getXmlFromBinary(data, size);
  if (!xml || !xml->hasTagName("AutoAudio"))
    return;
  auto state = ValueTree::fromXml(*xml);
  const int schema = int(state.getProperty("schema", 1));
  if (schema < 1 || schema > aa::stateSchema)
    return;
  if (stage == Stage::Listening)
    stopListening("", false);
  node->fileCancel = true;
  bool bypass = false;
  manual = aa::Manual{};
  context.reference = aa::Reference{};
  analysisFeatures = aa::Features{};
  aa::Controls restored;
  slots = {};
  slot = 0;
  if (schema <= 3) {
    // 0.1.0 parameter lists. Schema 4/5 already store plans; missing revision-6 fields fall back
    // to their neutral defaults in planFromTree.
    plan = analysisPlan = legacyPlan(state, schema);
    hasPrevious = false;
    hold = false;
    auto child = state.getChildWithProperty("id", "bypass");
    bypass = child.isValid() && float(child["value"]) > .5f;
  } else {
    plan = planFromTree(state.getChildWithName("plan"));
    auto analysis = state.getChildWithName("analysis");
    analysisPlan = analysis.isValid() ? planFromTree(analysis) : plan;
    auto prev = state.getChildWithName("previous");
    hasPrevious = prev.isValid();
    if (hasPrevious)
      previous = planFromTree(prev);
    hold = bool(state.getProperty("hold", false));
    polarityFlip.store(bool(state.getProperty("polarity", false)));
    alignSamples.store(int(std::lround(std::clamp(double(state.getProperty("alignMs", 0.)), 0., double(aa::limits::maxAlignMs)) * rate / 1000)));
    bypass = bool(state.getProperty("bypass", false));
    analysisVersion = uint32_t(std::max(0, int(state.getProperty("analysisVersion", 0))));
    if (schema >= 6) {
      uiMode = state.getProperty("uiMode", "simple").toString();
      listenMode = state.getProperty("listenMode", "whole").toString();
      {
        const auto kind = state.getProperty("mixKind", "").toString();
        context.kind = master ? aa::MixKind::Unset : kind == "vocal" ? aa::MixKind::Vocal : kind == "instrument" ? aa::MixKind::Instrument : aa::MixKind::Unset;
        // A state written before 3.0.0 names no scope: one track, as it was.
        const auto scope = state.getProperty("mixScope", "").toString();
        context.scope = master ? aa::MixScope::Track : scope == "group" ? aa::MixScope::Group : scope == "song" ? aa::MixScope::Song : aa::MixScope::Track;
        setScope();
      }
      slot = std::clamp(int(state.getProperty("slot", 0)), 0, 2);
      restored = controlsFromTree(state.getChildWithName("controls"));
      for (int i = 0; i < 3; ++i)
        slots[size_t(i)] = controlsFromTree(state.getChildWithName(Identifier("slot" + String(i))));
      auto m = state.getChildWithName("manual");
      if (m.isValid())
        for (size_t i = 0; i < aa::fields().size(); ++i)
          if (m.hasProperty(aa::fields()[i].id)) {
            const auto &f = aa::fields()[i];
            f.set(manual.values, clampedFloat(m[f.id], f.get(manual.values), f.lo, f.hi));
            manual.hold(int(i), true);
          }
      if (state.hasProperty("lockGroups") || state.hasProperty("offGroups")) {
        lockMask = idsToMask(state.getProperty("lockGroups", "").toString());
        offMask = idsToMask(state.getProperty("offGroups", "").toString());
      } else { // states before 0.6.0: a fully held module at its bypassed values was a bypass, otherwise a lock
        int gi = 0;
        for (auto *g : aa::groups()) {
          bool held = false, allBypassed = true;
          for (size_t i = 0; i < aa::fields().size(); ++i)
            if (std::strcmp(aa::fields()[i].group, g) == 0 && manual.held(int(i))) {
              held = true;
              if (std::abs(aa::fields()[i].get(manual.values) - aa::bypassedValue(aa::fields()[i])) > 1.e-4f)
                allBypassed = false;
            }
          if (held && allBypassed)
            offMask |= 1u << gi;
          else if (held && aa::groupLocked(manual, g))
            lockMask |= 1u << gi;
          ++gi;
        }
      }
      auto r = state.getChildWithName("reference");
      if (r.isValid()) {
        context.reference.valid = true;
        context.reference.name = r["name"].toString().toStdString();
        context.reference.lufs = clampedFloat(r["lufs"], -100, -100, 10);
        context.reference.lra = clampedFloat(r["lra"], 0, 0, 60);
        context.reference.crest = clampedFloat(r["crest"], 0, 0, 60);
        context.reference.correlation = clampedFloat(r["correlation"], 1, -1, 1);
        context.reference.sideRatio = clampedFloat(r["sideRatio"], 0, 0, 10);
        context.reference.spectrum = numbers<aa::bands>(r["spectrum"], context.reference.spectrum, -100, 20);
      }
      auto a = state.getChildWithName("features");
      if (a.isValid() && bool(a.getProperty("valid", false))) {
        auto &f = analysisFeatures;
        f.valid = true;
        f.seconds = double(a.getProperty("seconds", 0.));
        f.activeSeconds = double(a.getProperty("activeSeconds", 0.));
        f.lufs = clampedFloat(a["lufs"], -100, -100, 10);
        f.peak = clampedFloat(a["peak"], -100, -100, 10);
        f.truePeak = clampedFloat(a["truePeak"], -100, -100, 10);
        f.rms = clampedFloat(a["rms"], -100, -100, 10);
        f.crest = clampedFloat(a["crest"], 0, 0, 60);
        f.correlation = clampedFloat(a["correlation"], 1, -1, 1);
        f.lowCorrelation = clampedFloat(a["lowCorrelation"], 1, -1, 1);
        f.sideRatio = clampedFloat(a["sideRatio"], 0, 0, 10);
        f.centroid = clampedFloat(a["centroid"], 0, 0, 20000);
        f.flatness = clampedFloat(a["flatness"], 0, 0, 1);
        f.levelSpread = clampedFloat(a["levelSpread"], 0, 0, 100);
        f.activity = clampedFloat(a["activity"], 0, 0, 1);
        f.transientDensity = clampedFloat(a["transientDensity"], 0, 0, 100);
        f.noiseFloor = clampedFloat(a["noiseFloor"], -100, -100, 10);
        f.tempo = clampedFloat(a["tempo"], 0, 0, 300);
        f.tempoStrength = clampedFloat(a["tempoStrength"], 0, 0, 1);
        f.dcDb = clampedFloat(a["dcDb"], -100, -100, 10);
        f.lra = clampedFloat(a["lra"], 0, 0, 60);
        f.decayDb = clampedFloat(a["decayDb"], 0, 0, 100);
        f.balanceDb = clampedFloat(a["balanceDb"], 0, -60, 60);
        f.tailMs = clampedFloat(a["tailMs"], 0, 0, 2000);
        f.plosiveRate = clampedFloat(a["plosiveRate"], 0, 0, 100);
        f.clickRate = clampedFloat(a["clickRate"], 0, 0, 10000);
        f.clipRuns = uint64_t(std::max(0., double(a.getProperty("clipRuns", 0.))));
        f.clipLevel = clampedFloat(a["clipLevel"], 0, 0, 1);
        f.humHz = clampedFloat(a["humHz"], 0, 0, 60);
        f.humDb = clampedFloat(a["humDb"], 0, 0, 100);
        f.spectrum = numbers<aa::bands>(a["spectrum"], f.spectrum, -100, 20);
        f.resonanceHz = numbers<3>(a["resonanceHz"], f.resonanceHz, 20, 20000);
        f.resonanceDb = numbers<3>(a["resonanceDb"], f.resonanceDb, 0, 100);
      }
    }
  }
  bypassParam->setValueNotifyingHost(bypass ? 1.f : 0.f);
  writeControls(restored);
  controls = restored;
  context.role = aa::Role(restored.role);
  context.style = aa::Style(restored.style);
  context.profile = aa::Profile(restored.profile);
  context.customLufs = restored.targetLufs;
  context.customCeiling = restored.ceilingDb;
  {
    const auto asked = state.getChildWithName("asked");
    sessionSettingsValid = asked.isValid() && plan.fromSession;
    if (sessionSettingsValid) {
      sessionSettings = planFromTree(asked).settings;
      sessionBase = analysisVersion;
    }
  }
  registered = false;
  ownPending = false;
  stateDirty = true;
  publishEffective();
  node->resetMeters = true;
  resetLimiterStats = true;
  refinedSeconds = 1.e9; // a restored plan is refined only after an explicit new pass
  stage = plan.committed ? Stage::Stable : Stage::Idle;
  verification.clear();
  message = plan.committed ? "Restored the committed settings from the project." : "";
  std::lock_guard lock(node->mutex);
  node->name = state.getProperty("trackName", String(master ? "Stereo mix" : "This track")).toString().toStdString();
  node->filePlan.reset();
}
// Diagnostics: when the environment variable AUTOAUDIO_UI_LOG names a file, interface lifecycle
// events are appended to it (message thread only; never on the audio thread).
void PluginProcessor::uiLog(const String &line) {
  const auto path = SystemStats::getEnvironmentVariable("AUTOAUDIO_UI_LOG", {});
  if (path.isEmpty())
    return;
  File(path).appendText(Time::getCurrentTime().toString(true, true, true, true) + " " +
                        (master ? "[master] " : "[mixer] ") + line + "\n");
}
AudioProcessorEditor *PluginProcessor::createEditor() { return new PluginEditor(*this); }
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }
// ----------------------------------------------------------------------------- file jobs
void PluginProcessor::startFileJob(const File &file, bool verify) {
  if (!master || rendererOnly || stage == Stage::Listening || isNonRealtime())
    return;
  {
    std::lock_guard lock(node->mutex);
    if (node->fileBusy)
      return;
    node->fileOptions = {hostTempo.load(), context};
    node->verifyFile = verify;
    node->fileRequest = file.getFullPathName();
    node->fileReport = var();
    node->filePlan.reset();
    node->progress = 0;
    node->fileCancel = false;
    node->fileBusy = true;
  }
  message = verify ? "Measuring the complete export." : "Testing mastering settings on the complete file.";
  if (!worker.isThreadRunning())
    worker.startThread();
  worker.notify();
}
// ----------------------------------------------------------------------------- worker
void AnalyzerWorker::run() {
  try {
    auto meters = std::make_unique<std::array<aa::Analysis, 3>>();
    auto &in = (*meters)[0];
    auto &out = (*meters)[1];
    auto &analysis = (*meters)[2];
    // The cut that lossy encoders make is only measured where it is used: on a master.
    const bool encoderCut = PluginProcessor::master;
    in.reset(owner.rate, owner.channels, encoderCut);
    out.reset(owner.rate, owner.channels, encoderCut);
    analysis.reset(owner.rate, owner.channels, encoderCut);
    uint32_t epoch = 0;
    std::array<float, 1024> ib{}, ob{}, lb{};
    auto n = owner.node;
    // The measurements are turned into figures ten times a second of audio (so a feed that runs
    // faster than real time is followed) and at the latest 100 ms after the last audio came in;
    // not once for every 512 samples as before 2.3.0.
    const size_t everySamples = size_t(std::max(1., owner.rate * .1));
    const int64 everyMs = 100;
    size_t metersNew = 0, learnNew = 0;
    int64 metersAt = 0, learnAt = 0;
    bool metersCleared = true;
    float heldInL = 0, heldInR = 0, heldOutL = 0, heldOutR = 0; // peaks of one run of batches
    while (!threadShouldExit()) {
      if (n->resetMeters.exchange(false)) {
        in.reset(owner.rate, owner.channels, encoderCut);
        out.reset(owner.rate, owner.channels, encoderCut);
        metersNew = 0;
        metersCleared = true;
      }
      auto request = n->requested.load();
      if (request != epoch) {
        epoch = request;
        analysis.reset(owner.rate, owner.channels, encoderCut);
        learnNew = 0;
        n->finished.store(epoch - 1);
      }
      size_t count = 0, learnCount = 0;
      AudioFrame f;
      const bool learning = n->learning.load();
      const bool metering = n->metersWanted.load();
      float blockPeak = 0, inL = 0, inR = 0, outL = 0, outR = 0;
      while (count < 512 && owner.fifo.pop(f)) {
        inL = std::max(inL, std::abs(f.inL));
        inR = std::max(inR, std::abs(f.inR));
        outL = std::max(outL, std::abs(f.outL));
        outR = std::max(outR, std::abs(f.outR));
        ib[count * owner.channels] = f.inL;
        ob[count * owner.channels] = f.outL;
        if (owner.channels > 1) {
          ib[count * 2 + 1] = f.inR;
          ob[count * 2 + 1] = f.outR;
        }
        blockPeak = std::max({blockPeak, std::abs(f.inL), std::abs(f.inR)});
        if (f.epoch == epoch) {
          lb[learnCount * owner.channels] = f.inL;
          if (owner.channels > 1)
            lb[learnCount * 2 + 1] = f.inR;
          learnCount++;
        }
        count++;
      }
      const auto now = Time::currentTimeMillis();
      if (count) {
        if (metering) {
          in.add(ib.data(), count);
          out.add(ob.data(), count);
          metersNew += count;
        }
        heldInL = std::max(heldInL, inL);
        heldInR = std::max(heldInR, owner.channels > 1 ? inR : inL);
        heldOutL = std::max(heldOutL, outL);
        heldOutR = std::max(heldOutR, owner.channels > 1 ? outR : outL);
        n->inPeakL.store(heldInL);
        n->inPeakR.store(heldInR);
        n->outPeakL.store(heldOutL);
        n->outPeakR.store(heldOutR);
        n->lastAudio.store(now);
        if (blockPeak > 1.e-3f)
          n->lastActive.store(now);
      }
      if (count < 512)
        heldInL = heldInR = heldOutL = heldOutR = 0;
      if (learnCount) {
        analysis.add(lb.data(), learnCount);
        learnNew += learnCount;
      }
      if (learnNew && (learnNew >= everySamples || now - learnAt >= everyMs)) {
        learnNew = 0;
        learnAt = now;
        auto lf = analysis.get();
        if (learning) {
          n->progress = float(std::min(1., lf.activeSeconds / aa::limits::fastAnalysisSeconds));
          {
            std::lock_guard lock(n->mutex);
            n->learn = lf;
            n->full = lf;
          }
          if (lf.activeSeconds >= aa::limits::fastAnalysisSeconds) {
            n->finished = epoch;
            n->learning = false;
          }
        } else {
          std::lock_guard lock(n->mutex);
          n->full = lf;
        }
      }
      const bool metersDue = metersCleared || (metersNew && (metersNew >= everySamples || now - metersAt >= everyMs));
      aa::Features inNow, outNow;
      if (metersDue) {
        inNow = in.get();
        outNow = out.get();
        metersNew = 0;
        metersAt = now;
        metersCleared = false;
      }
      String fileRequest, referenceRequest;
      aa::FileOptions fileOptions;
      bool verify = false;
      {
        std::lock_guard lock(n->mutex);
        if (metersDue && !n->resetMeters.load()) { // a pass committed meanwhile starts from empty meters
          n->input = inNow;
          n->output = outNow;
        }
        fileRequest = std::exchange(n->fileRequest, String{});
        referenceRequest = std::exchange(n->referenceRequest, String{});
        fileOptions = n->fileOptions;
        verify = n->verifyFile;
      }
      if (referenceRequest.isNotEmpty()) {
        String error;
        auto ref = aa::measureFile(File(referenceRequest), [&] { return threadShouldExit(); }, error);
        std::lock_guard lock(n->mutex);
        if (ref.valid)
          n->referenceResult = ref;
        else
          n->referenceError = error.toStdString();
        n->referenceBusy = false;
      }
      if (fileRequest.isNotEmpty()) {
        auto result = aa::masterFile(
            File(fileRequest), fileOptions, verify,
            [&] { return threadShouldExit() || n->fileCancel.load(); },
            [&](float p) { n->progress = p; });
        {
          std::lock_guard lock(n->mutex);
          if (result.canceled || n->fileCancel || threadShouldExit() || !result.ok) {
            n->progress = 0;
            n->fileMessage = result.error.isNotEmpty() ? result.error.toStdString() : "File analysis cancelled.";
          } else {
            auto *report = new DynamicObject();
            report->setProperty("kind", verify ? "verification" : "prediction");
            report->setProperty("name", File(fileRequest).getFileName());
            report->setProperty("input", features(result.input));
            report->setProperty("output", features(result.output));
            report->setProperty("trials", result.trials);
            report->setProperty("limiterPeakDb", result.limiterPeakDb);
            report->setProperty("target", result.plan.settings.target);
            report->setProperty("ceiling", result.plan.settings.ceiling);
            report->setProperty("peakOk", result.output.truePeak <= result.plan.settings.ceiling + .1f);
            n->fileReport = report;
            n->progress = 1;
            if (verify)
              n->fileMessage = "Complete export measured.";
            else {
              n->learn = result.input;
              n->filePlan = result.plan;
              n->fileMessage = "Complete-file settings applied.";
            }
          }
          n->fileBusy = false;
        }
        AudioFrame stale;
        for (size_t i = 0; i < 131072 && owner.fifo.pop(stale); ++i) {
        }
        n->resetMeters = true;
      }
      if (count < 512)
        wait(20);
    }
  } catch (const std::exception &) {
    std::lock_guard lock(owner.node->mutex);
    owner.node->fileBusy = false;
    owner.node->referenceBusy = false;
    owner.node->learning = false;
    owner.node->fileMessage = "Analysis stopped. Audio processing continues; reopen the session to retry.";
  }
}
