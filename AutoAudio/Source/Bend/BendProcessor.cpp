#include "BendProcessor.h"
#include "BendEditor.h"
using namespace juce;
namespace {
float number(const var &v, float fallback, float lo, float hi) {
  if (v.isVoid() || v.isString())
    return fallback;
  const float x = float(double(v));
  return std::isfinite(x) ? std::clamp(x, lo, hi) : fallback;
}
void readPoints(const var &list, std::vector<bend::Point> &out, double length, float lo, float hi) {
  out.clear();
  if (auto *a = list.getArray())
    for (auto &p : *a) {
      if (out.size() >= 256)
        break;
      bend::Point q;
      q.t = std::clamp(double(number(p["t"], 0, 0, 1.e6f)), 0., length);
      q.v = number(p["v"], 0, lo, hi);
      q.bow = number(p["b"], 0, -1, 1);
      q.smooth = bool(p["sm"]);
      // Bezier handles: "i" and "o" are [beats, value] away from the point.
      if (auto *h = p["i"].getArray(); h && h->size() == 2) {
        q.hasIn = true;
        q.inT = number((*h)[0], 0, -4096, 0);
        q.inV = number((*h)[1], 0, -192, 192);
      }
      if (auto *h = p["o"].getArray(); h && h->size() == 2) {
        q.hasOut = true;
        q.outT = number((*h)[0], 0, 0, 4096);
        q.outV = number((*h)[1], 0, -192, 192);
      }
      out.push_back(q);
    }
}
// What the first player sends: the clip as MIDI for the host. (`base`: where in the block the
// stretch that is being played begins, when a block is played in two stretches.)
struct HostSink {
  MidiBuffer &buffer;
  int base = 0;
  void midi(int sample, uint8_t status, uint8_t a, uint8_t b) {
    if ((status & 0xF0) == 0xD0)
      buffer.addEvent(MidiMessage(int(status), int(a)), base + sample);
    else
      buffer.addEvent(MidiMessage(int(status), int(a), int(b)), base + sample);
  }
  void voice(int, bool, int, float) {}
  void pitch(int, float) {}
};
// What the second player sends: the clip, one channel per note, for the instrument rack.
struct RackSink {
  InstrumentRack &rack;
  const bend::Clip &clip;
  int base = 0;
  void midi(int sample, uint8_t status, uint8_t a, uint8_t b) { rack.midi(base + sample, status, a, b); }
  void source(int slot, int index) { rack.source(slot, clip.notes[size_t(index)].route); }
  void voice(int, bool, int, float) {}
  void pitch(int, float) {}
};
BendProcessor::Pick pickOf(const var &v) {
  BendProcessor::Pick pick;
  pick.part = v["part"].isVoid() ? 0 : std::clamp(int(v["part"]), 0, 9999);
  if (auto *ids = v["ids"].getArray())
    for (auto &id : *ids)
      if (pick.ids.size() < 8192)
        pick.ids.push_back(int(id));
  return pick;
}
} // namespace
File &BendProcessor::libraryFile() {
  static File file = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Auto Audio").getChildFile("Auto Compose").getChildFile("progressions.json");
  return file;
}
String BendProcessor::readLibrary() {
  const File &file = libraryFile();
  return file.existsAsFile() && file.getSize() <= 512 * 1024 ? file.loadFileAsString() : String();
}
File &BendProcessor::settingsFile() {
  static File file = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Auto Audio").getChildFile("Auto Compose").getChildFile("settings.json");
  return file;
}
String BendProcessor::readSettings() {
  const File &file = settingsFile();
  return file.existsAsFile() && file.getSize() <= 256 * 1024 ? file.loadFileAsString() : String();
}
String BendProcessor::defaultClip() {
  // An empty four-bar clip with one part, on one channel with the bend range most instruments start with.
  return R"({"v":2,"length":16,"loop":true,"mode":"single","range":2,"sendRange":true,"channel":1,"thru":true,"metro":false,"tempo":120,"key":0,"scale":"chromatic","snap":"1/16","parts":[{"id":1,"name":"Part 1","hue":0}],"notes":[]})";
}
bool BendProcessor::parse(const String &json, bend::Clip &clip, double &tempo, bool &thru, bool &audition) {
  Settings settings;
  if (!parse(json, clip, settings))
    return false;
  tempo = settings.tempo;
  thru = settings.thru;
  var v;
  audition = JSON::parse(json, v).wasOk() && bool(v["audition"]); // read for clips written before 3.0.0; the rack's piano took its place
  return true;
}
bool BendProcessor::parse(const String &json, bend::Clip &clip, Settings &settings, const Pick *pick) {
  var v;
  if (JSON::parse(json, v).failed() || !v.isObject())
    return false;
  clip = bend::Clip{};
  clip.length = std::clamp(double(number(v["length"], 16, 1, 4096)), 1., 4096.);
  clip.loop = v["loop"].isVoid() ? true : bool(v["loop"]);
  clip.mode = v["mode"].toString() == "mpe" ? bend::Mode::Mpe : bend::Mode::Single;
  clip.range = number(v["range"], clip.mode == bend::Mode::Mpe ? 48.f : 2.f, .5f, 96);
  clip.sendRange = v["sendRange"].isVoid() ? true : bool(v["sendRange"]);
  clip.channel = int(number(v["channel"], 1, 1, 16));
  settings.tempo = number(v["tempo"], 120, 20, 400);
  settings.thru = v["thru"].isVoid() ? true : bool(v["thru"]);
  settings.metronome = bool(v["metro"]);
  // The time signature, [beats, note value]: a bar is so many quarter notes long.
  if (auto *sig = v["sig"].getArray(); sig && sig->size() == 2) {
    const int den = int(number((*sig)[1], 4, 1, 64));
    settings.sigNum = int(number((*sig)[0], 4, 1, 32));
    settings.sigDen = den == 2 || den == 8 || den == 16 ? den : 4;
  }
  settings.bar = settings.sigNum * 4. / settings.sigDen;
  // Where the signature changes: `sigs` holds {bar, sig}, the signature from that bar on (bars counted from 0).
  clip.sigs.clear();
  clip.sigs.push_back({0., settings.sigNum, settings.sigDen});
  if (auto *list = v["sigs"].getArray()) {
    struct Change {
      int bar, num, den;
    };
    std::vector<Change> changes;
    for (auto &c : *list) {
      auto *sig = c["sig"].getArray();
      if (!sig || sig->size() != 2 || changes.size() >= 16)
        continue;
      const int den = int(number((*sig)[1], 4, 1, 64));
      changes.push_back({int(number(c["bar"], 0, 0, 4096)), int(number((*sig)[0], 4, 1, 32)), den == 2 || den == 8 || den == 16 ? den : 4});
    }
    std::stable_sort(changes.begin(), changes.end(), [](const Change &a, const Change &b) { return a.bar < b.bar; });
    int bar = 0;
    for (auto &c : changes) {
      const bend::Clip::Sig last = clip.sigs.back();
      if (c.bar <= bar || (c.num == last.num && c.den == last.den))
        continue;
      clip.sigs.push_back({last.beat + (c.bar - bar) * last.bar(), c.num, c.den});
      bar = c.bar;
    }
  }
  // The controller the notes' `cc` lines are sent as. Those the clip uses for something else stay out.
  const int controller = int(number(v["cc"], 1, 0, 127));
  const bool taken = controller < 1 || controller > 119 || controller == 6 || controller == 10 || controller == 38 || controller == 74 || (controller >= 96 && controller <= 101);
  clip.ccNumber = taken ? 1 : controller;
  // Further controllers, drawn before the lane was turned to another: `ccx` of a note holds a line per controller number.
  clip.ccMore = {-1, -1, -1};
  const auto usable = [&](int c) { return !(c < 1 || c > 119 || c == 6 || c == 10 || c == 38 || c == 74 || (c >= 96 && c <= 101)) && c != clip.ccNumber; };
  const auto moreOf = [&](int number, bool add) {
    for (size_t m = 0; m < clip.ccMore.size(); ++m) {
      if (clip.ccMore[m] == number)
        return int(m);
      if (clip.ccMore[m] < 0 && add) {
        clip.ccMore[m] = number;
        return int(m);
      }
    }
    return -1;
  };
  // The parts of the clip: which of them play, which instruments each is routed to, and whether
  // a part repeats: the `rep` beats from `at`, again and again up to `end` (0: the end of the clip).
  struct Part {
    int id = 1;
    bool mute = false, solo = false;
    uint32_t route = 0;
    double repeat = 0, at = 0, end = 0;
    std::vector<double> also; // the part stands in further places: so many beats from where it stands (3.2.0)
  };
  std::vector<Part> parts;
  if (auto *list = v["parts"].getArray())
    for (auto &p : *list) {
      if (parts.size() >= 32)
        break;
      Part q;
      q.id = int(number(p["id"], 1, 1, 9999));
      q.mute = bool(p["mute"]);
      q.solo = bool(p["solo"]);
      q.repeat = double(number(p["rep"], 0, 0, 4096));
      q.at = double(number(p["at"], 0, 0, 4096));
      q.end = double(number(p["end"], 0, 0, 4096));
      if (auto *also = p["also"].getArray())
        for (auto &by : *also)
          if (q.also.size() < 16 && std::abs(double(number(by, 0, -4096, 4096))) > 1e-6)
            q.also.push_back(double(number(by, 0, -4096, 4096)));
      if (auto *to = p["to"].getArray())
        for (auto &layer : *to)
          q.route |= 1u << (int(number(layer, 0, 0, 31)) & 31);
      parts.push_back(q);
    }
  const bool anySolo = std::any_of(parts.begin(), parts.end(), [](const Part &p) { return p.solo; });
  const int first = parts.empty() ? 1 : parts.front().id;
  const auto partOf = [&](int id) -> const Part * {
    for (auto &p : parts)
      if (p.id == id)
        return &p;
    return parts.empty() ? nullptr : &parts.front();
  };
  const bool whole = !pick || pick->whole();
  const size_t most = 8192;
  if (auto *notes = v["notes"].getArray())
    for (auto &n : *notes) {
      if (clip.notes.size() >= most)
        break;
      const Part *part = partOf(n["pt"].isVoid() ? first : int(number(n["pt"], float(first), 0, 9999)));
      if (pick && pick->part > 0 && (part ? part->id : 1) != pick->part)
        continue;
      if (pick && !pick->ids.empty() && std::find(pick->ids.begin(), pick->ids.end(), int(number(n["id"], -1, -1, 1.e9f))) == pick->ids.end())
        continue;
      if (whole && part && (anySolo ? !part->solo : part->mute))
        continue; // a part or notes asked for by name are written even when they are muted
      bend::Note note;
      note.start = double(number(n["s"], 0, 0, 1.e6f));
      note.length = double(number(n["l"], 1, 1.f / 64, 4096));
      note.pitch = int(number(n["p"], 60, 0, 127));
      note.velocity = number(n["v"], .8f, .01f, 1);
      note.route = part ? part->route : 0;
      note.part = part ? part->id : 1;
      readPoints(n["bend"], note.bend, note.length, -96, 96);
      readPoints(n["press"], note.pressure, note.length, 0, 1);
      readPoints(n["slide"], note.slide, note.length, 0, 1);
      readPoints(n["pan"], note.pan, note.length, 0, 1);
      readPoints(n["cc"], note.cc, note.length, 0, 1);
      if (auto *others = n["ccx"].getDynamicObject())
        for (auto &line : others->getProperties()) {
          const int number = line.name.toString().getIntValue();
          if (!usable(number) || !line.value.isArray() || line.value.size() == 0)
            continue;
          if (const int m = moreOf(number, true); m >= 0)
            readPoints(line.value, note.more[size_t(m)], note.length, 0, 1);
        }
      const var vib = n["vib"];
      if (vib.isObject()) {
        note.vib.depth = number(vib["d"], 0, 0, 4800);
        note.vib.rate = number(vib["r"], 5.5f, .1f, 20);
        note.vib.sync = bool(vib["sync"]);
        note.vib.delay = number(vib["delay"], 0, 0, 4096);
        note.vib.fade = number(vib["fade"], .25f, 0, 64);
        note.vib.shape = int(number(vib["shape"], 0, 0, 4));
        if (auto *wave = vib["wave"].getArray())
          for (auto &x : *wave) {
            if (note.vib.wave.size() >= 64)
              break;
            note.vib.wave.push_back(number(x, 0, -1, 1));
          }
        note.vib.end = number(vib["end"], 0, 0, 4096);
        readPoints(vib["env"], note.vib.env, note.length, -float(bend::envMost), float(bend::envMost));
        readPoints(vib["spd"], note.vib.speed, note.length, 1.f / 16, 16); // its speed over its run (until 3.2.1 this was drawn but not played)
      }
      const size_t firstOfNote = clip.notes.size();
      const double repeat = part && (!pick || pick->ids.empty()) ? part->repeat : 0;
      if (repeat >= 1. / 64 && note.start >= part->at - 1e-9 && note.start < part->at + repeat - 1e-9) {
        const bool bounded = part->end > part->at + repeat - 1e-9;
        const double until = bounded ? std::min(part->end, clip.length) : clip.length;
        for (int k = 1; note.start + k * repeat < until - 1e-9 && clip.notes.size() + 1 < most; ++k) {
          bend::Note again = note;
          again.start += k * repeat;
          if (bounded) // the block of the part ends there: so does what it repeats
            again.length = std::max(1. / 64, std::min(again.length, until - again.start));
          clip.notes.push_back(std::move(again));
        }
      }
      clip.notes.push_back(std::move(note));
      // The part in its further places: the note, and what the part repeats of it, there as well.
      if (part && (!pick || pick->ids.empty())) {
        const size_t lastOfNote = clip.notes.size();
        for (double by : part->also)
          for (size_t i = firstOfNote; i < lastOfNote && clip.notes.size() < most; ++i) {
            if (clip.notes[i].start + by < -1e-9)
              continue;
            bend::Note there = clip.notes[i];
            there.start = std::max(0., there.start + by);
            clip.notes.push_back(std::move(there));
          }
      }
    }
  if (pick && !pick->ids.empty() && !clip.notes.empty()) {
    // Chosen notes are written from the bar their first one is in.
    double from = 1.e18, to = 0;
    for (auto &n : clip.notes) {
      from = std::min(from, n.start);
      to = std::max(to, n.start + n.length);
    }
    const double shift = clip.barStart(from);
    for (auto &n : clip.notes)
      n.start -= shift;
    // The signatures go with them: the one that holds there is the first, later ones keep their distance.
    std::vector<bend::Clip::Sig> moved{{0., clip.sigAt(shift).num, clip.sigAt(shift).den}};
    for (auto &s : clip.sigs)
      if (s.beat > shift + 1e-9)
        moved.push_back({s.beat - shift, s.num, s.den});
    clip.sigs = std::move(moved);
    settings.sigNum = clip.sigs.front().num;
    settings.sigDen = clip.sigs.front().den;
    settings.bar = clip.sigs.front().bar();
    const double lastBar = clip.barStart(to - shift);
    clip.length = std::max(settings.bar, to - shift - lastBar < 1e-9 ? lastBar : lastBar + clip.sigAt(to - shift).bar());
  }
  // Legato: a note that glides to the pitch of the next plays on as that note (see bend::joinGlides).
  if (!(pick && pick->asDrawn) && (v["legato"].isVoid() || bool(v["legato"])))
    bend::joinGlides(clip.notes);
  clip.needed = bend::neededRange(clip.notes);
  if (clip.mode == bend::Mode::Single && bool(v["autoRange"])) // the page says the range follows the bends; a clip that names its range keeps it
    clip.range = std::max(clip.range, clip.needed); // a glide through several notes can be wider than any one of them
  clip.sort();
  return true;
}
// One main output and seven more, each stereo; the further ones are off until the host switches
// them on, and an instrument of the rack can be sent to one of them.
AudioProcessor::BusesProperties BendProcessor::outputs() {
  auto buses = BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true);
  for (int i = 2; i <= 8; ++i)
    buses = buses.withOutput("Out " + String(i), AudioChannelSet::stereo(), false);
  return buses;
}
BendProcessor::BendProcessor() : AudioProcessor(outputs()) {
  addParameter(enabled = new AudioParameterBool(ParameterID{"enabled", 1}, "Play clip", true));
  addParameter(volume = new AudioParameterFloat(ParameterID{"volume", 1}, "Volume", NormalisableRange<float>(-60.f, 6.f, .1f), 0.f, AudioParameterFloatAttributes().withLabel("dB")));
  out.ensureSize(16384);
  // The rack hears every note on a channel of its own, 48 semitones to a full bend, whatever the host is sent.
  rackPlayer.playAs({true, bend::Mode::Mpe, rack::heardRange, false, 1});
  setClipText(defaultClip(), false);
  startTimerHz(10);
}
BendProcessor::~BendProcessor() {
  stopTimer();
  delete incoming.exchange(nullptr);
  for (auto &r : retired)
    delete r.exchange(nullptr);
  delete active;
}
bool BendProcessor::isBusesLayoutSupported(const BusesLayout &l) const {
  const auto to = l.getMainOutputChannelSet();
  if ((to != AudioChannelSet::mono() && to != AudioChannelSet::stereo()) || !l.getMainInputChannelSet().isDisabled())
    return false;
  for (int bus = 1; bus < l.outputBuses.size(); ++bus)
    if (const auto set = l.getChannelSet(false, bus); !set.isDisabled() && set != AudioChannelSet::stereo())
      return false;
  return true;
}
void BendProcessor::prepareToPlay(double sr, int samplesPerBlock) {
  rate = sr;
  // Bend and pressure are brought up to date about every two thirds of a millisecond.
  player.setControlInterval(std::max(8, int(sr / 1500)));
  rackPlayer.setControlInterval(std::max(8, int(sr / 1500)));
  player.reset();
  rackPlayer.reset();
  rack.prepare(sr, samplesPerBlock);
  internalBeat = startBeat.load();
  audKey.fill(-1);
  audWanted = 0;
  audReset = 0;
  previewLeft = 0;
  previewSounding.fill(-1);
  lastGain = Decibels::decibelsToGain(volume->get(), -59.9f);
  clickLevel = 0;
}
void BendProcessor::setNonRealtime(bool offline) noexcept {
  AudioProcessor::setNonRealtime(offline);
  rack.setOffline(offline); // a bounce: the loaded instruments render offline with the host
}
void BendProcessor::publish(std::unique_ptr<bend::Clip> clip) {
  // The newest clip replaces one the audio thread has not taken yet.
  delete incoming.exchange(clip.release());
}
void BendProcessor::setClipText(const String &json, bool fromPage) {
  auto clip = std::make_unique<bend::Clip>();
  Settings settings;
  if (!parse(json, *clip, settings)) {
    message = "That clip could not be read; the last one is kept.";
    return;
  }
  text = json;
  fallbackTempo.store(settings.tempo);
  thruOn.store(settings.thru);
  metronomeOn.store(settings.metronome);
  sigNum.store(settings.sigNum);
  sigDen.store(settings.sigDen);
  head.sigNum.store(settings.sigNum);
  head.sigDen.store(settings.sigDen);
  publish(std::move(clip));
  if (!fromPage)
    ++revision;
}
void BendProcessor::timerCallback() {
  for (auto &r : retired)
    delete r.exchange(nullptr);
  // The rack as it would be saved, kept for a host that saves from a thread of its own. It is
  // written again a moment after the rack last changed, not with every movement of a control.
  if (rack.revision() != rackStateRevision && !rack.busy()) {
    static constexpr int settle = 10; // timer ticks: about a second
    if (++rackStateDue >= settle) {
      rackStateDue = 0;
      rackStateRevision = rack.revision();
      auto saved = rack.save();
      const ScopedLock lock(rackStateLock);
      rackState = std::move(saved);
    }
  } else
    rackStateDue = 0;
}
void BendProcessor::processBlock(AudioBuffer<float> &audio, MidiBuffer &midi) {
  ScopedNoDenormals noDenormals;
  const int n = audio.getNumSamples();
  audio.clear(); // an instrument: nothing comes in
  if (auto *next = incoming.exchange(nullptr)) {
    // The clip in use is put aside for the timer to delete; nothing is freed here.
    bool aside = active == nullptr;
    for (auto &r : retired) {
      if (aside)
        break;
      bend::Clip *none = nullptr;
      aside = r.compare_exchange_strong(none, active);
    }
    if (aside) {
      active = next;
      player.orphan(); // notes that sound end on time; the lines of the new clip are not theirs
      rackPlayer.orphan();
    } else {
      // Every place is taken (the timer has not run for 32 clips): try again on the next block.
      bend::Clip *none = nullptr;
      if (!incoming.compare_exchange_strong(none, next))
        delete next; // and a newer clip is already waiting: this one is no longer wanted
    }
  }
  double bpm = 0, ppq = 0;
  bool hostPlaying = false, hasPpq = false;
  if (auto *host = getPlayHead())
    if (auto position = host->getPosition()) {
      if (auto b = position->getBpm())
        bpm = *b;
      if (auto q = position->getPpqPosition()) {
        ppq = *q;
        hasPpq = true;
      }
      hostPlaying = position->getIsPlaying();
    }
  if (bpm < 20 || bpm > 400)
    bpm = fallbackTempo.load(std::memory_order_relaxed);
  const double beatsPerSample = bpm / 60. / rate;
  // The clip's own transport waits at its start marker, runs from there, can be held where it is
  // (pause) and sent to another place. The host's transport, when it runs, comes first.
  const bool wantPlay = internalPlay.load(std::memory_order_relaxed), hostRuns = hostPlaying && hasPpq;
  if (!wantPlay)
    internalBeat = startBeat.load(std::memory_order_relaxed);
  else if (const double to = seekTo.exchange(-1., std::memory_order_relaxed); to >= 0)
    internalBeat = to;
  const bool held = wantPlay && !hostRuns && paused.load(std::memory_order_relaxed);
  const bool internal = wantPlay && !held && !hostRuns;
  const bool playing = enabled->get() && n > 0 && (hostRuns || internal);
  const double heldAt = internalBeat;
  const double beat0 = internal ? internalBeat : ppq;
  if (internal)
    internalBeat += beatsPerSample * n;
  // The instruments in the rack keep time with whichever transport is running.
  head.ppq.store(beat0, std::memory_order_relaxed);
  head.bpm.store(bpm, std::memory_order_relaxed);
  head.playing.store(playing, std::memory_order_relaxed);
  head.samples.store(int64_t(std::llround(beat0 / beatsPerSample)), std::memory_order_relaxed);
  out.clear();
  const bend::Clip &clip = active ? *active : silent;
  {
    const bend::Clip::Sig sig = clip.sigAt(beat0); // the signature where the transport stands
    head.sigNum.store(sig.num, std::memory_order_relaxed);
    head.sigDen.store(sig.den, std::memory_order_relaxed);
  }
  rack.setController(clip.ccNumber);
  for (int m = 0; m < bend::moreControllers; ++m)
    rack.setMore(m, clip.ccMore[size_t(m)]);
  rack.setNeeded(clip.needed);
  rack.begin(n);
  // What is played into the plugin always reaches the instruments; it goes on to the host when asked.
  for (const auto meta : midi) {
    const auto m = meta.getMessage();
    const int size = m.getRawDataSize();
    if (size < 1 || size > 3 || m.isSysEx())
      continue;
    const uint8 *raw = m.getRawData();
    rack.live(meta.samplePosition, raw[0], size > 1 ? raw[1] : uint8(0), size > 2 ? raw[2] : uint8(0));
  }
  if (thruOn.load(std::memory_order_relaxed))
    out.addEvents(midi, 0, n, 0);
  // What the page lets be heard while the clip does not play: the note whose bend is being
  // pulled, or the notes under the Listen tool, each at the pitch it has there. They sound on the
  // last channels of the stream the rack hears (the clip does not play then, so nothing else is
  // there) and, for the host, as notes on the channel previews use (with the bend when it is one note).
  {
    const uint64_t want = playing ? 0 : listenKeys.load(std::memory_order_relaxed);
    const auto status = [](int i, int kind) { return uint8_t(kind | (15 - i)); };
    const auto wheel = [&](int i, float semitones) {
      audBend[size_t(i)] = rack::bend14(semitones, rack::heardRange);
      rack.midi(0, status(i, 0xE0), uint8_t(audBend[size_t(i)] & 0x7F), uint8_t((audBend[size_t(i)] >> 7) & 0x7F));
    };
    const auto hostWheel = [&](float semitones) { out.addEvent(MidiMessage::pitchWheel(audChannel + 1, bend::bend14(semitones, clip.range)), 0); };
    if (want != audWanted) {
      bool ended = false;
      for (int i = 0; i < 8; ++i)
        if (audKey[size_t(i)] >= 0) {
          rack.midi(0, status(i, 0x80), uint8_t(audKey[size_t(i)]), 0);
          out.addEvent(MidiMessage::noteOff(audChannel + 1, audKey[size_t(i)]), 0);
          audKey[size_t(i)] = -1;
          ended = true;
        }
      if (ended)
        audReset = int(rate * .35); // the wheels go back once the notes have had time to fade
      audWanted = want;
      int count = 0;
      for (int i = 0; i < 8; ++i)
        count += ((want >> (8 * i)) & 0xFF) != 0;
      if (count > 0) {
        audChannel = clip.mode == bend::Mode::Mpe ? 15 : std::clamp(clip.channel, 1, 16) - 1;
        audSingle = count == 1;
        for (int i = 0; i < 8; ++i) {
          const int key = int((want >> (8 * i)) & 0xFF) - 1;
          if (key < 0)
            continue;
          const float semitones = listenOffsets[size_t(i)].load(std::memory_order_relaxed);
          audKey[size_t(i)] = key;
          rack.source(14 - i, 0);
          wheel(i, semitones);
          if (audSingle)
            hostWheel(semitones);
          rack.midi(0, status(i, 0x90), uint8_t(key), 96);
          out.addEvent(MidiMessage::noteOn(audChannel + 1, key, uint8(96)), 0);
        }
        audLeft = int(rate * 30); // notes the page never let go are let go here
        audReset = 0;
      }
    } else if (want != 0) {
      for (int i = 0; i < 8; ++i)
        if (audKey[size_t(i)] >= 0) {
          const float semitones = listenOffsets[size_t(i)].load(std::memory_order_relaxed);
          if (rack::bend14(semitones, rack::heardRange) != audBend[size_t(i)]) {
            wheel(i, semitones);
            if (audSingle)
              hostWheel(semitones);
          }
        }
      if ((audLeft -= n) <= 0)
        listenKeys.store(0, std::memory_order_relaxed);
    }
    if (audWanted == 0 && audReset > 0) {
      audReset -= n;
      if (audReset <= 0 || playing) { // before the clip plays, its channels are as it left them
        for (int i = 0; i < 8; ++i)
          if (audBend[size_t(i)] != 8192)
            wheel(i, 0);
        hostWheel(0);
        audReset = 0;
      }
    }
  }
  HostSink toHost{out};
  RackSink toRack{rack, clip};
  // The stretch the own transport repeats: a block that reaches its end is played in two
  // stretches, up to the end and on from the beginning, so that the first note there is not lost.
  const double loopA = loopFrom.load(std::memory_order_relaxed), loopB = loopTo.load(std::memory_order_relaxed);
  int firstStretch = n;
  const bool turning = internal && loopB > loopA + 1.e-6 && beat0 < loopB && beat0 + beatsPerSample * n >= loopB - 1.e-9;
  if (turning)
    firstStretch = std::clamp(int(std::ceil((loopB - beat0) / beatsPerSample - 1.e-6)), 1, n);
  // (The first stretch stops a hair short of the end, so that a note standing exactly there is not begun.)
  const double firstRate = turning ? std::min(beatsPerSample, (loopB - 1.e-9 - beat0) / firstStretch) : beatsPerSample;
  player.render(clip, beat0, firstRate, firstStretch, bpm, playing, toHost);
  rackPlayer.render(clip, beat0, firstRate, firstStretch, bpm, playing, toRack);
  if (firstStretch < n) {
    toHost.base = toRack.base = firstStretch;
    player.render(clip, loopA, beatsPerSample, n - firstStretch, bpm, playing, toHost);
    rackPlayer.render(clip, loopA, beatsPerSample, n - firstStretch, bpm, playing, toRack);
    toHost.base = toRack.base = 0;
    internalBeat = loopA + beatsPerSample * (n - firstStretch);
  } else if (turning)
    internalBeat = loopA; // the stretch ends with this block: the next one begins at its beginning
  // Esc on the page: whatever sounds is ended, here, in the rack and (all notes off) in the host's instrument.
  if (panic.exchange(false, std::memory_order_relaxed)) {
    player.stop(toHost, 0);
    rackPlayer.stop(toRack, 0);
    endPreview(0);
    rack.panic();
    for (int channel = 1; channel <= 16; ++channel)
      out.addEvent(MidiMessage::allNotesOff(channel), 0);
  }
  // A key of the page's piano, or a chord from its chord tools: short notes, so the instruments
  // answer. Up to six pitches travel packed in one number (pitch + 1 a byte).
  if (const int64_t packed = previewNotes.exchange(0, std::memory_order_relaxed); packed != 0 && n > 0) {
    endPreview(0);
    previewChannel = clip.mode == bend::Mode::Mpe ? 15 : std::clamp(clip.channel, 1, 16) - 1;
    for (size_t i = 0; i < previewSounding.size(); ++i)
      if (const int p = int((packed >> (8 * i)) & 0xFF) - 1; p >= 0) {
        previewSounding[i] = std::clamp(p, 0, 127);
        out.addEvent(MidiMessage::noteOn(previewChannel + 1, previewSounding[i], uint8(i ? 80 : 96)), 0);
        rack.live(0, 0x90, uint8_t(previewSounding[i]), uint8_t(i ? 80 : 96));
      }
    previewLeft = int(rate * (packed > 0xFF ? .9 : .45));
  }
  if (previewLeft > 0) {
    if (previewLeft <= n)
      endPreview(std::clamp(previewLeft, 0, std::max(0, n - 1)));
    else
      previewLeft -= n;
  }
  // Where each output starts in the buffer the host handed over: the main one, and those of the
  // seven further ones the host has switched on.
  std::array<int, 8> first;
  first.fill(-1);
  first[0] = 0;
  const int mainChannels = std::clamp(getChannelCountOfBus(false, 0), 1, std::max(1, audio.getNumChannels()));
  for (int bus = 1; bus < std::min(8, getBusCount(false)); ++bus)
    if (auto *o = getBus(false, bus); o && o->isEnabled() && o->getNumberOfChannels() == 2) {
      const int at = getChannelIndexInProcessBlockBuffer(false, bus, 0);
      if (at > 0 && at + 1 < audio.getNumChannels())
        first[size_t(bus)] = at;
    }
  rack.render(audio, n, first, mainChannels);
  // The metronome of the plugin's own transport: a short tick on every beat of the time signature, higher on the first of a bar.
  if (internal && playing && metronomeOn.load(std::memory_order_relaxed)) {
    const double fallPerSample = std::exp(-1 / (rate * .012));
    for (int s = 0; s < n; ++s) {
      // Beats are counted from where the signature that holds here began: a change of signature starts a bar.
      const double beat = beat0 + beatsPerSample * s;
      const bend::Clip::Sig sig = clip.sigAt(beat);
      const double unit = 4. / std::max(1, sig.den);
      const double tick = (beat - sig.beat) / unit;
      if (beat >= 0 && std::floor(tick) != std::floor(tick - beatsPerSample / unit)) {
        clickHz = int64_t(std::floor(tick)) % std::max(1, sig.num) == 0 ? 1760 : 1175;
        clickLevel = .22f;
        clickPhase = 0;
      }
      if (clickLevel > 1.e-4f) {
        const float y = clickLevel * float(std::sin(bend::tau * clickPhase));
        clickPhase += clickHz / rate;
        clickLevel = float(clickLevel * fallPerSample);
        for (int c = 0; c < mainChannels; ++c)
          audio.addSample(c, s, y);
      }
    }
  } else
    clickLevel = 0;
  const float gain = Decibels::decibelsToGain(volume->get(), -59.9f);
  audio.applyGainRamp(0, n, lastGain, gain);
  lastGain = gain;
  const float mainPeak = std::max(audio.getMagnitude(0, 0, n), mainChannels > 1 ? audio.getMagnitude(1, 0, n) : 0.f);
  outPeak.store(std::max(mainPeak, outPeak.load(std::memory_order_relaxed) * float(std::exp(-double(n) / (rate * .3)))), std::memory_order_relaxed);
  midi.clear();
  midi.addEvents(out, 0, n, 0);
  const double length = std::max(.25, clip.length);
  const auto shown = [&](double beat) { return clip.loop ? std::fmod(std::max(0., beat), length) : beat; };
  beatNow.store(playing ? shown(beat0) : held ? shown(heldAt) : -1., std::memory_order_relaxed);
  pausedNow.store(held, std::memory_order_relaxed);
  bpmNow.store(bpm, std::memory_order_relaxed);
  playingNow.store(playing, std::memory_order_relaxed);
  hostNow.store(hostPlaying && hasPpq, std::memory_order_relaxed);
  soundingNow.store(player.sounding(), std::memory_order_relaxed);
}
void BendProcessor::command(const var &v) {
  const auto type = v["type"].toString();
  if (type == "ready")
    uiReadyMs.store(Time::currentTimeMillis());
  else if (type == "error")
    uiError = v["message"].toString();
  else if (type == "clip")
    setClipText(v["json"].toString(), true);
  else if (type == "play") {
    // Play: from the start marker, from `from` when one is given, or on from where it was held.
    const bool on = bool(v["value"]);
    const bool resuming = on && internalPlay.load() && paused.load();
    if (on && !v["from"].isVoid())
      seekTo.store(std::clamp(double(v["from"]), 0., 1.e6));
    else if (on && !resuming)
      seekTo.store(startBeat.load()); // wherever the marker is now, also when it was moved a moment ago
    else if (!on)
      seekTo.store(-1.);
    paused.store(false);
    internalPlay.store(on);
  } else if (type == "pause")
    paused.store(internalPlay.load());
  else if (type == "seek") {
    // The start marker; a clip that runs or is held goes there at once.
    const double beat = std::clamp(double(v["beat"]), 0., 1.e6);
    startBeat.store(beat);
    seekTo.store(beat);
  } else if (type == "audition" || type == "listen") {
    // One note at a pitch ({pitch, offset}), or several ({notes: [[pitch, offset], ...]}), until {off}.
    if (bool(v["off"]))
      listenKeys.store(0);
    else {
      uint64_t packed = 0;
      if (auto *notes = v["notes"].getArray()) {
        for (int i = 0; i < std::min(8, notes->size()); ++i) {
          listenOffsets[size_t(i)].store(std::clamp(float(double((*notes)[i][1])), -96.f, 96.f));
          packed |= uint64_t(std::clamp(int((*notes)[i][0]), 0, 127) + 1) << (8 * i);
        }
      } else {
        listenOffsets[0].store(std::clamp(float(double(v["offset"])), -96.f, 96.f));
        packed = uint64_t(std::clamp(int(v["pitch"]), 0, 127) + 1);
      }
      listenKeys.store(packed);
    }
  } else if (type == "loop") {
    // The stretch the plugin's own transport repeats; {from, to} with `to` not after `from` takes it away.
    const double from = std::clamp(double(v["from"]), 0., 1.e6), to = std::clamp(double(v["to"]), 0., 1.e6);
    loopFrom.store(to > from ? from : 0.);
    loopTo.store(to > from ? to : 0.);
  } else if (type == "settings") {
    // What the user set for the page. Written whole; a text that is not a JSON object is not kept.
    const String json = v["json"].toString();
    var parsed;
    if (json.length() <= 256 * 1024 && JSON::parse(json, parsed).wasOk() && parsed.getDynamicObject() != nullptr) { // an object, not a list
      settingsFile().getParentDirectory().createDirectory();
      if (!settingsFile().replaceWithText(json))
        message = "The settings could not be written.";
    }
  } else if (type == "panic") {
    internalPlay.store(false);
    paused.store(false);
    seekTo.store(-1.);
    listenKeys.store(0);
    panic.store(true);
  } else if (type == "preview") {
    int64_t packed = 0;
    if (auto *list = v["pitches"].getArray()) {
      for (int i = 0; i < std::min(6, list->size()); ++i)
        packed |= int64_t(std::clamp(int((*list)[i]), 0, 127) + 1) << (8 * i);
    } else
      packed = std::clamp(int(v["pitch"]), 0, 127) + 1;
    previewNotes.store(packed);
  }
  else if (type == "library") {
    // Saved progressions, as the page keeps them. Written whole; a text that is not a JSON list is not kept.
    const String json = v["json"].toString();
    var parsed;
    if (json.length() <= 512 * 1024 && JSON::parse(json, parsed).wasOk() && parsed.isArray()) {
      libraryFile().getParentDirectory().createDirectory();
      if (!libraryFile().replaceWithText(json))
        message = "The saved progressions could not be written.";
    }
  } else if (type == "export") {
    const File file = exportMidi(!bool(v["quiet"]), pickOf(v));
    message = file == File() ? String("The MIDI file could not be written.") : "MIDI file written: " + file.getFullPathName();
  } else if (type == "volume")
    volume->setValueNotifyingHost(volume->convertTo0to1(std::clamp(float(double(v["value"])), -60.f, 6.f)));
  else if (type == "plugins") {
    pluginsAsked = true;
    pluginsSent = -1;
    if (bool(v["rescan"]))
      rack.plugins(true);
  } else if (type == "rack") {
    // The instrument rack: add the piano or an instrument of the user's, remove, set, show its window.
    const auto op = v["op"].toString();
    const int id = v["id"].isVoid() ? 0 : int(v["id"]);
    if (op == "piano") {
      if (rack.addPiano() == 0)
        message = "The rack holds eight instruments at most.";
    } else if (op == "add") {
      if (rack.addPlugin(v["path"].toString(), v["which"].toString(), id) == 0)
        message = "The rack holds eight instruments at most.";
    } else if (op == "remove")
      rack.remove(id);
    else if (op == "set")
      rack.set(id, v["key"].toString(), v["value"]);
    else if (op == "edit")
      rack.openEditor(id);
    else if (op == "probe")
      rack.probe(id);
  }
}
var BendProcessor::snapshot(bool withClip) {
  auto *d = new DynamicObject();
  d->setProperty("product", JucePlugin_VersionString);
  d->setProperty("beat", beatNow.load());
  d->setProperty("playing", playingNow.load());
  d->setProperty("host", hostNow.load());
  d->setProperty("internal", internalPlay.load());
  d->setProperty("bpm", bpmNow.load());
  d->setProperty("sounding", soundingNow.load());
  d->setProperty("enabled", enabled->get());
  d->setProperty("message", message);
  d->setProperty("revision", revision);
  d->setProperty("instrument", true);
  d->setProperty("rack", rack.describe());
  d->setProperty("volume", double(volume->get()));
  d->setProperty("peak", double(outPeak.load()));
  d->setProperty("paused", pausedNow.load());
  d->setProperty("start", startBeat.load());
  // The further outputs the host has switched on (2..8): an instrument sent to another one stays on the main output.
  Array<var> outs;
  for (int bus = 1; bus < std::min(8, getBusCount(false)); ++bus)
    if (auto *o = getBus(false, bus); o && o->isEnabled())
      outs.add(bus + 1);
  d->setProperty("outs", outs);
  // The list of instruments, once the page has asked for it, and again whenever it changed (files
  // that say nothing about themselves are read in the background).
  if (pluginsAsked) {
    if (pluginsSent != rack.pluginRevision()) {
      pluginsSent = rack.pluginRevision();
      d->setProperty("plugins", rack.plugins(false));
    }
    d->setProperty("scanning", rack.scanning());
  }
  Array<var> stretch;
  stretch.add(loopFrom.load());
  stretch.add(loopTo.load());
  d->setProperty("loop", stretch);
  if (withClip) {
    d->setProperty("clip", text);
    d->setProperty("library", readLibrary());
    d->setProperty("settings", readSettings());
  }
  return d;
}
// The clip as a MIDI file: what the plugin would send over one pass of the clip, at 960 ticks a
// quarter note. Pitch bend and pressure are written every 8 ticks.
File BendProcessor::exportMidi(bool reveal, const Pick &chosen) {
  // A file holds the notes as they are drawn, so that a DAW shows the same notes as the roll: a glide
  // into the next note stays two notes (joined, they would arrive as one long note of the first pitch).
  Pick pick = chosen;
  pick.asDrawn = true;
  bend::Clip clip;
  Settings settings;
  if (!parse(text, clip, settings, &pick))
    return {};
  const double tempo = settings.tempo;
  clip.loop = false;
  struct FileSink {
    MidiMessageSequence &track;
    int base = 0;
    void midi(int tick, uint8_t status, uint8_t a, uint8_t b) {
      auto m = (status & 0xF0) == 0xD0 ? MidiMessage(int(status), int(a)) : MidiMessage(int(status), int(a), int(b));
      m.setTimeStamp(double(base + tick));
      track.addEvent(m);
    }
    void voice(int, bool, int, float) {}
    void pitch(int, float) {}
  };
  MidiMessageSequence track;
  track.addEvent(MidiMessage::textMetaEvent(3, "Auto Compose"), 0); // the track's name
  if (clip.sigs.empty())
    track.addEvent(MidiMessage::timeSignatureMetaEvent(settings.sigNum, settings.sigDen), 0);
  for (auto &s : clip.sigs) // the signature, and every place it changes
    if (s.beat < std::max(clip.length, 1.) - 1e-9 || s.beat == 0)
      track.addEvent(MidiMessage::timeSignatureMetaEvent(s.num, s.den), std::round(s.beat * 960));
  track.addEvent(MidiMessage::tempoMetaEvent(int(std::lround(60000000. / tempo))), 0);
  FileSink sink{track};
  bend::Player offline;
  offline.setControlInterval(8);
  // A file is always one track on one channel, whatever is sent to the host live: that is what a
  // DAW shows as one clip with the notes as they stand in the roll. (One channel per note, as MPE
  // asks for, is taken apart by hosts into a track per channel.) The range is the one the glides need.
  offline.playAs({true, bend::Mode::Single, std::max(clip.mode == bend::Mode::Single ? clip.range : 2.f, clip.needed), true, clip.channel});
  double last = clip.length;
  for (auto &n : clip.notes)
    last = std::max(last, n.start + n.length);
  const int ticks = int(std::ceil(last * 960)) + 1;
  offline.render(clip, 0, 1. / 960, ticks, tempo, true, sink);
  sink.base = ticks;
  offline.render(clip, 0, 1. / 960, 1, tempo, false, sink);
  track.addEvent(MidiMessage::endOfTrack(), double(ticks + 1));
  track.updateMatchedPairs();
  MidiFile file;
  file.setTicksPerQuarterNote(960);
  file.addTrack(track);
  const File folder = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Auto Audio").getChildFile("MIDI");
  if (!folder.createDirectory())
    return {};
  const File target = folder.getChildFile("Auto Compose " + Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S") + ".mid");
  target.deleteFile();
  {
    FileOutputStream stream(target);
    if (!stream.openedOk() || !file.writeTo(stream, 0))
      return {};
  }
  if (reveal)
    target.revealToUser();
  return target;
}
// Notes of a MIDI file become the clip. A file with several tracks becomes as many parts, named
// as the tracks are (bends in the file are not read).
bool BendProcessor::importMidi(const File &source) {
  FileInputStream stream(source);
  MidiFile file;
  if (!stream.openedOk() || !file.readFrom(stream) || file.getTimeFormat() <= 0) {
    message = "That MIDI file could not be read.";
    return false;
  }
  const double tpq = file.getTimeFormat();
  Array<var> notes, parts;
  double end = 0;
  // The first time signature the file names is the clip's (a clip has one).
  int sigN = 0, sigD = 0;
  for (int t = 0; t < file.getNumTracks() && sigN == 0; ++t)
    for (int i = 0; i < file.getTrack(t)->getNumEvents(); ++i)
      if (const auto &m = file.getTrack(t)->getEventPointer(i)->message; m.isTimeSignatureMetaEvent()) {
        m.getTimeSignatureInfo(sigN, sigD);
        break;
      }
  for (int t = 0; t < file.getNumTracks() && parts.size() < 16; ++t) {
    MidiMessageSequence track(*file.getTrack(t));
    track.updateMatchedPairs();
    String name;
    int count = 0;
    const int part = parts.size() + 1;
    for (int i = 0; i < track.getNumEvents() && notes.size() < 4096; ++i) {
      auto *e = track.getEventPointer(i);
      if (e->message.isTrackNameEvent() && name.isEmpty())
        name = e->message.getTextFromTextMetaEvent().trim().substring(0, 24);
      if (!e->message.isNoteOn())
        continue;
      const double start = e->message.getTimeStamp() / tpq;
      const double stop = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() / tpq : start + .25;
      auto *n = new DynamicObject();
      n->setProperty("id", notes.size() + 1);
      n->setProperty("s", start);
      n->setProperty("l", std::max(1. / 64, stop - start));
      n->setProperty("p", e->message.getNoteNumber());
      n->setProperty("v", e->message.getFloatVelocity());
      n->setProperty("pt", part);
      notes.add(var(n));
      end = std::max(end, stop);
      ++count;
    }
    if (count == 0)
      continue;
    auto *p = new DynamicObject();
    p->setProperty("id", part);
    p->setProperty("name", name.isNotEmpty() && name != "Auto Compose" ? name : "Part " + String(part));
    p->setProperty("hue", (part - 1) % 6);
    parts.add(var(p));
  }
  if (notes.isEmpty()) {
    message = "That MIDI file holds no notes.";
    return false;
  }
  var doc;
  if (JSON::parse(text, doc).failed() || !doc.isObject())
    JSON::parse(defaultClip(), doc);
  doc.getDynamicObject()->setProperty("notes", notes);
  doc.getDynamicObject()->setProperty("parts", parts);
  doc.getDynamicObject()->removeProperty("prog");
  double bar = 4;
  if (sigN >= 1 && sigN <= 32 && (sigD == 2 || sigD == 4 || sigD == 8 || sigD == 16)) {
    doc.getDynamicObject()->setProperty("sig", Array<var>{sigN, sigD});
    doc.getDynamicObject()->removeProperty("sigs"); // the changes of the clip that was there do not belong to the file
    bar = sigN * 4. / sigD;
  } else if (auto *sig = doc["sig"].getArray(); sig && sig->size() == 2 && double((*sig)[1]) > 0)
    bar = std::clamp(double((*sig)[0]) * 4. / double((*sig)[1]), .25, 32.);
  doc.getDynamicObject()->setProperty("length", std::max(bar, std::ceil(end / bar - 1e-9) * bar));
  setClipText(JSON::toString(doc, true), false);
  message = String(notes.size()) + " notes read from " + source.getFileName() + (parts.size() > 1 ? " into " + String(parts.size()) + " parts." : ".");
  return true;
}
void BendProcessor::getStateInformation(MemoryBlock &dest) {
  XmlElement xml("NoteBend"); // the tag keeps the plugin's first name: projects saved by Note Bend must load
  xml.setAttribute("schema", 2);
  xml.setAttribute("enabled", enabled->get());
  xml.setAttribute("volume", double(volume->get()));
  xml.setAttribute("clip", text);
  // The rack with every instrument's own state. Instruments are asked on the message thread; a
  // host that saves from another thread gets the rack as it was a moment ago.
  std::unique_ptr<XmlElement> saved;
  if (MessageManager::existsAndIsCurrentThread()) {
    saved = rack.save();
    const ScopedLock lock(rackStateLock);
    rackState = std::make_unique<XmlElement>(*saved);
    rackStateRevision = rack.revision();
  } else {
    const ScopedLock lock(rackStateLock);
    if (rackState)
      saved = std::make_unique<XmlElement>(*rackState);
  }
  if (saved)
    xml.addChildElement(saved.release());
  copyXmlToBinary(xml, dest);
}
void BendProcessor::setStateInformation(const void *data, int size) {
  if (auto xml = getXmlFromBinary(data, size))
    if (xml->hasTagName("NoteBend")) {
      enabled->setValueNotifyingHost(xml->getBoolAttribute("enabled", true) ? 1.f : 0.f);
      volume->setValueNotifyingHost(volume->convertTo0to1(std::clamp(float(xml->getDoubleAttribute("volume", 0)), -60.f, 6.f)));
      setClipText(xml->getStringAttribute("clip", defaultClip()), false);
      // A state written before 3.0.0 has no rack: the piano alone, as in a new instance.
      std::shared_ptr<XmlElement> saved;
      if (auto *r = xml->getChildByName("Rack"))
        saved = std::make_shared<XmlElement>(*r);
      {
        const ScopedLock lock(rackStateLock);
        rackState = saved ? std::make_unique<XmlElement>(*saved) : nullptr;
      }
      if (MessageManager::existsAndIsCurrentThread())
        rack.restore(saved.get());
      else // instruments are made on the message thread
        MessageManager::callAsync([weak = WeakReference<BendProcessor>(this), saved] {
          if (weak != nullptr)
            weak->rack.restore(saved.get());
        });
    }
}
AudioProcessorEditor *BendProcessor::createEditor() { return new BendEditor(*this); }
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new BendProcessor(); }
