#include "InstrumentRack.h"
#include "../Core/MpeProbe.h"
double autoComposeProcessMegabytes(); // ProcessMemory.cpp
struct AutoComposeVstClass {             // VstKind.cpp
  std::string name, vendor, sub, version;
  bool instrument = false;
};
bool autoComposeVstClasses(const std::wstring &module, std::vector<AutoComposeVstClass> &out);
using namespace juce;
namespace {
const char *bendName(int b) { return b == 1 ? "mpe" : b == 2 ? "copies" : "wheel"; }
int bendOf(const String &s) { return s == "mpe" ? 1 : s == "copies" ? 2 : 0; }
// The names this suite's own plugins have (and had): they are not offered as instruments to load.
bool ownPlugin(const String &name) { return name == "Auto Compose" || name == "Auto Mixer" || name == "Auto Master" || name == "Note Bend"; }
// `types`: every category the instrument names besides "Instrument" (Synth, Sampler, Piano, Drum…), for the list to show.
var classOf(const String &name, const String &maker, const String &sub, const String &version = {}, const StringArray &types = {}) {
  auto *d = new DynamicObject();
  d->setProperty("name", name);
  d->setProperty("maker", maker);
  d->setProperty("sub", sub);
  d->setProperty("version", version.trim());
  StringArray shown;
  for (auto &t : types)
    if (t.isNotEmpty() && t != "Instrument" && t != "Fx" && t != "Stereo" && t != "Mono" && t != "Surround" && !shown.contains(t))
      shown.add(t);
  d->setProperty("types", shown.joinIntoString("|"));
  return var(d);
}
// What a kind of instrument is called in the list: the first word after "Instrument" in its categories.
String subOf(const StringArray &categories) {
  for (auto &c : categories)
    if (c != "Instrument" && c != "Fx" && c.isNotEmpty())
      return c;
  return {};
}
// What a VST3 bundle says about itself without being loaded: bundles made with a recent SDK carry
// a list of their classes. True when there is such a list; `instruments` then holds its instruments.
bool classesFromBundle(const File &bundle, Array<var> &instruments) {
  for (const char *place : {"Contents/Resources/moduleinfo.json", "Contents/moduleinfo.json"}) {
    const File info = bundle.getChildFile(place);
    if (!info.existsAsFile() || info.getSize() > 2 * 1024 * 1024)
      continue;
    var doc;
    if (JSON::parse(info.loadFileAsString(), doc).failed())
      continue;
    auto *classes = doc["Classes"].getArray();
    if (!classes)
      continue;
    for (auto &c : *classes) {
      if (c["Category"].toString() != "Audio Module Class")
        continue;
      StringArray categories;
      if (auto *sub = c["Sub Categories"].getArray())
        for (auto &s : *sub)
          categories.add(s.toString());
      if (categories.contains("Instrument"))
        instruments.add(classOf(c["Name"].toString(), c["Vendor"].toString().isNotEmpty() ? c["Vendor"].toString() : doc["Factory Info"]["Vendor"].toString(), subOf(categories), c["Version"].toString(), categories));
    }
    return true;
  }
  return false;
}
// The library inside a VST3 bundle (or the file itself, where the plugin is one file).
File moduleOf(const File &plugin) {
  if (!plugin.isDirectory())
    return plugin;
  const File inner = plugin.getChildFile("Contents").getChildFile("x86_64-win").getChildFile(plugin.getFileName());
  return inner.existsAsFile() ? inner : File();
}
// An instrument as Core/MpeProbe.h plays and hears it: where nobody else does, in a buffer of its own.
struct Listened {
  AudioPluginInstance &instance;
  int block;
  AudioBuffer<float> buffer;
  MidiBuffer midi;
  Listened(AudioPluginInstance &i, int b) : instance(i), block(std::max(16, b)) {
    buffer.setSize(std::max({2, i.getTotalNumInputChannels(), i.getTotalNumOutputChannels()}), block);
  }
  void send(uint8_t status, uint8_t a, uint8_t b) { midi.addEvent(MidiMessage(int(status), int(a), int(b)), 0); }
  void render(float *mono, int samples) {
    const int outs = instance.getTotalNumOutputChannels();
    for (int done = 0; done < samples; done += block) {
      const int length = std::min(block, samples - done);
      AudioBuffer<float> view(buffer.getArrayOfWritePointers(), buffer.getNumChannels(), length);
      view.clear();
      if (!instance.isSuspended())
        instance.processBlock(view, midi);
      midi.clear();
      for (int i = 0; i < length; ++i)
        mono[done + i] = outs > 1 ? .5f * (view.getSample(0, i) + view.getSample(1, i)) : outs == 1 ? view.getSample(0, i) : 0.f;
    }
  }
  // What the notes left behind (a release, an echo, a room inside the instrument) is let die away
  // here, where nobody hears it: until a tenth of a second passes in silence, two seconds at most.
  void drain(double rate) {
    const int outs = instance.getTotalNumOutputChannels();
    const int64 most = int64(rate * 2), still = int64(rate * .1);
    int64 quiet = 0;
    for (int64 done = 0; done < most && quiet < still && outs > 0; done += block) {
      AudioBuffer<float> view(buffer.getArrayOfWritePointers(), buffer.getNumChannels(), block);
      view.clear();
      if (instance.isSuspended())
        break;
      instance.processBlock(view, midi);
      midi.clear();
      quiet = view.getMagnitude(0, block) < 1.e-4f ? quiet + block : 0;
    }
  }
};
} // namespace
// Reads, on a thread of its own, the files that say nothing about themselves: each is loaded,
// asked for its list of classes and let go again. What it finds waits for the message thread.
struct InstrumentRack::Scan : Thread {
  Scan() : Thread("Auto Compose instrument list") {}
  ~Scan() override { stopThread(2500); }
  struct Found {
    String path;
    bool read = false;
    Array<var> classes;
  };
  CriticalSection lock;
  StringArray todo;
  std::vector<Found> found;
  void add(const String &path) {
    const ScopedLock l(lock);
    todo.addIfNotAlreadyThere(path);
  }
  int left() const {
    const ScopedLock l(lock);
    return todo.size();
  }
  void run() override {
    while (!threadShouldExit()) {
      String path;
      {
        const ScopedLock l(lock);
        if (todo.isEmpty())
          return;
        path = todo[0];
      }
      Found f;
      f.path = path;
      const File module = moduleOf(File(path));
      std::vector<AutoComposeVstClass> classes;
      if (module != File() && autoComposeVstClasses(module.getFullPathName().toWideCharPointer(), classes)) {
        f.read = true;
        for (auto &c : classes)
          if (c.instrument)
            f.classes.add(classOf(String(CharPointer_UTF8(c.name.c_str())), String(CharPointer_UTF8(c.vendor.c_str())), subOf(StringArray::fromTokens(String(c.sub), "|", "")), String(CharPointer_UTF8(c.version.c_str())), StringArray::fromTokens(String(c.sub), "|", "")));
      }
      const ScopedLock l(lock);
      found.push_back(f);
      todo.removeString(path);
    }
  }
};
struct InstrumentRack::Job {
  int id = 0, serial = 0, count = 1;
  bool listen = false; // a newly added instrument is listened to
  double before = -1;  // megabytes the process held when loading began
  PluginDescription description;
  MemoryBlock state;
  std::vector<std::unique_ptr<AudioPluginInstance>> made;
};
// The window of a loaded instrument: its own editor (or a list of its parameters when it has none).
class InstrumentRack::Window : public DocumentWindow {
public:
  Window(const String &title, AudioProcessorEditor *editor, std::function<void()> closed)
      : DocumentWindow(title, Colour(0xff15171a), DocumentWindow::closeButton), onClose(std::move(closed)) {
    setUsingNativeTitleBar(true);
    setContentOwned(editor, true);
    setResizable(editor->isResizable(), false);
    setAlwaysOnTop(true); // it belongs to a plugin window: it must not fall behind the host
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
  }
  ~Window() override { clearContentComponent(); }
  void closeButtonPressed() override {
    if (onClose)
      MessageManager::callAsync(onClose); // the rack deletes this window: not from inside its own callback
  }

private:
  std::function<void()> onClose;
};
// What a layer's feed writes to: the MIDI of each copy of the instrument, or the piano's events.
struct InstrumentRack::LayerSink {
  Layer &layer;
  bool outside;
  void emit(int copy, int sample, uint8_t status, uint8_t a, uint8_t b) {
    if (layer.builtIn) {
      if (layer.eventCount < int(layer.events.size()))
        layer.events[size_t(layer.eventCount++)] = {sample, status, a, b, outside};
      return;
    }
    if (copy < 0 || copy >= int(layer.midi.size()))
      return;
    const int kind = status & 0xF0;
    if (kind == 0x90 && b > 0)
      layer.lastNote.store(Time::getMillisecondCounter(), std::memory_order_relaxed);
    layer.midi[size_t(copy)].addEvent(kind == 0xD0 || kind == 0xC0 ? MidiMessage(int(status), int(a)) : MidiMessage(int(status), int(a), int(b)), sample);
  }
};
void InstrumentRack::Layer::copySettings(const Layer &o) {
  mute = o.mute.load();
  solo = o.solo.load();
  sendRange = o.sendRange.load();
  gainDb = o.gainDb.load();
  pan = o.pan.load();
  range = o.range.load();
  loKey = o.loKey.load();
  hiKey = o.hiKey.load();
  loVel = o.loVel.load();
  hiVel = o.hiVel.load();
  transpose = o.transpose.load();
  bend = o.bend.load();
  copyCount = o.copyCount.load();
  out = o.out.load();
  autoRange = o.autoRange.load();
}
// One message for the piano, at its place in the block. Notes of the clip are named by their
// channel (one note to a channel); notes played from outside by their channel and key, and those
// follow the sustain pedal and the pitch wheel of their channel.
void InstrumentRack::Layer::pianoEvent(const Event &e) {
  const int kind = e.status & 0xF0, channel = e.status & 0x0F;
  const size_t c = size_t(channel);
  if (!e.outside) {
    if (kind == 0x90 && e.b > 0)
      piano.noteOn(channel, e.a, float(e.b) / 127.f, channelBend[c], channelPan[c]);
    else if (kind == 0x80 || kind == 0x90)
      piano.noteOff(channel);
    else if (kind == 0xE0) {
      channelBend[c] = rack::semitonesOf(int(e.a) | (int(e.b) << 7));
      piano.bend(channel, channelBend[c]);
    } else if (kind == 0xB0 && e.a == 10) {
      channelPan[c] = float(e.b) / 127.f;
      piano.pan(channel, channelPan[c]);
    }
    return;
  }
  const auto tag = [&](int key) { return 1000 + channel * 128 + key; };
  if (kind == 0x90 && e.b > 0) {
    outsideOn[c][e.a & 0x7F] = true;
    waiting[c][e.a & 0x7F] = false;
    piano.noteOn(tag(e.a), e.a, float(e.b) / 127.f, outsideBend[c]);
  } else if (kind == 0x80 || kind == 0x90) {
    if (sustain[c])
      waiting[c][e.a & 0x7F] = true;
    else {
      outsideOn[c][e.a & 0x7F] = false;
      piano.noteOff(tag(e.a));
    }
  } else if (kind == 0xE0) {
    const int v = int(e.a) | (int(e.b) << 7);
    outsideBend[c] = float(v - 8192) / 8192.f * outsideRange[c]; // a keyboard's wheel: two semitones, unless the channel was told another range
    for (int key = 0; key < 128; ++key)
      if (outsideOn[c][size_t(key)])
        piano.bend(tag(key), outsideBend[c]);
  } else if (kind == 0xB0 && e.a == 64) {
    sustain[c] = e.b >= 64;
    if (!sustain[c])
      for (int key = 0; key < 128; ++key)
        if (waiting[c][size_t(key)]) {
          waiting[c][size_t(key)] = outsideOn[c][size_t(key)] = false;
          piano.noteOff(tag(key));
        }
  } else if (kind == 0xB0 && e.a == 101)
    rpnMsb[c] = e.b;
  else if (kind == 0xB0 && e.a == 100)
    rpnLsb[c] = e.b;
  else if (kind == 0xB0 && e.a == 6) {
    // Registered parameter 0 is the bend range of the channel: what an MPE controller (or this
    // plugin, playing another copy of itself) sends before it bends notes by 48 semitones.
    if (rpnMsb[c] == 0 && rpnLsb[c] == 0)
      outsideRange[c] = float(std::clamp(int(e.b), 1, 96));
  } else if (kind == 0xB0 && (e.a == 120 || e.a == 123)) {
    piano.allOff(e.a == 120);
    for (auto &row : outsideOn)
      row.fill(false);
    for (auto &row : waiting)
      row.fill(false);
  }
}
InstrumentRack::InstrumentRack(AudioPlayHead &head) : playHead(head) {
  auto format = std::make_unique<VST3PluginFormat>();
  vst3 = format.get();
  formats.addFormat(std::move(format));
  addPiano();
  startTimerHz(10);
}
InstrumentRack::~InstrumentRack() {
  stopTimer();
  scan.reset();
  waiting.clear();
  current = nullptr;
  windows.clear(); // an editor goes before its instrument
  delete incoming.exchange(nullptr);
  for (auto &r : retired)
    delete r.exchange(nullptr);
  delete active;
  layers.clear();
}
void InstrumentRack::timerCallback() {
  for (auto &r : retired)
    delete r.exchange(nullptr);
  takeScanned();
}
InstrumentRack::Layer *InstrumentRack::find(int id) {
  for (auto &l : layers)
    if (l->id == id)
      return l.get();
  return nullptr;
}
int InstrumentRack::freeId() const {
  for (int id = 1; id < 32; ++id)
    if (std::none_of(layers.begin(), layers.end(), [id](const Layer::Ptr &l) { return l->id == id; }))
      return id;
  return 1;
}
bool InstrumentRack::busy() const {
  return std::any_of(layers.begin(), layers.end(), [](const Layer::Ptr &l) { return l->status == "loading"; });
}
// Buffers and the state of the audio side, sized before a layer is handed over.
void InstrumentRack::equip(Layer &l) {
  l.piano.prepare(rate);
  l.feed.clear();
  l.channelPan.fill(.5f);
  l.outsideRange.fill(2.f);
  l.rpnMsb.fill(127);
  l.rpnLsb.fill(127);
  int channels = 2;
  for (auto &c : l.copies)
    channels = std::max({channels, c->getTotalNumInputChannels(), c->getTotalNumOutputChannels()});
  l.midi.resize(l.copies.size());
  for (auto &m : l.midi) {
    m.clear();
    m.ensureSize(16384);
  }
  l.quiet.assign(l.copies.size(), 0);
  l.piece.ensureSize(16384);
  l.scratch.setSize(channels, block, false, true, false);
  l.sum.setSize(2, block, false, true, false);
}
void InstrumentRack::setOffline(bool now) {
  if (offline == now)
    return;
  offline = now;
  for (auto &l : layers)
    for (auto &c : l->copies)
      c->setNonRealtime(now);
}
void InstrumentRack::setUp(AudioPluginInstance &instance) {
  instance.setPlayHead(&playHead);
  instance.setNonRealtime(offline);
  instance.setRateAndBufferSizeDetails(rate, block);
  instance.prepareToPlay(rate, block);
}
void InstrumentRack::prepare(double sampleRate, int blockSize) {
  rate = sampleRate > 0 ? sampleRate : 48000;
  block = std::max(16, blockSize);
  for (auto &l : layers) {
    for (auto &c : l->copies) {
      c->releaseResources();
      setUp(*c);
    }
    equip(*l);
  }
}
void InstrumentRack::put(Layer::Ptr l) {
  windows.erase(l->id); // the editor of the instrument that was there
  for (auto &existing : layers)
    if (existing->id == l->id) {
      existing = l;
      return;
    }
  layers.push_back(l);
}
void InstrumentRack::publish() {
  auto live = std::make_unique<Live>();
  live->layers = layers;
  delete incoming.exchange(live.release()); // one the audio thread never took is dropped here
  changed();
}
// The piano steps aside when the first instrument of the user's is ready, and comes back when the
// last one is gone, until the user mutes or unmutes it themselves.
void InstrumentRack::pianoFollows() {
  if (pianoTouched)
    return;
  const bool others = std::any_of(layers.begin(), layers.end(), [](const Layer::Ptr &l) { return !l->builtIn && l->status == "ready"; });
  for (auto &l : layers)
    if (l->builtIn)
      l->mute = others;
}
int InstrumentRack::addPiano() {
  if (int(layers.size()) >= maxLayers)
    return 0;
  Layer::Ptr l = new Layer();
  l->id = freeId();
  l->builtIn = true;
  l->mpeCapable = true;
  l->name = "Piano";
  l->maker = "Auto Compose";
  l->bend = 1;
  equip(*l);
  layers.push_back(l);
  pianoFollows();
  publish();
  return l->id;
}
int InstrumentRack::addPlugin(const String &path, const String &which, int replace) {
  Layer *old = replace > 0 ? find(replace) : nullptr;
  if (!old && int(layers.size()) >= maxLayers)
    return 0;
  Layer::Ptr l = new Layer();
  l->id = old ? old->id : freeId();
  if (old && !old->builtIn)
    l->copySettings(*old);
  else
    l->chooseBend = true; // nothing was set for it yet
  l->name = which.isNotEmpty() ? which : File(path).getFileNameWithoutExtension();
  l->status = "loading";
  l->description.fileOrIdentifier = path;
  l->description.pluginFormatName = "VST3";
  equip(*l);
  const int id = l->id;
  ++serials[id];
  put(l);
  pianoFollows();
  publish();
  // The page shows the layer as loading before the file is opened (that can take seconds).
  Timer::callAfterDelay(60, [weak = WeakReference<InstrumentRack>(this), id, path, which] {
    if (weak != nullptr)
      weak->load(id, path, which);
  });
  return id;
}
void InstrumentRack::load(int id, const String &path, const String &which) {
  auto *l = find(id);
  if (!l || l->status != "loading" || !l->copies.empty())
    return;
  OwnedArray<PluginDescription> types;
  vst3->findAllTypesForFile(types, path);
  const PluginDescription *pick = nullptr;
  for (auto *t : types)
    if (t->isInstrument && (which.isEmpty() || t->name == which)) {
      pick = t;
      break;
    }
  if (!pick)
    for (auto *t : types) // the name it was listed under is not the name it gives now: the first instrument of the file
      if (t->isInstrument) {
        pick = t;
        break;
      }
  if (!pick) {
    if (!types.isEmpty())
      remember(path, {}, {}, false);
    fail(id, types.isEmpty() ? "It could not be opened as a VST3 plugin." : "It is an effect, not an instrument.");
    return;
  }
  remember(path, pick->name, pick->manufacturerName, true);
  create(id, *pick, {}, l->bend.load() == 2 ? l->copyCount.load() : 1, true);
}
void InstrumentRack::create(int id, const PluginDescription &description, const MemoryBlock &state, int count, bool listenToIt) {
  auto job = std::make_shared<Job>();
  job->id = id;
  job->serial = ++serials[id];
  job->count = std::clamp(count, 1, rack::maxCopies);
  job->description = description;
  job->state = state;
  job->listen = listenToIt;
  waiting.push_back(job);
  pump();
}
// One instrument is loaded at a time: what the process holds before and after belongs to it.
void InstrumentRack::pump() {
  while (!current && !waiting.empty()) {
    auto job = waiting.front();
    waiting.pop_front();
    if (serials[job->id] != job->serial || !find(job->id))
      continue; // the layer was removed or replaced while this waited
    current = job;
    ++epoch;
    job->before = autoComposeProcessMegabytes();
    next(job);
  }
}
void InstrumentRack::done(const std::shared_ptr<Job> &job) {
  if (current == job)
    current = nullptr;
  pump();
}
// Plays the instrument where nobody hears it and says whether it bends its notes one by one.
String InstrumentRack::listen(Layer &layer) {
  auto &instance = *layer.copies.front();
  Listened target(instance, block);
  const ScopedLock lock(instance.getCallbackLock()); // the audio thread passes it by meanwhile
  autoaudio::probe::Heard heard;
  const auto verdict = autoaudio::probe::perNoteBends(target, rate, &heard);
  target.drain(rate);
  layer.mpeRange = heard.range;
  layer.wheelRange = heard.wheel;
  layer.wheel = heard.wheel;
  return autoaudio::probe::name(verdict);
}
// An instrument that gave no answer when it was added (many are still reading their sounds then)
// is listened to again a little later, when nothing is being loaded and it has not been played for
// a moment, so that it interrupts nothing; twice at most, and not after half a minute.
void InstrumentRack::listenLater(int id, int serial, int milliseconds, int tries) {
  Timer::callAfterDelay(milliseconds, [weak = WeakReference<InstrumentRack>(this), id, serial, tries] {
    if (weak == nullptr)
      return;
    auto &self = *weak;
    auto *l = self.find(id);
    if (!l || self.serials[id] != serial || l->status != "ready" || l->copies.empty() || l->mpe != "unknown")
      return;
    if (self.current != nullptr || Time::getMillisecondCounter() - l->lastNote.load() < 2500) {
      if (tries > 0)
        self.listenLater(id, serial, 3000, tries - 1);
      return;
    }
    l->mpe = self.listen(*l);
    if (l->mpe == "yes" && l->chooseBend)
      l->bend = 1;
    l->reconfigure = true;
    self.changed();
    if (l->mpe == "unknown" && tries > 0)
      self.listenLater(id, serial, 6000, 0);
  });
}
void InstrumentRack::probe(int id) {
  auto *l = find(id);
  if (!l || l->builtIn || l->copies.empty() || l->status != "ready")
    return;
  l->mpe = listen(*l);
  l->reconfigure = true; // its notes were ended and its wheels centred: the feed tells it everything again
  changed();
}
void InstrumentRack::next(std::shared_ptr<Job> job) {
  formats.createPluginInstanceAsync(job->description, rate, block, [weak = WeakReference<InstrumentRack>(this), job](std::unique_ptr<AudioPluginInstance> instance, const String &error) {
    if (weak == nullptr)
      return;
    auto &self = *weak;
    if (self.serials[job->id] != job->serial || !self.find(job->id)) {
      self.done(job); // the layer was removed or replaced while this was loading
      return;
    }
    if (!instance) {
      self.fail(job->id, error.isNotEmpty() ? error : String("The instrument could not be started."), true);
      self.done(job);
      return;
    }
    // Every copy starts as the first one is: with the saved state, or with what the first holds now.
    MemoryBlock state = job->state;
    if (state.getSize() == 0 && !job->made.empty())
      job->made.front()->getStateInformation(state);
    if (state.getSize() > 0)
      instance->setStateInformation(state.getData(), int(state.getSize()));
    job->made.push_back(std::move(instance));
    if (int(job->made.size()) < job->count)
      self.next(job);
    else {
      self.finish(job);
      self.done(job);
    }
  });
}
void InstrumentRack::finish(std::shared_ptr<Job> job) {
  auto *old = find(job->id);
  if (!old)
    return;
  Layer::Ptr l = new Layer();
  l->id = job->id;
  l->copySettings(*old);
  l->description = job->description;
  l->name = job->description.name.isNotEmpty() ? job->description.name : old->name;
  l->maker = job->description.manufacturerName;
  l->copies = std::move(job->made);
  l->mpeCapable = l->copies.front()->supportsMPE();
  l->mpe = old->mpe;
  l->mpeRange = old->mpeRange;
  l->wheelRange = old->wheelRange;
  l->wheel = old->wheelRange;
  l->memoryMb = old->memoryMb;
  for (auto &c : l->copies)
    setUp(*c);
  if (job->listen) {
    // A VST3 instrument cannot be asked whether it understands MPE: it is listened to, once, before
    // anybody hears it. One that bends its notes one by one is set to MPE when nothing was set for it.
    l->mpe = listen(*l);
    l->chooseBend = old->chooseBend;
    if (l->chooseBend && l->mpe == "yes")
      l->bend = 1;
  }
  const double before = job->before, now = autoComposeProcessMegabytes();
  if (before >= 0 && now >= 0)
    l->memoryMb = std::max(0., now - before);
  equip(*l);
  put(l);
  pianoFollows();
  publish();
  if (job->listen && l->mpe == "unknown")
    listenLater(job->id, job->serial, 3000, 9);
  // A sampler goes on loading after it said it was ready: the figure is taken once more a few
  // seconds later, when no other instrument was loaded in between.
  const int at = ++epoch, id = job->id;
  Timer::callAfterDelay(4000, [weak = WeakReference<InstrumentRack>(this), at, id, before] {
    if (weak == nullptr || weak->epoch != at || weak->current)
      return;
    const double later = autoComposeProcessMegabytes();
    if (auto *layer = weak->find(id); layer && layer->status == "ready" && before >= 0 && later - before > layer->memoryMb + 1) {
      layer->memoryMb = later - before;
      weak->changed();
    }
  });
}
void InstrumentRack::fail(int id, const String &why, bool missing) {
  auto *l = find(id);
  if (!l)
    return;
  if (!l->copies.empty()) { // more copies were asked for and could not be made: the instrument stays as it was
    l->status = "ready";
    l->error = why;
    changed();
    return;
  }
  l->status = missing ? "missing" : "failed";
  l->error = why;
  pianoFollows();
  changed();
}
// The number of copies an instrument needs changed: a new set is made beside the one that plays,
// with what the first copy holds, and takes its place when all of it is ready.
void InstrumentRack::rebuild(int id) {
  auto *l = find(id);
  if (!l || l->builtIn || l->copies.empty())
    return;
  const int need = l->bend.load() == 2 ? std::clamp(l->copyCount.load(), 1, rack::maxCopies) : 1;
  if (need == int(l->copies.size()))
    return;
  MemoryBlock state;
  l->copies.front()->getStateInformation(state);
  l->status = "loading";
  l->error = {};
  create(id, l->description, state, need);
}
void InstrumentRack::syncCopies(Layer &l) {
  if (l.copies.size() < 2)
    return;
  MemoryBlock state;
  l.copies.front()->getStateInformation(state);
  if (state.getSize() == 0)
    return;
  for (size_t i = 1; i < l.copies.size(); ++i)
    l.copies[i]->setStateInformation(state.getData(), int(state.getSize()));
}
void InstrumentRack::remove(int id) {
  auto *l = find(id);
  if (!l)
    return;
  ++serials[id];
  windows.erase(id);
  layers.erase(std::remove_if(layers.begin(), layers.end(), [id](const Layer::Ptr &x) { return x->id == id; }), layers.end());
  pianoFollows();
  publish();
}
void InstrumentRack::set(int id, const String &key, const var &value) {
  auto *l = find(id);
  if (!l)
    return;
  const auto whole = [&](int lo, int hi) { return std::clamp(int(std::lround(double(value))), lo, hi); };
  if (key == "mute") {
    l->mute = bool(value);
    if (l->builtIn)
      pianoTouched = true;
  } else if (key == "solo")
    l->solo = bool(value);
  else if (key == "gain")
    l->gainDb = std::clamp(float(double(value)), -60.f, 12.f);
  else if (key == "pan")
    l->pan = std::clamp(float(double(value)), -1.f, 1.f);
  else if (key == "lo")
    l->loKey = whole(0, 127);
  else if (key == "hi")
    l->hiKey = whole(0, 127);
  else if (key == "vlo")
    l->loVel = whole(1, 127);
  else if (key == "vhi")
    l->hiVel = whole(1, 127);
  else if (key == "transpose")
    l->transpose = whole(-48, 48);
  else if (key == "range") {
    // "auto": what the clip needs, or what the instrument was heard to keep. A number: that range, whatever plays.
    l->autoRange = value.isString();
    if (!value.isString())
      l->range = std::clamp(float(double(value)), 1.f, 96.f);
  }
  else if (key == "sendRange")
    l->sendRange = bool(value);
  else if (key == "out")
    l->out = whole(0, 7);
  else if (key == "bend" && !l->builtIn) {
    l->chooseBend = false; // the user has chosen
    l->bend = bendOf(value.toString());
    rebuild(id);
  } else if (key == "copies" && !l->builtIn) {
    l->copyCount = whole(1, rack::maxCopies);
    rebuild(id);
  } else
    return;
  changed();
}
void InstrumentRack::openEditor(int id) {
  auto *l = find(id);
  if (!l || l->copies.empty())
    return;
  if (auto found = windows.find(id); found != windows.end()) {
    found->second->toFront(true);
    return;
  }
  auto &instance = *l->copies.front();
  AudioProcessorEditor *editor = instance.hasEditor() ? instance.createEditorIfNeeded() : nullptr;
  if (!editor)
    editor = new GenericAudioProcessorEditor(instance);
  windows[id] = std::make_unique<Window>(l->name, editor, [weak = WeakReference<InstrumentRack>(this), id] {
    if (weak == nullptr)
      return;
    if (auto *layer = weak->find(id))
      weak->syncCopies(*layer); // what was set in the editor reaches the other copies
    weak->windows.erase(id);
    weak->changed();
  });
  changed();
}
void InstrumentRack::closeEditors() {
  for (auto &w : windows)
    if (auto *l = find(w.first))
      syncCopies(*l);
  if (!windows.empty())
    changed();
  windows.clear();
}
var InstrumentRack::describe() {
  Array<var> list;
  for (auto &l : layers) {
    auto *d = new DynamicObject();
    d->setProperty("id", l->id);
    d->setProperty("kind", l->builtIn ? "piano" : "plugin");
    d->setProperty("name", l->name);
    d->setProperty("maker", l->maker);
    d->setProperty("status", l->status);
    d->setProperty("error", l->error);
    d->setProperty("mute", l->mute.load());
    d->setProperty("solo", l->solo.load());
    d->setProperty("gain", l->gainDb.load());
    d->setProperty("pan", l->pan.load());
    d->setProperty("lo", l->loKey.load());
    d->setProperty("hi", l->hiKey.load());
    d->setProperty("vlo", l->loVel.load());
    d->setProperty("vhi", l->hiVel.load());
    d->setProperty("transpose", l->transpose.load());
    d->setProperty("bend", l->builtIn ? "mpe" : bendName(l->bend.load()));
    d->setProperty("range", l->range.load());
    d->setProperty("autoRange", l->autoRange.load());
    d->setProperty("wheel", l->wheelRange);
    d->setProperty("needed", needed.load());
    d->setProperty("sendRange", l->sendRange.load());
    d->setProperty("copies", l->copyCount.load());
    d->setProperty("running", int(l->copies.size()));
    d->setProperty("peakL", l->peakL.load());
    d->setProperty("peakR", l->peakR.load());
    d->setProperty("load", l->load.load());
    d->setProperty("open", windows.count(l->id) > 0);
    d->setProperty("out", l->out.load());
    d->setProperty("mpe", l->builtIn ? String("yes") : l->mpe);
    d->setProperty("mpeRange", l->mpeRange);
    d->setProperty("memory", l->memoryMb);
    list.add(var(d));
  }
  return list;
}
File InstrumentRack::cacheFile() {
  return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Auto Audio").getChildFile("Auto Compose").getChildFile("instruments.json");
}
int InstrumentRack::scanning() const { return scan ? scan->left() : 0; }
// What is known of the VST3 files of this computer is kept in a small file of the user's, by the
// path of each file and the time it was written, so that a file is read once.
void InstrumentRack::loadKnown() {
  if (knownLoaded)
    return;
  knownLoaded = true;
  var doc;
  const File file = cacheFile();
  if (!file.existsAsFile() || JSON::parse(file.loadFileAsString(), doc).failed() || int(doc["v"]) != 4)
    return; // older lists said less (3.0.0, 3.1.0: only "instrument" or "effect"; 3.2.0 before its last build: no version): it is made anew
  if (auto *files = doc["files"].getArray())
    for (auto &f : *files) {
      Known k;
      k.time = int64(double(f["time"]));
      k.read = bool(f["read"]);
      if (auto *classes = f["classes"].getArray())
        k.classes = *classes;
      known[f["path"].toString()] = k;
    }
}
void InstrumentRack::saveKnown() {
  Array<var> files;
  for (auto &entry : known) {
    auto *d = new DynamicObject();
    d->setProperty("path", entry.first);
    d->setProperty("time", double(entry.second.time));
    d->setProperty("read", entry.second.read);
    d->setProperty("classes", entry.second.classes);
    files.add(var(d));
  }
  auto *doc = new DynamicObject();
  doc->setProperty("v", 4);
  doc->setProperty("files", files);
  const File file = cacheFile();
  file.getParentDirectory().createDirectory();
  file.replaceWithText(JSON::toString(var(doc), true));
}
static int64 writtenAt(const File &plugin) {
  const File module = moduleOf(plugin);
  return (module != File() ? module : plugin).getLastModificationTime().toMilliseconds();
}
// What loading a file showed: an instrument of that name, or that it holds none.
void InstrumentRack::remember(const String &path, const String &name, const String &maker, bool instrument) {
  loadKnown();
  Known &k = known[path];
  k.time = writtenAt(File(path));
  k.read = true;
  if (!instrument)
    k.classes.clear();
  else if (std::none_of(k.classes.begin(), k.classes.end(), [&](const var &c) { return c["name"].toString() == name; }))
    k.classes.add(classOf(name, maker, {}));
  saveKnown();
  pluginList = var();
  ++listChanges;
}
// What the thread that reads files has found since the last look.
void InstrumentRack::takeScanned() {
  if (!scan)
    return;
  std::vector<Scan::Found> found;
  {
    const ScopedLock l(scan->lock);
    found.swap(scan->found);
  }
  if (found.empty())
    return;
  for (auto &f : found) {
    Known &k = known[f.path];
    k.time = writtenAt(File(f.path));
    k.read = f.read;
    k.classes = f.classes;
  }
  saveKnown();
  pluginList = var();
  ++listChanges;
}
// The VST3 instruments in the usual folders, one entry for each instrument a file holds, by name.
// Only instruments: a file says what it holds by the list of classes in its bundle, or it is read
// in the background (and is listed once that is done), or loading it once showed it.
var InstrumentRack::plugins(bool rescan) {
  if (!rescan && pluginList.isArray())
    return pluginList;
  loadKnown();
  takeScanned();
  Array<var> list;
  const StringArray paths = vst3->searchPathsForPlugins(vst3->getDefaultLocationsToSearch(), true, false);
  bool learnt = false;
  for (auto &path : paths) {
    const File file(path);
    const String fileName = file.getFileNameWithoutExtension();
    if (ownPlugin(fileName))
      continue;
    const int64 time = writtenAt(file);
    auto it = known.find(path);
    if (it == known.end() || it->second.time != time || (rescan && !it->second.read)) {
      Array<var> classes;
      if (file.isDirectory() && classesFromBundle(file, classes)) {
        Known k;
        k.time = time;
        k.read = true;
        k.classes = classes;
        known[path] = k;
        learnt = true;
        it = known.find(path);
      } else {
        if (!scan)
          scan = std::make_unique<Scan>();
        scan->add(path);
        if (!scan->isThreadRunning())
          scan->startThread(Thread::Priority::low);
        continue;
      }
    }
    const String folder = file.getParentDirectory().getFileName();
    for (auto &c : it->second.classes) {
      const String name = c["name"].toString();
      if (ownPlugin(name))
        continue;
      auto *d = new DynamicObject();
      d->setProperty("name", name.isNotEmpty() ? name : fileName);
      d->setProperty("which", name);
      d->setProperty("path", path);
      d->setProperty("maker", c["maker"]);
      d->setProperty("sub", c["sub"]);
      d->setProperty("version", c["version"]);
      d->setProperty("types", c["types"]);
      d->setProperty("file", file.getFileName());
      d->setProperty("date", double(time)); // when the file was written: when it was installed or last updated
      d->setProperty("kind", "instrument");
      d->setProperty("folder", folder == "VST3" ? String() : folder);
      list.add(var(d));
    }
  }
  if (learnt)
    saveKnown();
  struct ByName {
    static int compareElements(const var &a, const var &b) { return a["name"].toString().compareIgnoreCase(b["name"].toString()); }
  } order;
  list.sort(order);
  if (scanning() == 0)
    pluginList = list; // while files are still being read the list is made anew every time
  return list;
}
std::unique_ptr<XmlElement> InstrumentRack::save() {
  auto xml = std::make_unique<XmlElement>("Rack");
  xml->setAttribute("pianoTouched", pianoTouched);
  for (auto &l : layers) {
    auto *e = xml->createNewChildElement("Layer");
    e->setAttribute("id", l->id);
    e->setAttribute("kind", l->builtIn ? "piano" : "plugin");
    e->setAttribute("name", l->name);
    e->setAttribute("mute", l->mute.load());
    e->setAttribute("solo", l->solo.load());
    e->setAttribute("gain", double(l->gainDb.load()));
    e->setAttribute("pan", double(l->pan.load()));
    e->setAttribute("lo", l->loKey.load());
    e->setAttribute("hi", l->hiKey.load());
    e->setAttribute("vlo", l->loVel.load());
    e->setAttribute("vhi", l->hiVel.load());
    e->setAttribute("transpose", l->transpose.load());
    e->setAttribute("bend", bendName(l->bend.load()));
    e->setAttribute("range", double(l->range.load()));
    e->setAttribute("autoRange", l->autoRange.load());
    e->setAttribute("wheel", l->wheelRange);
    e->setAttribute("sendRange", l->sendRange.load());
    e->setAttribute("copies", l->copyCount.load());
    e->setAttribute("out", l->out.load());
    if (l->builtIn)
      continue;
    e->setAttribute("mpe", l->mpe);
    e->setAttribute("mpeRange", l->mpeRange);
    e->addChildElement(l->description.createXml().release());
    MemoryBlock state = l->keptState;
    if (!l->copies.empty()) {
      state.reset();
      l->copies.front()->getStateInformation(state);
    }
    e->setAttribute("state", state.toBase64Encoding());
  }
  return xml;
}
void InstrumentRack::restore(const XmlElement *xml) {
  windows.clear();
  waiting.clear();
  for (auto &s : serials)
    ++s.second; // whatever is still loading belongs to the rack that is being replaced
  layers.clear();
  pianoTouched = xml && xml->getBoolAttribute("pianoTouched", false);
  struct Wanted {
    int id, count;
    PluginDescription description;
    MemoryBlock state;
  };
  std::vector<Wanted> wanted;
  if (xml)
    for (auto *e : xml->getChildWithTagNameIterator("Layer")) {
      if (int(layers.size()) >= maxLayers)
        break;
      Layer::Ptr l = new Layer();
      l->id = std::clamp(e->getIntAttribute("id", freeId()), 1, 31);
      if (find(l->id))
        l->id = freeId();
      l->builtIn = e->getStringAttribute("kind") == "piano";
      l->name = e->getStringAttribute("name", l->builtIn ? "Piano" : "Instrument");
      l->mute = e->getBoolAttribute("mute", false);
      l->solo = e->getBoolAttribute("solo", false);
      l->gainDb = std::clamp(float(e->getDoubleAttribute("gain", 0)), -60.f, 12.f);
      l->pan = std::clamp(float(e->getDoubleAttribute("pan", 0)), -1.f, 1.f);
      l->loKey = std::clamp(e->getIntAttribute("lo", 0), 0, 127);
      l->hiKey = std::clamp(e->getIntAttribute("hi", 127), 0, 127);
      l->loVel = std::clamp(e->getIntAttribute("vlo", 1), 1, 127);
      l->hiVel = std::clamp(e->getIntAttribute("vhi", 127), 1, 127);
      l->transpose = std::clamp(e->getIntAttribute("transpose", 0), -48, 48);
      l->bend = l->builtIn ? 1 : bendOf(e->getStringAttribute("bend", "wheel"));
      l->range = std::clamp(float(e->getDoubleAttribute("range", 2)), 1.f, 96.f);
      l->autoRange = e->getBoolAttribute("autoRange", !e->hasAttribute("range")); // a rack of 3.1.0 keeps the range that was chosen in it
      l->wheelRange = e->getIntAttribute("wheel", -1);
      l->wheel = l->wheelRange;
      l->sendRange = e->getBoolAttribute("sendRange", true);
      l->copyCount = std::clamp(e->getIntAttribute("copies", 1), 1, rack::maxCopies);
      l->out = std::clamp(e->getIntAttribute("out", 0), 0, 7);
      l->mpe = e->getStringAttribute("mpe"); // what listening to it said when it was added: kept, not asked again
      l->mpeRange = e->getIntAttribute("mpeRange", 0);
      if (l->builtIn) {
        l->mpeCapable = true;
        l->maker = "Auto Compose";
      } else {
        if (auto *d = e->getChildByName("PLUGIN"))
          l->description.loadFromXml(*d);
        l->keptState.fromBase64Encoding(e->getStringAttribute("state"));
        l->maker = l->description.manufacturerName;
        l->status = "loading";
        wanted.push_back({l->id, l->bend.load() == 2 ? l->copyCount.load() : 1, l->description, l->keptState});
      }
      equip(*l);
      layers.push_back(l);
    }
  if (layers.empty()) {
    addPiano();
    return;
  }
  publish();
  for (auto &w : wanted)
    create(w.id, w.description, w.state, w.count);
}
// ------------------------------------------------------------------ audio thread
void InstrumentRack::begin(int numSamples) {
  blockSamples = numSamples;
  if (auto *next = incoming.exchange(nullptr)) {
    // The list in use goes back to the message thread; nothing is destroyed here.
    bool aside = active == nullptr;
    for (auto &r : retired) {
      if (aside)
        break;
      Live *none = nullptr;
      aside = r.compare_exchange_strong(none, active);
    }
    if (aside)
      active = next;
    else {
      // Every place is taken (the timer has not run for sixteen lists): try again with the next
      // block. Should a newer list be waiting by then, this one is given up without being
      // destroyed here; that cannot happen while the message thread runs at all.
      Live *none = nullptr;
      incoming.compare_exchange_strong(none, next);
    }
  }
  if (!active)
    return;
  for (auto &l : active->layers) {
    for (auto &m : l->midi)
      m.clear();
    l->eventCount = 0;
    rack::Spec spec;
    spec.bend = l->builtIn ? rack::Bend::Mpe : rack::Bend(std::clamp(l->bend.load(std::memory_order_relaxed), 0, 2));
    // The bend range: what was chosen, or (auto) what the instrument was heard to keep, or what the clip needs.
    const int own = l->wheel.load(std::memory_order_relaxed);
    spec.range = !l->autoRange.load(std::memory_order_relaxed) ? l->range.load(std::memory_order_relaxed) : own > 0 ? float(own) : needed.load(std::memory_order_relaxed);
    spec.sendRange = l->sendRange.load(std::memory_order_relaxed);
    spec.copies = int(l->copies.size());
    spec.loKey = l->loKey.load(std::memory_order_relaxed);
    spec.hiKey = l->hiKey.load(std::memory_order_relaxed);
    spec.loVel = l->loVel.load(std::memory_order_relaxed);
    spec.hiVel = l->hiVel.load(std::memory_order_relaxed);
    spec.transpose = l->transpose.load(std::memory_order_relaxed);
    spec.bit = 1u << (l->id & 31);
    spec.extra = extra.load(std::memory_order_relaxed);
    for (size_t m = 0; m < spec.more.size(); ++m)
      spec.more[m] = more[m].load(std::memory_order_relaxed);
    if (spec.bend == rack::Bend::Copies && l->copies.size() < 2)
      spec.bend = rack::Bend::Wheel; // the copies are still being made
    LayerSink sink{*l, false};
    if (l->reconfigure.exchange(false, std::memory_order_relaxed))
      l->feed.again(sink, 0);
    l->feed.set(sink, spec, 0);
  }
}
void InstrumentRack::midi(int sample, uint8_t status, uint8_t a, uint8_t b) {
  if (!active)
    return;
  for (auto &l : active->layers) {
    LayerSink sink{*l, false};
    l->feed.midi(sink, sample, status, a, b);
  }
}
void InstrumentRack::source(int slot, uint32_t route) {
  if (!active)
    return;
  for (auto &l : active->layers)
    l->feed.source(slot, route);
}
void InstrumentRack::live(int sample, uint8_t status, uint8_t a, uint8_t b) {
  if (!active)
    return;
  for (auto &l : active->layers) {
    LayerSink sink{*l, true};
    l->feed.live(sink, sample, status, a, b);
  }
}
void InstrumentRack::stopClip(int sample) {
  if (!active)
    return;
  for (auto &l : active->layers) {
    LayerSink sink{*l, false};
    l->feed.stop(sink, sample);
  }
}
void InstrumentRack::panic() {
  if (!active)
    return;
  for (auto &l : active->layers) {
    LayerSink clip{*l, false}, outside{*l, true};
    l->feed.stop(clip, 0);
    l->feed.liveOff(outside, 0);
    if (l->builtIn) {
      outside.emit(0, 0, 0xB0, 120, 0);
      continue;
    }
    for (auto &m : l->midi)
      for (int channel = 1; channel <= 16; ++channel) {
        m.addEvent(MidiMessage::allNotesOff(channel), 0);
        m.addEvent(MidiMessage::allSoundOff(channel), 0);
      }
  }
}
void InstrumentRack::render(AudioBuffer<float> &out, int numSamples, const std::array<int, 8> &first, int mainChannels) {
  if (!active || numSamples <= 0)
    return;
  bool anySolo = false;
  for (auto &l : active->layers)
    anySolo = anySolo || l->solo.load(std::memory_order_relaxed);
  const float fall = float(std::exp(-double(numSamples) / (rate * .3)));
  for (auto &lp : active->layers) {
    Layer &l = *lp;
    const bool audible = anySolo ? l.solo.load(std::memory_order_relaxed) : !l.mute.load(std::memory_order_relaxed);
    const float gain = audible ? Decibels::decibelsToGain(l.gainDb.load(std::memory_order_relaxed), -59.9f) : 0.f;
    const float pan = std::clamp(l.pan.load(std::memory_order_relaxed), -1.f, 1.f);
    const float wantL = gain * std::min(1.f, 1 - pan), wantR = gain * std::min(1.f, 1 + pan);
    // The output of the layer: its own when the host has switched that on, the main one otherwise.
    const int wanted = std::clamp(l.out.load(std::memory_order_relaxed), 0, 7);
    const bool own = wanted > 0 && first[size_t(wanted)] > 0 && first[size_t(wanted)] + 1 < out.getNumChannels();
    const int base = own ? first[size_t(wanted)] : 0, outs = own ? 2 : std::min(mainChannels, out.getNumChannels());
    float peakL = 0, peakR = 0;
    const int64 started = Time::getHighResolutionTicks();
    const int room = l.sum.getNumSamples();
    // The piano's messages in the order of their time (those from outside were written first).
    if (l.builtIn)
      std::stable_sort(l.events.begin(), l.events.begin() + l.eventCount, [](const Layer::Event &x, const Layer::Event &y) { return x.sample < y.sample; });
    int event = 0;
    for (int start = 0; start < numSamples; start += room) {
      const int length = std::min(room, numSamples - start);
      l.sum.clear(0, 0, length);
      l.sum.clear(1, 0, length);
      if (l.builtIn) {
        int at = start;
        while (at < start + length) {
          while (event < l.eventCount && l.events[size_t(event)].sample <= at)
            l.pianoEvent(l.events[size_t(event++)]);
          const int until = event < l.eventCount ? std::min(start + length, l.events[size_t(event)].sample) : start + length;
          if (until > at)
            l.piano.render(l.sum.getWritePointer(0) + (at - start), l.sum.getWritePointer(1) + (at - start), until - at);
          at = std::max(until, at + 1);
        }
        if (start + length >= numSamples)
          while (event < l.eventCount) // nothing is left behind for a block that never comes
            l.pianoEvent(l.events[size_t(event++)]);
      } else {
        const int sleepAfter = int(3 * rate / std::max(1, numSamples));
        for (size_t c = 0; c < l.copies.size(); ++c) {
          auto &instance = *l.copies[c];
          MidiBuffer *messages = &l.midi[c];
          if (start != 0 || length != numSamples) { // a block longer than the instruments were prepared for goes through in pieces
            l.piece.clear();
            l.piece.addEvents(l.midi[c], start, length, -start);
            messages = &l.piece;
          }
          if (messages->isEmpty() && l.quiet[c] > sleepAfter)
            continue; // a copy that has been silent for seconds and is sent nothing is not run
          AudioBuffer<float> view(l.scratch.getArrayOfWritePointers(), l.scratch.getNumChannels(), length);
          view.clear();
          {
            // Never waited for: while the instrument is being listened to on the message thread it is passed by.
            const ScopedTryLock lock(instance.getCallbackLock());
            if (lock.isLocked() && !instance.isSuspended())
              instance.processBlock(view, *messages);
          }
          const int has = instance.getTotalNumOutputChannels();
          if (has < 1)
            continue;
          const float heard = std::max(view.getMagnitude(0, 0, length), has > 1 ? view.getMagnitude(1, 0, length) : 0.f);
          l.quiet[c] = heard < 1.e-5f && messages->isEmpty() ? l.quiet[c] + 1 : 0;
          l.sum.addFrom(0, 0, view, 0, 0, length);
          l.sum.addFrom(1, 0, view, has > 1 ? 1 : 0, 0, length);
        }
      }
      // To the output, with the layer's level and side; a change is spread over the block.
      const float fromL = l.gainL, fromR = l.gainR;
      const float toL = start + length >= numSamples ? wantL : fromL + (wantL - fromL) * float(length) / float(numSamples - start);
      const float toR = start + length >= numSamples ? wantR : fromR + (wantR - fromR) * float(length) / float(numSamples - start);
      if (outs >= 2) {
        out.addFromWithRamp(base, start, l.sum.getReadPointer(0), length, fromL, toL);
        out.addFromWithRamp(base + 1, start, l.sum.getReadPointer(1), length, fromR, toR);
      } else if (outs == 1) {
        out.addFromWithRamp(base, start, l.sum.getReadPointer(0), length, .5f * fromL, .5f * toL);
        out.addFromWithRamp(base, start, l.sum.getReadPointer(1), length, .5f * fromR, .5f * toR);
      }
      peakL = std::max(peakL, l.sum.getMagnitude(0, 0, length) * std::max(fromL, toL));
      peakR = std::max(peakR, l.sum.getMagnitude(1, 0, length) * std::max(fromR, toR));
      l.gainL = toL;
      l.gainR = toR;
    }
    l.peakL.store(std::max(peakL, l.peakL.load(std::memory_order_relaxed) * fall), std::memory_order_relaxed);
    l.peakR.store(std::max(peakR, l.peakR.load(std::memory_order_relaxed) * fall), std::memory_order_relaxed);
    const double spent = Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - started) / (double(numSamples) / rate);
    const float before = l.load.load(std::memory_order_relaxed);
    l.load.store(before + .15f * (float(spent) - before), std::memory_order_relaxed);
  }
}
