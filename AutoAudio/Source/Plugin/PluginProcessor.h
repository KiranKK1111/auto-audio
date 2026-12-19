#pragma once
// Auto Mixer / Auto Master processor, product 2.3.0.
// The audio decides by default: every processing value is a committed Plan computed from measured
// audio by Brain.h. A control layer (host parameters = Controls, manual fields and locks, A/B/C
// snapshots, role / style / delivery profile / reference recording) steers that plan into the
// effective settings, which are published to the audio thread as an immutable snapshot.
#include "../Core/Analysis.h"
#include "../Core/Brain.h"
#include "../Core/Dsp.h"
#include "../Session/Session.h"
#include "OfflineMaster.h"
#include <atomic>
#include <cstring>
#include <deque>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>
#include <mutex>
#include <optional>
namespace aa = autoaudio;
struct AudioFrame {
  float inL = 0, inR = 0, outL = 0, outR = 0;
  uint32_t epoch = 0;
};
// Single-producer (audio thread) / single-consumer (worker) ring. Drops instead of blocking.
template <size_t N> class Ring {
  std::array<AudioFrame, N> data{};
  alignas(64) std::atomic<uint32_t> write{0};
  alignas(64) std::atomic<uint32_t> read{0};

public:
  bool push(const AudioFrame &v) {
    auto w = write.load(std::memory_order_relaxed);
    if (w - read.load(std::memory_order_acquire) == N)
      return false;
    data[w & (N - 1)] = v;
    write.store(w + 1, std::memory_order_release);
    return true;
  }
  bool pop(AudioFrame &v) {
    auto r = read.load(std::memory_order_relaxed);
    if (r == write.load(std::memory_order_acquire))
      return false;
    v = data[r & (N - 1)];
    read.store(r + 1, std::memory_order_release);
    return true;
  }
  // A whole block with one look at the reader and one publication: `begin` says how many frames
  // fit, `put` writes them, `end` makes them visible. Per sample this costs a plain store.
  struct Batch {
    uint32_t at = 0, room = 0;
  };
  Batch begin() const {
    const auto w = write.load(std::memory_order_relaxed);
    return {w, uint32_t(N) - (w - read.load(std::memory_order_acquire))};
  }
  bool put(Batch &b, const AudioFrame &v) {
    if (!b.room)
      return false;
    data[b.at & (N - 1)] = v;
    ++b.at;
    --b.room;
    return true;
  }
  void end(const Batch &b) { write.store(b.at, std::memory_order_release); }
  void clear() {
    write.store(0);
    read.store(0);
  }
};
// Versioned immutable snapshot handed from the message thread to the audio thread. Sequence-lock:
// the writer never blocks; the reader retries a bounded number of times and otherwise keeps its
// previous copy. T must be trivially copyable.
template <typename T> class Published {
  static_assert(std::is_trivially_copyable_v<T>);
  alignas(64) std::atomic<uint32_t> sequence{0};
  alignas(64) T value{};

public:
  void write(const T &v) {
    sequence.fetch_add(1, std::memory_order_acq_rel);
    std::memcpy(static_cast<void *>(&value), &v, sizeof(T));
    sequence.fetch_add(1, std::memory_order_release);
  }
  bool read(T &out) const {
    for (int attempt = 0; attempt < 4; ++attempt) {
      const uint32_t begin = sequence.load(std::memory_order_acquire);
      if (begin & 1u)
        continue;
      T copy;
      std::memcpy(static_cast<void *>(&copy), &value, sizeof(T));
      std::atomic_thread_fence(std::memory_order_acquire);
      if (sequence.load(std::memory_order_relaxed) == begin) {
        out = copy;
        return true;
      }
    }
    return false;
  }
};
// Shared between the message thread and the analysis worker.
struct Node {
  std::mutex mutex;
  std::string id = juce::Uuid().toString().toStdString();
  std::string name;
  aa::Features input, output, learn, full; // guarded by mutex
  std::atomic<uint32_t> requested{0}, finished{0};
  std::atomic<bool> learning{false}, resetMeters{false}, offline{false};
  // The input and output meters are only kept while something reads them: the open interface, a
  // pass being verified, the loudness-matched comparison. Otherwise the worker skips them.
  std::atomic<bool> metersWanted{true};
  std::atomic<float> progress{0};
  std::atomic<int64_t> lastAudio{0}, lastActive{0};
  // Live per-channel peaks of the last worker batch (input and output), linear.
  std::atomic<float> inPeakL{0}, inPeakR{0}, outPeakL{0}, outPeakR{0};
  // Complete-file master jobs (command-line / tests; no interface action).
  juce::String fileRequest;
  aa::FileOptions fileOptions;
  bool verifyFile = false;
  std::atomic<bool> fileBusy{false}, fileCancel{false};
  juce::var fileReport;
  std::optional<aa::Plan> filePlan;
  std::string fileMessage;
  // Reference recording analysis (interface action, both products).
  juce::String referenceRequest;
  std::optional<aa::Reference> referenceResult;
  std::string referenceError;
  std::atomic<bool> referenceBusy{false};
};
class PluginProcessor;
class AnalyzerWorker : public juce::Thread {
public:
  AnalyzerWorker(PluginProcessor &p) : juce::Thread("Auto Audio analysis"), owner(p) {}
  void run() override;

private:
  PluginProcessor &owner;
};
// One entry of the decision log (Expert mode).
struct LogEntry {
  int64_t timeMs = 0;
  juce::String kind, text;
};
class PluginProcessor : public juce::AudioProcessor, private juce::Timer {
public:
  explicit PluginProcessor(bool rendererOnly = false);
  ~PluginProcessor() override;
  void prepareToPlay(double, int) override;
  void releaseResources() override;
  void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
  void processBlockBypassed(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
  bool isBusesLayoutSupported(const BusesLayout &) const override;
  static BusesProperties busesFor(); // main stereo in / out, plus a sidechain input on tracks
  juce::AudioProcessorEditor *createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return JucePlugin_Name; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 6; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return "Automatic"; }
  void changeProgramName(int, const juce::String &) override {}
  void getStateInformation(juce::MemoryBlock &) override;
  void setStateInformation(const void *, int) override;
  void updateTrackProperties(const TrackProperties &) override;
  static constexpr bool master = AUTO_MASTER != 0;
  enum class Stage { Idle, Listening, Applied, Stable };
  juce::AudioParameterBool *bypassParam = nullptr;
  std::shared_ptr<Node> node = std::make_shared<Node>();
  Ring<131072> fifo;
  std::atomic<uint64_t> dropped{0};
  double rate = 48000;
  int channels = 2, maxBlock = 512;
  std::atomic<double> displayRate{48000};
  std::atomic<int> displayBlock{512};
  std::atomic<float> cpuLoad{0}; // fraction of the real-time budget used by processBlock
  // Interface bridge (bridgeVersion 4): commands in, one state object out.
  void command(const juce::var &);
  juce::var snapshot();
  // The part of the state that moves with the audio (meters, reductions, progress). The editor
  // sends this many times a second and the full state only when it may have changed.
  juce::var liveSnapshot();
  std::atomic<bool> editorVisible{false}; // an interface is on screen (set by the editor)
  std::atomic<bool> stateDirty{true};     // the full state should be sent again (commands, passes)
  // This instance is fed by another Auto Mixer on the same channel and stands by.
  bool isStandingBy() const { return standby; }
  // Reference recording chosen by the editor (file chooser) or tests.
  void setReferenceFile(const juce::File &);
  juce::File writeReport(bool open); // the result page (HTML); an empty File when it could not be written
  void clearReference();
  // Offline complete-file analysis for Auto Master (tests / command line).
  void startFileJob(const juce::File &, bool verify);
  void configureOffline(const aa::Settings &);
  float limiterPeakReduction() const { return limiterPeakDb.load(); }
  // Interface lifecycle (message thread): when the page reported ready, and its last error.
  std::atomic<int64_t> uiReadyMs{0};
  juce::String uiError;
  void uiLog(const juce::String &line);
  // Introspection for tests.
  const aa::Plan &currentPlan() const { return plan; }
  aa::Settings effectiveSettings() const { return effective; }
  const aa::Controls &currentControls() const { return controls; }
  const aa::Manual &currentManual() const { return manual; }
  int currentSlot() const { return slot; }
  Stage currentStage() const { return stage; }
  bool isHolding() const { return hold; }
  bool hasReference() const { return context.reference.valid; }
  void setTransportForTests(double seconds, bool playing) {
    transportSeconds.store(seconds);
    transportPlaying.store(playing);
    transportSample.store(seconds >= 0 ? int64_t(std::llround(seconds * rate)) : int64_t(-1));
  }
  // Host parameters that make up the Controls. Indices into `params`.
  struct ParamRef {
    const char *id;
    juce::RangedAudioParameter *parameter = nullptr;
  };
  juce::RangedAudioParameter *parameter(const char *id) const;

private:
  Published<aa::Settings> published;
  aa::Settings live{};
  aa::Engine engine;
  aa::PeakLimiter limiter, plainLimiter;
  std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
  juce::AudioBuffer<float> work, dry;
  std::array<aa::Delay, 2> bypassDelay;
  float bypassMix = 0, reserveGain = 1, outputGain = 1, matchGain = 1;
  bool hostBypass = false;
  std::atomic<float> limiterPeakDb{0}, limiterNowDb{0}, compressorDb{0}, expanderDb{0}, riderGainDb{0}, glueDb{0}, deesserDb{0};
  std::atomic<float> keyDb{-100};          // recent sidechain input level, dBFS
  std::atomic<bool> sidechainActive{false}; // the sidechain bus is enabled and carries a signal
  float keyEnvelope = 0;                     // audio-thread sidechain level follower, linear
  // Live interplay (Session.h LiveBus): this track's slot and the followers of its own output.
  int liveSlot = -1;
  autoaudio::Biquad liveVoiceFilter[2], liveLowFilter;
  float liveVoiceEnv = 0, liveLowEnv = 0, livePower = 0;
  // Song map (DSP revision 15): the cell being filled and the section value for the audio thread.
  int mapCell = -1;
  double mapEnergy = 0;
  int64_t mapSamples = 0, sectionCheckedMs = 0;
  std::atomic<float> sectionIntensity{0};
  // Polarity (DSP revision 16): low-band tap for the session and the decision to turn this track over.
  autoaudio::Biquad tapFilter;
  int tapFactor = 32, flipVotes = 0;
  float polarityNow = 1;
  int64_t polarityCheckedMs = 0, alignCheckedMs = 0;
  std::atomic<int64_t> transportSample{-1};
  std::atomic<bool> polarityFlip{false};
  // Alignment (DSP revision 17): a track that arrives early against a related one is delayed.
  std::vector<float> alignLine[2];
  int alignPos = 0, alignFrom = 0, alignTo = 0, alignVotes = 0;
  float alignMix = 1, alignCandidateMs = 0;
  std::atomic<int> alignSamples{0};
  // Two on one channel (product 2.3.0). Audio thread: blocks whose input was, bit for bit, the
  // output of another instance, and blocks that were not. Message thread: what follows from it.
  int feedHits = 0, feedMisses = 0;
  std::atomic<bool> fedByInstance{false};
  std::atomic<bool> onBus{false}; // the instance stands on a group or song bus (rules 18): it takes no part in the session of the tracks
  bool standby = false, followed = false;
  // The tracks of the session, read without copying them (see Registry::summary).
  aa::session::Registry::Summary sessionNow{};
  int stageSent = -1; // stage, hold and standby as the interface last had them
  // Positions of the tracks disagree for a moment whenever the host jumps (a loop, a locate): the
  // session only counts as gone, and its figure only falls, after that has lasted a few seconds.
  double sessionSeenMs = -1.e12, tracksLowerMs = 0;
  int tracksShown = 1;
  uint64_t nameHash = 0;
  // What is published to the session: the full snapshot only when it changed.
  bool registered = false;
  uint32_t publishedVersion = 0;
  int publishedRole = -1;
  bool publishedValid = false;
  std::string publishedName;
  // The session settings last applied, and the analysis version they were made for: the same
  // answer again changes nothing. An analysis refined while a session balance plays waits for the
  // session's answer (`ownPending`) so the balance is never dropped in between.
  aa::Settings sessionSettings{};
  uint32_t sessionBase = 0;
  bool sessionSettingsValid = false, ownPending = false;
  double ownPendingMs = 0;
  // Related-track checks: pairs found unrelated three times running are looked at less often.
  std::array<uint64_t, aa::session::LiveBus::capacity> peerOwner{};
  std::array<uint8_t, aa::session::LiveBus::capacity> peerMisses{};
  uint32_t relationRound = 0;
  // Auto Master: half of its tonal cuts are left to the tracks while Auto Mixer instances play.
  bool delegating = false;
  uint32_t ditherSeed = 22222;
  std::array<std::atomic<float>, 4> dynamicGrDb{};
  std::array<std::atomic<float>, 3> bandGrDb{};
  std::atomic<bool> resetLimiterStats{false};
  AnalyzerWorker worker;
  bool rendererOnly;
  std::atomic<float> hostTempo{0};
  std::atomic<double> transportSeconds{-1};
  std::atomic<bool> transportPlaying{false};
  // Message-thread decision state. `plan` is what the audio decided (after verification);
  // `analysisPlan` is this instance's own analysis result (the base a session balance builds on);
  // `previous` serves Undo; `effective` is plan + controls + manual fields, what actually plays.
  aa::Plan plan, analysisPlan, previous;
  aa::Settings effective{};
  aa::Features analysisFeatures;
  aa::Controls controls{};
  std::array<aa::Controls, 3> slots{};
  int slot = 0;
  aa::Manual manual{};
  // Explicit module locks and bypasses: one bit per entry of aa::groups(). A plain manual tweak
  // is neither; an explicit Auto press re-decides it, while locked and bypassed modules survive.
  uint32_t lockMask = 0, offMask = 0;
  aa::Context context{};
  juce::String uiMode = "simple";
  uint32_t analysisVersion = 0;
  bool hasPrevious = false, hold = false, referencePending = false;
  // Whole-song learning: active seconds already used for the latest decision (1e9 = never refine,
  // e.g. after Undo until a new pass); `listenMode` "whole" waits for the song to end before the
  // first decision, "quick" decides after 20 active seconds and keeps refining.
  double refinedSeconds = 0;
  juce::String listenMode = "whole";
  bool wasPlaying = false, songEnded = false;
  Stage stage = Stage::Idle;
  uint32_t listenEpoch = 0;
  double stageStartMs = 0;
  uint64_t sessionDone = 0, appliedBatch = 0;
  float limiterBudget = 3;
  std::string message, verification;
  std::deque<LogEntry> log;
  std::deque<float> loudnessHistory; // short-term loudness, 4 per second, last 60 s
  int64_t lastHistoryMs = 0;
  std::vector<ParamRef> params;
  juce::RangedAudioParameter *addControl(const char *id, const juce::String &name, float lo, float hi, float def,
                                         const juce::String &unit = {});
  juce::RangedAudioParameter *addChoice(const char *id, const juce::String &name, const juce::StringArray &choices);
  juce::RangedAudioParameter *addToggle(const char *id, const juce::String &name, bool def);
  void readControls();              // host parameters -> controls
  void writeControls(const aa::Controls &); // controls -> host parameters (slot switch, state)
  void timerCallback() override;
  void startListening();
  void stopListening(const std::string &why, bool keepHold);
  // recordUndo: a user-visible pass (own analysis, refinement, session balance, re-decision)
  // becomes the Undo point; verification adjustments belong to the pass and do not.
  void commit(aa::Plan, bool ownAnalysis, bool recordUndo);
  void undo();
  void publishEffective();
  void redecide(const std::string &why); // same measurements, new context (role / style / profile / reference)
  void runVerification(const aa::Features &before, const aa::Features &after);
  void refine(const aa::Features &full);
  void setScope();
  void coordinate(int64_t nowMs);
  void publishSnapshot(int64_t nowMs);
  void applySessionCommand(const aa::session::Command &);
  void relateTracks(int64_t nowMs); // polarity and alignment against the tracks that play along
  void setStage(Stage);
  void note(const juce::String &kind, const juce::String &text);
  aa::Plan decide(const aa::Features &) const;
  juce::ValueTree planToTree(const aa::Plan &, const juce::Identifier &) const;
  static aa::Plan planFromTree(const juce::ValueTree &);
  static aa::Plan legacyPlan(const juce::ValueTree &, int schema);
  juce::ValueTree controlsToTree(const aa::Controls &, const juce::Identifier &) const;
  static aa::Controls controlsFromTree(const juce::ValueTree &);
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
