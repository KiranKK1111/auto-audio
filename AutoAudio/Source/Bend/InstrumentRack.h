#pragma once
// Auto Compose's instrument rack (product 3.2.0): what turns the clip into sound.
//
// A rack is a list of layers. A layer is either Auto Compose's own piano (Core/Piano.h) or a VST3
// instrument of the user's, loaded inside the plugin. Every layer hears the same clip unless a
// part of the clip is routed to some layers only; what the layers play is added together.
// A layer has what a mixer strip has (level, pan, mute, solo), a range of keys and velocities, a
// transposition, and a way of bending (Core/Rack.h): the instrument's own pitch wheel, MPE, or
// several copies of the instrument with one note each. A layer can also leave by an output of its
// own (the plugin has eight stereo outputs; the host switches the further ones on).
//
// Two things are measured, not known: whether an instrument bends its notes one by one (it is
// listened to when it is added, see Core/MpeProbe.h, and on request), and how much memory loading
// it took (what the process held before and after; instruments are loaded one after another so
// that the figure belongs to one of them).
//
// Threads. The message thread owns the layers and everything that loads, shows or saves an
// instrument. The audio thread gets the list as one immutable object (`Live`); a list it has put
// aside goes back to the message thread to be deleted, so no instrument is ever created or
// destroyed, and nothing is locked or allocated, while audio runs.
#include "../Core/Piano.h"
#include "../Core/Rack.h"
#include <atomic>
#include <deque>
#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
namespace rack = autoaudio::rack;
class InstrumentRack : private juce::Timer {
public:
  static constexpr int maxLayers = 8;
  explicit InstrumentRack(juce::AudioPlayHead &head);
  ~InstrumentRack() override;
  // ---- message thread
  void prepare(double sampleRate, int blockSize);
  void setOffline(bool); // the host renders faster than real time: the instruments are told, so that samplers wait for their samples
  int addPiano();
  // A VST3 file or bundle. `which` names one instrument of a file that holds several (empty: the first).
  // `replace` puts it in the place of a layer that is there. Returns the layer's id (0: the rack is full).
  int addPlugin(const juce::String &path, const juce::String &which = {}, int replace = 0);
  void remove(int id);
  void set(int id, const juce::String &key, const juce::var &value);
  void probe(int id); // listens whether the instrument bends its notes one by one; the answer is in describe()
  void openEditor(int id);
  void closeEditors();
  juce::var describe();           // the layers as the page shows them
  juce::var plugins(bool rescan); // the VST3 instruments on this computer (files that are not instruments are left out)
  int pluginRevision() const { return listChanges; } // rises when that list changed (files are read in the background)
  int scanning() const;           // files that are still to be read
  int revision() const { return changes; } // rises whenever a layer was added, removed, loaded or set
  std::unique_ptr<juce::XmlElement> save();
  void restore(const juce::XmlElement *);
  bool busy() const; // an instrument is still loading
  int layerCount() const { return int(layers.size()); }
  // ---- audio thread
  void begin(int numSamples);
  void midi(int sample, uint8_t status, uint8_t a, uint8_t b); // the clip, one channel per note
  void source(int slot, uint32_t route);                       // the note a channel is about to play
  void live(int sample, uint8_t status, uint8_t a, uint8_t b); // played from outside the clip
  void stopClip(int sample);
  void panic();
  void setController(int number) { extra.store(number, std::memory_order_relaxed); } // the clip's own controller lane
  void setMore(int index, int number) { more[size_t(index)].store(number, std::memory_order_relaxed); } // its further controllers (-1: none)
  void setNeeded(float range) { needed.store(range, std::memory_order_relaxed); }    // the bend range the clip's widest glide needs
  // `first` says where each of the eight outputs starts in `out` (-1: the host has not switched it
  // on; such a layer leaves by the main output), `mainChannels` how wide the main output is.
  void render(juce::AudioBuffer<float> &out, int numSamples, const std::array<int, 8> &first, int mainChannels);
  void render(juce::AudioBuffer<float> &out, int numSamples) { render(out, numSamples, {0, -1, -1, -1, -1, -1, -1, -1}, std::min(2, out.getNumChannels())); }

private:
  struct Layer : juce::ReferenceCountedObject {
    using Ptr = juce::ReferenceCountedObjectPtr<Layer>;
    // Message thread.
    int id = 1;
    bool builtIn = false, mpeCapable = false;
    bool chooseBend = false;  // a newly added instrument: when it is heard to bend note by note, it is set to MPE
    juce::String name, maker, status = "ready", error;
    juce::String mpe;         // "yes", "no", "first", "range", "unknown" (it was listened to, see Core/MpeProbe.h), or "" (it was not)
    int mpeRange = 0;         // "range": the bend range the instrument was heard to keep on a note channel
    int wheelRange = -1;      // its pitch wheel, as heard: 0 it keeps to the range it is told, n its own range, -1 not heard
    double memoryMb = -1;     // what loading it took; -1: not measured
    juce::PluginDescription description;
    juce::MemoryBlock keptState; // of an instrument that could not be loaded: saved again as it was
    std::vector<std::unique_ptr<juce::AudioPluginInstance>> copies;
    // Settings: written by the message thread, read by the audio thread.
    std::atomic<bool> mute{false}, solo{false}, sendRange{true};
    std::atomic<bool> autoRange{true}; // the bend range follows what the clip needs (or what the instrument was heard to keep)
    std::atomic<int> wheel{-1};        // wheelRange, for the audio thread
    std::atomic<float> gainDb{0}, pan{0}, range{2};
    std::atomic<int> loKey{0}, hiKey{127}, loVel{1}, hiVel{127}, transpose{0}, bend{0}, copyCount{1}, out{0};
    std::atomic<bool> reconfigure{false}; // the instrument was listened to: the feed tells it everything again
    std::atomic<juce::uint32> lastNote{0}; // when a note was last sent to it (it is not listened to unasked while it is played)
    // Measured: written by the audio thread.
    std::atomic<float> peakL{0}, peakR{0}, load{0};
    // Audio thread only.
    struct Event {
      int sample;
      uint8_t status, a, b;
      bool outside;
    };
    rack::Feed feed;
    autoaudio::piano::Piano piano;
    std::vector<juce::MidiBuffer> midi;
    std::vector<int> quiet; // blocks a copy has been silent for; past a few seconds it is not run
    juce::MidiBuffer piece;
    juce::AudioBuffer<float> scratch, sum;
    std::array<Event, 1024> events{};
    int eventCount = 0;
    std::array<float, 16> channelBend{}, channelPan{}, outsideBend{}, outsideRange{};
    std::array<int, 16> rpnMsb{}, rpnLsb{};
    std::array<bool, 16> sustain{};
    std::array<std::array<bool, 128>, 16> outsideOn{}, waiting{};
    float gainL = 0, gainR = 0;
    void copySettings(const Layer &);
    void pianoEvent(const Event &);
  };
  struct Live {
    std::vector<Layer::Ptr> layers;
  };
  struct LayerSink;
  struct Job;
  class Window;
  // Message thread.
  juce::AudioPlayHead &playHead;
  juce::AudioPluginFormatManager formats;
  juce::AudioPluginFormat *vst3 = nullptr;
  std::vector<Layer::Ptr> layers;
  std::map<int, std::unique_ptr<Window>> windows;
  std::map<int, int> serials; // per layer: the newest loading job; an older one that finishes late is dropped
  std::deque<std::shared_ptr<Job>> waiting; // instruments are loaded one after another
  std::shared_ptr<Job> current;
  int epoch = 0;
  juce::var pluginList;
  double rate = 48000;
  int block = 512, changes = 1, loading = 0;
  bool offline = false;
  bool pianoTouched = false; // the user muted or unmuted the piano: it is no longer muted and unmuted for them
  Layer *find(int id);
  int freeId() const;
  void put(Layer::Ptr);
  void equip(Layer &);
  void publish();
  void changed() { ++changes; }
  void load(int id, const juce::String &path, const juce::String &which);
  void create(int id, const juce::PluginDescription &, const juce::MemoryBlock &state, int count, bool listenToIt = false);
  void pump();
  void done(const std::shared_ptr<Job> &);
  juce::String listen(Layer &);
  void listenLater(int id, int serial, int milliseconds, int tries);
  void next(std::shared_ptr<Job>);
  void finish(std::shared_ptr<Job>);
  void fail(int id, const juce::String &why, bool missing = false);
  void rebuild(int id);
  void syncCopies(Layer &);
  void setUp(juce::AudioPluginInstance &);
  void pianoFollows();
  void timerCallback() override;
  static juce::File cacheFile();
  void remember(const juce::String &path, const juce::String &name, const juce::String &maker, bool instrument);
  // What each VST3 file holds, as far as it is known: read from the file's own list of classes
  // (moduleinfo.json), from the file itself in the background (VstKind.cpp), or from loading it.
  struct Known {
    juce::int64 time = 0;
    bool read = false;
    juce::Array<juce::var> classes; // {name, maker, sub}: its instruments
  };
  struct Scan;
  std::map<juce::String, Known> known;
  std::unique_ptr<Scan> scan;
  bool knownLoaded = false;
  int listChanges = 1;
  void loadKnown();
  void saveKnown();
  void takeScanned();
  // Hand-over to the audio thread.
  std::atomic<Live *> incoming{nullptr};
  std::array<std::atomic<Live *>, 16> retired{};
  std::atomic<int> extra{1};
  std::array<std::atomic<int>, 3> more{{{-1}, {-1}, {-1}}};
  std::atomic<float> needed{2};
  // Audio thread.
  Live *active = nullptr;
  int blockSamples = 0;
  JUCE_DECLARE_WEAK_REFERENCEABLE(InstrumentRack)
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentRack)
};
