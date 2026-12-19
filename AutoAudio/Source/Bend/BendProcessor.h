#pragma once
// Auto Compose (product 3.2.0; called Note Bend until 2.4.0): an instrument. It holds one clip of
// notes in named parts (a lead, a bass line, chords), each note with its own pitch line, LFO and
// pressure, slide and pan lines (Core/Bend.h), plays it in time with the host or by itself, and
// makes it sound through its instrument rack (InstrumentRack.h): its own piano, or VST3
// instruments of the user's loaded inside it, several at once. Until 2.6.0 it was an effect that
// only sent MIDI; it still sends the clip to the host as MIDI where the host takes MIDI from an
// instrument, and hands the clip over as a MIDI file to be dropped on a track.
//
// The clip is one JSON document. The page edits it and sends it whole; the processor keeps the
// text for the project and hands the audio thread a parsed copy without locking. One clip feeds
// two players: one sends the host what the clip says (one channel and the pitch wheel, or MPE);
// the other always plays one channel per note, which is what the rack hears.
#include "../Core/Bend.h"
#include "InstrumentRack.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
namespace bend = autoaudio::bend;
class BendProcessor : public juce::AudioProcessor, private juce::Timer {
public:
  BendProcessor();
  ~BendProcessor() override;
  void prepareToPlay(double, int) override;
  void releaseResources() override {}
  void setNonRealtime(bool) noexcept override;
  void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
  bool isBusesLayoutSupported(const BusesLayout &) const override;
  juce::AudioProcessorEditor *createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "Auto Compose"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return true; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 4; } // a piano note that is let go at the end rings on
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return "Clip"; }
  void changeProgramName(int, const juce::String &) override {}
  void getStateInformation(juce::MemoryBlock &) override;
  void setStateInformation(const void *, int) override;
  // Bridge: commands in, a small state out; the clip text travels when the page needs it.
  void command(const juce::var &);
  juce::var snapshot(bool withClip);
  int clipRevision() const { return revision; } // rises when the processor itself replaced the clip
  const juce::String &clipText() const { return text; }
  void setClipText(const juce::String &json, bool fromPage);
  // What of the clip a MIDI file holds: everything that plays, one part, or some notes.
  struct Pick {
    int part = 0;         // the id of a part; 0: all of them
    std::vector<int> ids; // note ids; empty: every note
    bool asDrawn = false; // every note as it stands in the roll: glides are not joined into one note (files, 3.2.2)
    bool whole() const { return part == 0 && ids.empty(); }
  };
  struct Settings {
    double tempo = 120;
    bool thru = true, metronome = false;
    int sigNum = 4, sigDen = 4; // the time signature of the clip (one for all of it)
    double bar = 4;             // beats (quarter notes) to a bar
  };
  juce::File exportMidi(bool reveal, const Pick &pick = {});
  bool importMidi(const juce::File &);
  // The clip as the players hear it: the parts that play laid out on one timeline, a part that
  // repeats written out as often as it fits, every note with the instruments it is routed to.
  static bool parse(const juce::String &json, bend::Clip &clip, Settings &settings, const Pick *pick = nullptr);
  static bool parse(const juce::String &json, bend::Clip &clip, double &tempo, bool &thru, bool &audition);
  static juce::String defaultClip();
  // Progressions the user saved by name: one small JSON file of the user's, shared by every
  // instance and every project. The page owns its content; the processor only keeps the text.
  static juce::File &libraryFile();
  static juce::String readLibrary();
  // What the user set for the page itself (its size, its keys, scales and chords of their own):
  // one more small JSON file of the user's, kept the same way.
  static juce::File &settingsFile();
  static juce::String readSettings();
  std::atomic<int64_t> uiReadyMs{0};
  juce::String uiError;
  juce::AudioParameterBool *enabled = nullptr;
  juce::AudioParameterFloat *volume = nullptr;
  InstrumentRack &instruments() { return rack; }
  // For tests: the playback position the processor would report.
  double positionForTests() const { return beatNow.load(); }

private:
  // What the instruments in the rack are told about time: the host's transport, or the clip's own.
  struct Head : juce::AudioPlayHead {
    std::atomic<double> ppq{0}, bpm{120};
    std::atomic<bool> playing{false};
    std::atomic<int64_t> samples{0};
    std::atomic<int> sigNum{4}, sigDen{4};
    juce::Optional<PositionInfo> getPosition() const override {
      PositionInfo info;
      info.setPpqPosition(ppq.load(std::memory_order_relaxed));
      info.setBpm(bpm.load(std::memory_order_relaxed));
      info.setIsPlaying(playing.load(std::memory_order_relaxed));
      info.setTimeInSamples(samples.load(std::memory_order_relaxed));
      info.setTimeSignature(TimeSignature{sigNum.load(std::memory_order_relaxed), sigDen.load(std::memory_order_relaxed)});
      return info;
    }
  };
  void timerCallback() override;
  static BusesProperties outputs();
  void publish(std::unique_ptr<bend::Clip>);
  // Message thread.
  juce::String text;
  int revision = 1;
  juce::String message;
  bool pluginsAsked = false;
  int pluginsSent = -1;
  Head head;
  InstrumentRack rack{head};
  juce::CriticalSection rackStateLock;
  std::unique_ptr<juce::XmlElement> rackState; // the rack as last saved, for a host that saves from another thread
  int rackStateRevision = 0, rackStateDue = 0;
  // Hand-over to the audio thread: the newest clip waits in `incoming`; clips the audio thread has
  // put aside wait in `retired` until the timer deletes them.
  std::atomic<bend::Clip *> incoming{nullptr};
  std::array<std::atomic<bend::Clip *>, 32> retired{};
  // Audio thread.
  bend::Clip *active = nullptr;
  bend::Clip silent;
  bend::Player player, rackPlayer;
  juce::MidiBuffer out;
  double rate = 48000, internalBeat = 0;
  int previewLeft = 0, previewChannel = 0;
  std::array<int, 6> previewSounding{{-1, -1, -1, -1, -1, -1}};
  void endPreview(int sample) {
    for (auto &p : previewSounding) {
      if (p >= 0) {
        out.addEvent(juce::MidiMessage::noteOff(previewChannel + 1, p), sample);
        rack.live(sample, 0x80, uint8_t(p), 0);
      }
      p = -1;
    }
    previewLeft = 0;
  }
  // What the page lets be heard while the clip does not play: a note whose bend is being pulled,
  // or the notes under the Listen tool, each at the pitch it has there (eight at most).
  std::array<int, 8> audKey{{-1, -1, -1, -1, -1, -1, -1, -1}}, audBend{};
  uint64_t audWanted = 0;
  int audLeft = 0, audChannel = 0, audReset = 0;
  bool audSingle = true;
  float lastGain = 1;
  double clickPhase = 0, clickHz = 1000;
  float clickLevel = 0;
  // Shared.
  std::atomic<bool> internalPlay{false}, thruOn{true}, metronomeOn{false};
  // The clip's own transport: held where it is (`paused`), where Play starts (`startBeat`), and a
  // place it is sent to (`seekTo`, -1: none).
  std::atomic<bool> paused{false}, pausedNow{false};
  std::atomic<double> startBeat{0}, seekTo{-1};
  std::atomic<int> sigNum{4}, sigDen{4};
  std::atomic<uint64_t> listenKeys{0}; // up to eight pitches, each as pitch + 1 in a byte
  std::array<std::atomic<float>, 8> listenOffsets{};
  // A stretch of the clip that the plugin's own transport repeats (`loopTo` not after `loopFrom`: none).
  std::atomic<double> loopFrom{0}, loopTo{0};
  std::atomic<int64_t> previewNotes{0}; // up to six pitches, each as pitch + 1 in a byte
  std::atomic<bool> panic{false}; // Esc on the page: every note off, on every channel
  std::atomic<double> fallbackTempo{120}, beatNow{-1}, bpmNow{120};
  std::atomic<bool> playingNow{false}, hostNow{false};
  std::atomic<int> soundingNow{0};
  std::atomic<float> outPeak{0};
  JUCE_DECLARE_WEAK_REFERENCEABLE(BendProcessor)
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BendProcessor)
};
