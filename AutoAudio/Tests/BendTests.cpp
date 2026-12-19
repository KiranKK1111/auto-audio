// Auto Compose processor tests (no DAW): the clip arrives as JSON, the processor plays it in time with
// a host transport, with its own transport and not at all; pitch bend precedes the note it belongs
// to; MIDI passes through; the clip is saved and restored; a MIDI file is written and read back.
// From 3.0.0 the plugin is an instrument: its own piano sounds, the parts of a clip can be muted,
// repeated and routed, the rack mixes its layers, and a VST3 instrument is loaded inside the
// plugin, played, copied for per-note bends, saved with the project and restored (the instrument
// used for that is the Auto Compose bundle this build has just made).
#include "../Source/Bend/BendProcessor.h"
#include <iostream>
#include <map>
#include <stdexcept>
#if JUCE_WINDOWS
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
static int checks = 0;
static void require(bool pass, const char *message) {
  ++checks;
  if (!pass)
    throw std::runtime_error(message);
}
struct Head : juce::AudioPlayHead {
  double ppq = 0, bpm = 120;
  bool playing = false;
  juce::Optional<PositionInfo> getPosition() const override {
    PositionInfo info;
    info.setPpqPosition(ppq);
    info.setBpm(bpm);
    info.setIsPlaying(playing);
    return info;
  }
};
struct Heard {
  std::vector<std::pair<int64_t, juce::MidiMessage>> events;
  int count(std::function<bool(const juce::MidiMessage &)> match) const {
    int n = 0;
    for (auto &e : events)
      n += match(e.second);
    return n;
  }
};
// Runs `beats` of host time through the processor in blocks of 256 samples.
static Heard run(BendProcessor &p, Head &head, double beats, const juce::MidiBuffer *input = nullptr, float *level = nullptr) {
  Heard heard;
  juce::AudioBuffer<float> audio(2, 256);
  const double perBlock = 256 * head.bpm / 60 / 48000;
  int64_t sample = 0;
  for (double done = 0; done < beats; done += perBlock) {
    audio.clear();
    juce::MidiBuffer midi;
    if (input && done == 0)
      midi = *input;
    p.processBlock(audio, midi);
    for (const auto meta : midi)
      heard.events.push_back({sample + meta.samplePosition, meta.getMessage()});
    if (level)
      *level = std::max(*level, audio.getMagnitude(0, 256));
    if (head.playing)
      head.ppq += perBlock;
    sample += 256;
    juce::Timer::callPendingTimersSynchronously();
  }
  return heard;
}
// Lets the message thread run what was posted to it (an instrument is loaded there, step by step).
static void pump(int milliseconds) {
  const auto until = juce::Time::getMillisecondCounter() + juce::uint32(milliseconds);
  do {
#if JUCE_WINDOWS
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
#endif
    juce::Timer::callPendingTimersSynchronously();
    juce::Thread::sleep(5);
  } while (juce::Time::getMillisecondCounter() < until);
}
static bool settle(BendProcessor &p, int seconds = 60) {
  for (int i = 0; i < seconds * 20; ++i) {
    pump(50);
    if (!p.instruments().busy())
      return true;
  }
  return false;
}
static juce::var layerOf(BendProcessor &p, int id) {
  const juce::var rack = p.snapshot(false)["rack"];
  if (auto *list = rack.getArray())
    for (auto &l : *list)
      if (int(l["id"]) == id)
        return l;
  return {};
}
static void rackSet(BendProcessor &p, int id, const char *key, const juce::var &value) {
  auto *d = new juce::DynamicObject();
  d->setProperty("type", "rack");
  d->setProperty("op", "set");
  d->setProperty("id", id);
  d->setProperty("key", key);
  d->setProperty("value", value);
  p.command(juce::var(d));
}
static void send(BendProcessor &p, const char *type, const juce::String &key = {}, const juce::var &value = {}) {
  auto *d = new juce::DynamicObject();
  d->setProperty("type", type);
  if (key.isNotEmpty())
    d->setProperty(key, value);
  p.command(juce::var(d));
}
// `AutoComposeIntegrationTests --host <file.vst3> [more files]`: loads each file as a layer of the
// rack, plays a short phrase through it and prints what happened (`--host-window` also opens and
// closes the instrument's own window). For trying the instruments that
// are installed on a computer; it is not part of the test run.
static int tryInstruments(const juce::StringArray &files, bool wantWindow) {
  auto processor = std::make_unique<BendProcessor>();
  auto &p = *processor;
  Head head;
  p.setPlayHead(&head);
  p.prepareToPlay(48000, 256);
  send(p, "clip", "json", R"({"length":4,"tempo":120,"notes":[{"id":1,"s":0,"l":1,"p":60,"v":0.9,"bend":[{"t":0.5,"v":2}]},{"id":2,"s":1,"l":1,"p":64,"v":0.9},{"id":3,"s":2,"l":2,"p":67,"v":0.9}]})");
  const int piano = int(p.snapshot(false)["rack"][0]["id"]);
  rackSet(p, piano, "mute", true);
  int failed = 0;
  for (auto &path : files) {
    const auto started = juce::Time::getMillisecondCounter();
    const int id = p.instruments().addPlugin(path);
    const bool done = settle(p, 120);
    const juce::var layer = layerOf(p, id);
    const auto loaded = juce::Time::getMillisecondCounter() - started;
    float level = 0, later = 0;
    if (layer["status"].toString() == "ready") {
      send(p, "play", "value", true);
      run(p, head, 4, nullptr, &level);
      send(p, "play", "value", false);
      run(p, head, 2);
      if (level < 1.e-4f) {
        // Silent at once: an instrument may still be reading its sounds. Eight seconds later, in
        // real time (blocks a hundredth of a second apart), the phrase is played again.
        if (wantWindow) { // some instruments finish starting only once their window has been shown
          p.instruments().openEditor(id);
          pump(3000);
          p.instruments().closeEditors();
          pump(300);
        }
        for (int i = 0; i < 800; ++i) {
          run(p, head, .02);
          pump(5);
        }
        send(p, "play", "value", true);
        for (int i = 0; i < 200; ++i) {
          run(p, head, .02, nullptr, &later);
          pump(5);
        }
        send(p, "play", "value", false);
        run(p, head, 2);
      }
    }
    // Its own window: opened as a host opens it, left on the screen for a moment, closed again.
    bool opened = false;
    if (layer["status"].toString() == "ready" && wantWindow) {
      p.instruments().openEditor(id);
      pump(1500);
      opened = bool(layerOf(p, id)["open"]);
      p.instruments().closeEditors();
      pump(300);
    }
    // Left alone for a while, an instrument that gave no answer is listened to again by itself.
    juce::String asked;
    if (layer["status"].toString() == "ready") {
      if (layer["mpe"].toString() == "unknown")
        pump(7000);
      asked = "by itself " + layerOf(p, id)["mpe"].toString() + ", on request ";
      p.instruments().probe(id);
      asked += layerOf(p, id)["mpe"].toString() + (layerOf(p, id)["mpe"].toString() == "range" ? " " + layerOf(p, id)["mpeRange"].toString() : juce::String());
      float after = 0;
      send(p, "play", "value", true);
      run(p, head, 2, nullptr, &after);
      send(p, "play", "value", false);
      run(p, head, 2);
      asked += " (plays on at " + juce::String(after, 3) + ")";
    }
    juce::MemoryBlock state;
    p.getStateInformation(state);
    std::cout << (wantWindow ? (opened ? "[window opened and closed] " : "[NO WINDOW] ") : "") << juce::File(path).getFileName() << ": " << layer["status"].toString() << (done ? "" : " (still loading after two minutes)") << ", name \"" << layer["name"].toString() << "\", maker \"" << layer["maker"].toString() << "\", loaded in " << loaded
              << " ms, peak " << juce::String(level, 4) << (level < 1.e-4f ? " at once and " + juce::String(later, 4) + " after eight seconds" : juce::String()) << ", load " << juce::String(double(layerOf(p, id)["load"]) * 100, 1) << " %, project state " << state.getSize() / 1024 << " kB"
              << ", bends note by note (listened to): " << (layer["mpe"].toString().isEmpty() ? juce::String("not asked") : layer["mpe"].toString()) << ", asked again later: " << asked << ", played by " << layer["bend"].toString() << ", wheel range heard " << (int(layer["wheel"]) == 0 ? juce::String("as told") : int(layer["wheel"]) < 0 ? juce::String("unknown") : juce::String(int(layer["wheel"])) + " st (its own)") << ", range used " << (bool(layer["autoRange"]) ? "auto" : "fixed") << ", memory about "
              << juce::String(double(layerOf(p, id)["memory"]), 0) << " MB" << (layer["error"].toString().isNotEmpty() ? ", " + layer["error"].toString() : juce::String()) << std::endl;
    failed += layer["status"].toString() != "ready";
    p.instruments().remove(id);
    pump(300);
  }
  p.setPlayHead(nullptr);
  processor.reset();
  pump(200);
  return failed;
}
// `AutoComposeIntegrationTests --list`: the instruments the rack offers on this computer, once
// every file has been read (the first time that takes as long as loading each plugin's library).
static int listInstruments() {
  auto processor = std::make_unique<BendProcessor>();
  const auto started = juce::Time::getMillisecondCounter();
  juce::var list = processor->instruments().plugins(true);
  int waited = 0;
  while (processor->instruments().scanning() > 0 && waited < 600) {
    pump(500);
    ++waited;
  }
  pump(300);
  list = processor->instruments().plugins(false);
  std::cout << list.size() << " instruments, read in " << (juce::Time::getMillisecondCounter() - started) << " ms" << (processor->instruments().scanning() > 0 ? " (some files are still being read)" : "") << "\n";
  for (auto &entry : *list.getArray())
    std::cout << "  " << entry["name"].toString() << " | " << entry["maker"].toString() << " | " << entry["sub"].toString() << " | " << entry["types"].toString() << " | v" << entry["version"].toString() << " | " << entry["file"].toString() << " | " << juce::Time(juce::int64(double(entry["date"]))).formatted("%d %b %Y") << "\n";
  processor.reset();
  pump(200);
  return 0;
}
// `AutoComposeIntegrationTests --host-together <a.vst3> <b.vst3> ...`: loads the files as layers of
// one rack and plays a phrase through each alone and through all of them at once.
static int tryTogether(const juce::StringArray &files) {
  auto processor = std::make_unique<BendProcessor>();
  auto &p = *processor;
  Head head;
  p.setPlayHead(&head);
  p.prepareToPlay(48000, 256);
  send(p, "clip", "json", R"({"length":4,"tempo":120,"notes":[{"id":1,"s":0,"l":1,"p":60,"v":0.9},{"id":2,"s":1,"l":1,"p":64,"v":0.9},{"id":3,"s":2,"l":2,"p":67,"v":0.9}]})");
  rackSet(p, int(p.snapshot(false)["rack"][0]["id"]), "mute", true);
  std::vector<int> ids;
  for (auto &path : files)
    ids.push_back(p.instruments().addPlugin(path));
  settle(p, 120);
  const auto phrase = [&] {
    float level = 0;
    send(p, "play", "value", true);
    for (int i = 0; i < 200; ++i) {
      run(p, head, .02, nullptr, &level);
      pump(2);
    }
    send(p, "play", "value", false);
    for (int i = 0; i < 100; ++i) {
      run(p, head, .02);
      pump(2);
    }
    return level;
  };
  int ready = 0;
  for (int id : ids)
    ready += layerOf(p, id)["status"].toString() == "ready";
  std::cout << ready << " of " << ids.size() << " instruments ready in one rack" << std::endl;
  phrase(); // the first notes wake the instruments
  for (size_t i = 0; i < ids.size(); ++i) {
    for (size_t k = 0; k < ids.size(); ++k)
      rackSet(p, ids[k], "solo", k == i);
    std::cout << "  alone: " << layerOf(p, ids[i])["name"].toString() << " peak " << juce::String(phrase(), 4) << std::endl;
  }
  for (int id : ids)
    rackSet(p, id, "solo", false);
  std::cout << "  together: peak " << juce::String(phrase(), 4) << std::endl;
  juce::MemoryBlock state;
  p.getStateInformation(state);
  std::cout << "  project state with all of them: " << state.getSize() / 1024 << " kB" << std::endl;
  p.setPlayHead(nullptr);
  processor.reset();
  pump(300);
  return ready == int(ids.size()) ? 0 : 1;
}
int main(int argc, char **argv) {
  juce::ScopedJuceInitialiser_GUI gui;
  if (argc > 1 && juce::String(argv[1]) == "--list")
    return listInstruments();
  if (argc > 3 && juce::String(argv[1]) == "--host-together") {
    juce::StringArray files;
    for (int i = 2; i < argc; ++i)
      files.add(argv[i]);
    return tryTogether(files);
  }
  if (argc > 2 && (juce::String(argv[1]) == "--host" || juce::String(argv[1]) == "--host-window")) {
    juce::StringArray files;
    for (int i = 2; i < argc; ++i)
      files.add(argv[i]);
    return tryInstruments(files, juce::String(argv[1]) == "--host-window");
  }
  juce::ignoreUnused(argc, argv);
  try {
    const juce::String clip = R"({"v":1,"length":4,"loop":true,"mode":"single","range":2,"sendRange":true,"channel":3,"thru":true,"audition":false,"tempo":90,
      "notes":[{"id":1,"s":1,"l":1,"p":64,"v":0.5,"bend":[{"t":0,"v":-2},{"t":0.5,"v":0,"sm":true}],"vib":{"d":40,"r":6,"delay":0.5,"fade":0.1}},
               {"id":2,"s":2.5,"l":1,"p":67,"v":1}]})";
    {
      bend::Clip parsed;
      double tempo = 0;
      bool thru = false, audition = true;
      require(BendProcessor::parse(clip, parsed, tempo, thru, audition) && parsed.notes.size() == 2 && parsed.length == 4 && parsed.channel == 3 && tempo == 90 && thru && !audition &&
                  parsed.notes[0].bend.size() == 2 && parsed.notes[0].bend[1].smooth && parsed.notes[0].vib.depth == 40,
              "The clip is read from its JSON");
      require(!BendProcessor::parse("not json", parsed, tempo, thru, audition) && BendProcessor::parse(BendProcessor::defaultClip(), parsed, tempo, thru, audition) && parsed.notes.empty(),
              "Text that is not a clip is refused; the starting clip is empty");
      const juce::String wild = R"({"length":-5,"range":900,"channel":99,"notes":[{"s":-3,"l":0,"p":300,"v":7,"bend":[{"t":50,"v":500}]}]})";
      require(BendProcessor::parse(wild, parsed, tempo, thru, audition) && parsed.length >= 1 && parsed.range <= 96 && parsed.channel == 16 && parsed.notes[0].start == 0 &&
                  parsed.notes[0].length > 0 && parsed.notes[0].pitch == 127 && parsed.notes[0].velocity == 1 && parsed.notes[0].bend[0].v == 96 &&
                  parsed.notes[0].bend[0].t <= parsed.notes[0].length,
              "Values out of range are brought into range");
    }
    auto processor = std::make_unique<BendProcessor>();
    auto &p = *processor;
    Head head;
    p.setPlayHead(&head);
    p.prepareToPlay(48000, 256);
    require(p.acceptsMidi() && p.producesMidi() && !p.isMidiEffect() && p.getLatencySamples() == 0 && p.getParameters().size() == 2 && p.getTotalNumInputChannels() == 0 && p.getTotalNumOutputChannels() == 2,
            "An instrument: MIDI in and out, a stereo output and no input, no latency, a switch and a volume");
    // Stopped: nothing is sent.
    send(p, "clip", "json", clip);
    require(run(p, head, 2).events.empty(), "Nothing plays while the host is stopped");
    // Playing with the host: one round of the clip.
    head.playing = true;
    const Heard round = run(p, head, 4);
    const auto isOn = [](const juce::MidiMessage &m) { return m.isNoteOn(); };
    const auto isOff = [](const juce::MidiMessage &m) { return m.isNoteOff(); };
    require(round.count(isOn) == 2 && round.count(isOff) == 2, "Both notes of the clip play once in a round");
    int64_t firstOn = -1, bendBefore = -1;
    int lowest = 16383, bends = 0, channel = -1, rangeSet = -1;
    bool wobble = false;
    int previous = -1;
    for (auto &[at, m] : round.events) {
      if (m.isController() && m.getControllerNumber() == 6)
        rangeSet = m.getControllerValue();
      if (m.isPitchWheel()) {
        ++bends;
        lowest = std::min(lowest, m.getPitchWheelValue());
        if (firstOn < 0)
          bendBefore = at;
        if (firstOn >= 0 && previous > 8192 && m.getPitchWheelValue() < previous)
          wobble = true; // above the note and falling again: the vibrato
        previous = m.getPitchWheelValue();
      }
      if (m.isNoteOn() && firstOn < 0) {
        firstOn = at;
        channel = m.getChannel();
        require(m.getNoteNumber() == 64 && std::abs(m.getVelocity() - 64) <= 1, "The first note carries its pitch and velocity");
      }
    }
    require(channel == 3 && rangeSet == 2, "Notes go out on the clip's channel, after the bend range");
    require(std::abs(double(firstOn) - 1 * 60 / 120. * 48000) < 4 && bendBefore >= 0 && bendBefore <= firstOn && lowest == 0, "The note starts on its beat, two semitones down: the bend goes first");
    require(bends > 100 && wobble, "The line rises to the note and the vibrato swings around it");
    // The second round repeats the clip; stopping ends what sounds and centres the bend.
    const Heard second = run(p, head, 3);
    require(second.count(isOn) == 2, "The clip loops with the host's beats");
    head.playing = false;
    const Heard stopped = run(p, head, .5);
    require(stopped.count(isOn) == 0 && stopped.count(isOff) >= 1, "Stopping the host ends the note that sounds");
    // MIDI that comes in passes through, in time.
    juce::MidiBuffer keys;
    keys.addEvent(juce::MidiMessage::noteOn(1, 50, juce::uint8(100)), 17);
    const Heard through = run(p, head, .1, &keys);
    require(through.events.size() == 1 && through.events[0].first == 17 && through.events[0].second.getNoteNumber() == 50, "Incoming MIDI passes through untouched");
    // The plugin's own transport, at the clip's tempo when the host gives none; its own piano sounds.
    send(p, "play", "value", true);
    float level = 0;
    const Heard own = run(p, head, 4, nullptr, &level);
    require(own.count(isOn) == 2 && level > .01f && level < .6f, "The plugin's own transport plays the clip, and the piano makes it heard with no other instrument");
    send(p, "play", "value", false);
    run(p, head, 6);
    level = 0;
    run(p, head, .5, nullptr, &level);
    require(level < 1.e-4f, "Stopped, the piano falls silent");
    juce::String loud = clip.replace("\"audition\":false", "\"audition\":true"); // a field of clips written before 3.0.0: read, and nothing more
    send(p, "clip", "json", loud);
    // A key played into the plugin sounds on the piano, with or without the transport.
    {
      juce::MidiBuffer played;
      played.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(100)), 0);
      level = 0;
      run(p, head, .2, &played, &level);
      require(level > .01f, "A key played into the plugin sounds on the piano");
      juce::MidiBuffer let;
      let.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
      run(p, head, 3, &let);
      level = 0;
      run(p, head, .2, nullptr, &level);
      require(level < 1.e-4f, "Letting the key go ends it");
    }
    // The rack as the page sees it: one layer, the piano; its level, its mute, the plugin's volume.
    {
      const juce::var rack = p.snapshot(false)["rack"];
      require(rack.isArray() && rack.size() == 1 && rack[0]["kind"].toString() == "piano" && rack[0]["status"].toString() == "ready" && !bool(rack[0]["mute"]) && bool(p.snapshot(false)["instrument"]),
              "A new instance has one instrument in its rack: the piano");
      const int piano = int(rack[0]["id"]);
      const auto loudness = [&] {
        send(p, "play", "value", true);
        float l = 0;
        run(p, head, 2, nullptr, &l);
        send(p, "play", "value", false);
        run(p, head, 6);
        return l;
      };
      const float full = loudness();
      require(double(layerOf(p, piano)["peakL"]) >= 0 && full > .01f, "The layer reports its level");
      rackSet(p, piano, "gain", -12);
      const float lower = loudness();
      require(lower > full * .2f && lower < full * .32f, "The layer's level is in decibels");
      rackSet(p, piano, "gain", 0);
      rackSet(p, piano, "pan", 1);
      {
        send(p, "play", "value", true);
        juce::AudioBuffer<float> audio(2, 256);
        float left = 0, right = 0;
        for (int i = 0; i < 400; ++i) {
          audio.clear();
          juce::MidiBuffer none;
          p.processBlock(audio, none);
          left = std::max(left, audio.getMagnitude(0, 0, 256));
          right = std::max(right, audio.getMagnitude(1, 0, 256));
        }
        send(p, "play", "value", false);
        run(p, head, 6);
        require(right > .01f && left < right * .05f, "Pan moves the layer to one side");
      }
      rackSet(p, piano, "pan", 0);
      rackSet(p, piano, "mute", true);
      require(loudness() < 1.e-4f && bool(layerOf(p, piano)["mute"]), "A muted layer is silent");
      rackSet(p, piano, "mute", false);
      p.volume->setValueNotifyingHost(p.volume->convertTo0to1(-20));
      const float turned = loudness();
      require(turned > full * .07f && turned < full * .14f && std::abs(double(p.snapshot(false)["volume"]) + 20) < .2, "The plugin's volume is a host parameter in decibels");
      send(p, "volume", "value", 0);
      require(std::abs(p.volume->get()) < .01f, "The page sets the same volume");
      rackSet(p, piano, "lo", 70);
      require(loudness() < 1.e-4f, "A layer plays only the keys it is given");
      rackSet(p, piano, "lo", 0);
      rackSet(p, piano, "vlo", 100);
      send(p, "play", "value", true);
      float soft = 0;
      run(p, head, 2, nullptr, &soft); // the first note (velocity 64) is left out; the second starts at beat 2.5
      send(p, "play", "value", false);
      run(p, head, 6);
      require(soft < 1.e-4f, "and only the velocities");
      rackSet(p, piano, "vlo", 1);
    }
    // The metronome of the plugin's own transport.
    {
      send(p, "clip", "json", R"({"length":4,"tempo":120,"metro":true,"notes":[]})");
      send(p, "play", "value", true);
      float tick = 0;
      run(p, head, 1, nullptr, &tick);
      send(p, "play", "value", false);
      run(p, head, .5);
      require(tick > .1f && tick < .4f, "The metronome ticks on the beats of the plugin's own transport");
      head.playing = true;
      tick = 0;
      run(p, head, 1, nullptr, &tick);
      head.playing = false;
      run(p, head, .2);
      require(tick < 1.e-4f, "It leaves the host's transport alone");
      send(p, "clip", "json", loud);
    }
    // The switch: off means the clip does not play.
    p.enabled->setValueNotifyingHost(0);
    head.playing = true;
    require(run(p, head, 4).count(isOn) == 0, "Switched off, the clip is silent");
    p.enabled->setValueNotifyingHost(1);
    head.playing = false;
    run(p, head, .2);
    // A key of the page's piano.
    send(p, "preview", "pitch", 72);
    const Heard key = run(p, head, 1);
    require(key.count(isOn) == 1 && key.count(isOff) == 1 && key.events[0].second.getNoteNumber() == 72, "A key of the page's piano sounds one short note");
    // A chord from the page's chord tools: its notes sound together, briefly.
    send(p, "preview", "pitches", juce::var(juce::Array<juce::var>{60, 64, 67}));
    const Heard chord = run(p, head, 2);
    require(chord.count(isOn) == 3 && chord.count(isOff) == 3, "A chord of the page sounds its three notes together and lets them go");
    // What the page writes since 2.6.0: curve handles, slide and pan lines, the LFO's shape, end and depth points.
    {
      bend::Clip c;
      double tempo = 0;
      bool thru = false, audition = false;
      const bool read = BendProcessor::parse(
          R"({"length":4,"prog":{"len":4,"bass":true,"degs":[0,4]},"notes":[{"id":1,"s":0,"l":2,"p":60,"ch":true,"bend":[{"t":0,"v":0,"o":[0.5,1]},{"t":2,"v":2,"i":[-0.5,-1]}],"press":[],"slide":[{"t":0,"v":0.25}],"pan":[{"t":1,"v":1}],"vib":{"d":300,"r":4,"sync":true,"shape":3,"end":1.5,"env":[{"t":0,"v":0},{"t":1,"v":1}]}}]})",
          c, tempo, thru, audition);
      require(read && c.notes.size() == 1, "A clip with curve handles, slide, pan and a progression is read");
      const auto &n = c.notes[0];
      require(n.bend.size() == 2 && n.bend[0].hasOut && !n.bend[0].hasIn && n.bend[0].outT == .5f && n.bend[0].outV == 1 && n.bend[1].hasIn && n.bend[1].inT == -.5f && n.bend[1].inV == -1, "Curve handles are read as they were written");
      require(n.slide.size() == 1 && n.slide[0].v == .25f && n.pan.size() == 1 && n.pan[0].v == 1 && n.pressure.empty(), "Slide and pan lines are read");
      require(n.vib.depth == 300 && n.vib.shape == 3 && n.vib.end == 1.5f && n.vib.env.size() == 2 && n.vib.sync, "The LFO keeps its depth beyond a semitone, its shape, its end and its depth points");
    }
    // Saved progressions: the page's list is kept in a file and handed back with the clip.
    {
      const juce::File usual = BendProcessor::libraryFile();
      BendProcessor::libraryFile() = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("auto-compose-library-test.json");
      BendProcessor::libraryFile().deleteFile();
      require(p.snapshot(true)["library"].toString().isEmpty(), "With nothing saved the page is handed an empty library");
      const juce::String list = R"([{"name":"Sukoon chorus","key":2,"prog":{"len":4,"bass":true,"rich":true,"at":0,"chords":[{"r":2,"q":"maj7"},{"r":10,"q":"maj7"}]}}])";
      send(p, "library", "json", list);
      require(BendProcessor::libraryFile().existsAsFile() && p.snapshot(true)["library"].toString() == list && p.snapshot(false)["library"].isVoid(), "Saved progressions are written to the user's file and come back with the clip");
      send(p, "library", "json", "not a list");
      require(BendProcessor::readLibrary() == list, "A text that is not a list does not replace what was saved");
      BendProcessor::libraryFile().deleteFile();
      BendProcessor::libraryFile() = usual;
    }
    // Esc on the page: everything that sounds ends, and the instrument is told all notes off.
    head.playing = true;
    head.ppq = 1;
    run(p, head, .25);
    send(p, "panic");
    const Heard quiet = run(p, head, .02);
    require(quiet.count(isOff) >= 1 && quiet.count([](const juce::MidiMessage &m) { return m.isAllNotesOff(); }) == 16, "Esc ends the note that sounds and sends all notes off on every channel");
    head.playing = false;
    run(p, head, .2);
    // Saved with the project.
    juce::MemoryBlock state;
    p.getStateInformation(state);
    auto restored = std::make_unique<BendProcessor>();
    const int before = restored->clipRevision();
    restored->setStateInformation(state.getData(), int(state.getSize()));
    require(restored->clipText() == loud && restored->clipRevision() > before, "The clip is saved with the project and handed to the page again");
    restored->setStateInformation("junk", 4);
    require(restored->clipText() == loud, "Unreadable state leaves the clip alone");
    // The MIDI file: written, and its notes read back.
    const juce::File file = p.exportMidi(false);
    require(file.existsAsFile(), "The clip is written as a MIDI file");
    {
      juce::FileInputStream in(file);
      juce::MidiFile midi;
      require(midi.readFrom(in) && midi.getTimeFormat() == 960 && midi.getNumTracks() == 1, "It is a standard MIDI file at 960 ticks a quarter note");
      int notes = 0, wheel = 0;
      double firstNote = -1, firstWheel = -1;
      for (int i = 0; i < midi.getTrack(0)->getNumEvents(); ++i) {
        const auto &m = midi.getTrack(0)->getEventPointer(i)->message;
        if (m.isNoteOn()) {
          ++notes;
          if (firstNote < 0)
            firstNote = m.getTimeStamp();
        }
        if (m.isPitchWheel()) {
          ++wheel;
          if (firstWheel < 0)
            firstWheel = m.getTimeStamp();
        }
      }
      require(notes == 2 && wheel > 50 && std::abs(firstNote - 960) < 2 && firstWheel <= firstNote, "It holds the notes and their bends, in time");
    }
    auto reader = std::make_unique<BendProcessor>();
    require(reader->importMidi(file) && reader->clipText().contains("\"notes\""), "A MIDI file is read");
    {
      bend::Clip parsed;
      double tempo;
      bool a, b;
      require(BendProcessor::parse(reader->clipText(), parsed, tempo, a, b) && parsed.notes.size() == 2 && parsed.notes[0].pitch == 64 && std::abs(parsed.notes[0].start - 1) < .01 &&
                  std::abs(parsed.notes[1].length - 1) < .02 && parsed.length == 4,
              "Its notes become the clip");
    }
    file.deleteFile();
    require(!reader->importMidi(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("no-such-file.mid")), "A missing file is reported, not read");
    // Parts: which play, which repeat, where they are routed; a part or some notes as a MIDI file.
    {
      const juce::String parts = R"({"v":2,"length":8,"tempo":120,"parts":[{"id":1,"name":"Lead","to":[2]},{"id":2,"name":"Bass","rep":2,"to":[3,4]},{"id":3,"name":"Pad","mute":true}],
        "notes":[{"id":1,"s":0,"l":1,"p":72,"pt":1},{"id":2,"s":4,"l":1,"p":74,"pt":1},{"id":3,"s":0.5,"l":0.5,"p":36,"pt":2},{"id":4,"s":3,"l":0.5,"p":38,"pt":2},{"id":5,"s":0,"l":8,"p":60,"pt":3},{"id":6,"s":1,"l":1,"p":50}]})";
      bend::Clip c;
      BendProcessor::Settings settings;
      require(BendProcessor::parse(parts, c, settings) && c.notes.size() == 2 + 4 + 1 + 1, "A muted part does not play; a part that repeats is written out to the end of the clip");
      int bass = 0, lead = 0, plain = 0;
      for (auto &n : c.notes) {
        bass += n.pitch == 36 && n.route == ((1u << 3) | (1u << 4));
        lead += n.pitch >= 72 && n.route == (1u << 2);
        plain += n.pitch == 50 && n.route == (1u << 2); // a note with no part belongs to the first
      }
      require(bass == 4 && lead == 2 && plain == 1 && std::count_if(c.notes.begin(), c.notes.end(), [](const bend::Note &n) { return n.pitch == 38; }) == 1,
              "Notes carry the instruments their part is routed to; a note beyond the repeated stretch plays once");
      require(BendProcessor::parse(parts.replace("\"mute\":true", "\"solo\":true"), c, settings) && c.notes.size() == 1 && c.notes[0].pitch == 60, "A part on solo plays alone");
      BendProcessor::Pick pick;
      pick.part = 3;
      require(BendProcessor::parse(parts, c, settings, &pick) && c.notes.size() == 1 && c.notes[0].pitch == 60, "A part asked for by name is given even when it is muted");
      pick = {};
      pick.ids = {2, 4};
      require(BendProcessor::parse(parts, c, settings, &pick) && c.notes.size() == 2 && c.notes[0].pitch == 38 && c.notes[0].start == 3 && c.notes[1].start == 4 && c.length == 8,
              "Chosen notes are given from the start of the bar their first one is in, once each");
      pick.ids = {2};
      require(BendProcessor::parse(parts, c, settings, &pick) && c.notes.size() == 1 && c.notes[0].start == 0 && c.length == 4, "A note in the second bar starts its file");
      send(p, "clip", "json", parts);
      BendProcessor::Pick only;
      only.part = 2;
      const juce::File part = p.exportMidi(false, only);
      juce::FileInputStream in(part);
      juce::MidiFile midi;
      require(part.existsAsFile() && midi.readFrom(in), "One part is written as a MIDI file");
      int notes = 0;
      bool named = false, metre = false;
      for (int i = 0; i < midi.getTrack(0)->getNumEvents(); ++i) {
        const auto &m = midi.getTrack(0)->getEventPointer(i)->message;
        notes += m.isNoteOn();
        named = named || m.isTrackNameEvent();
        metre = metre || m.isTimeSignatureMetaEvent();
      }
      require(notes == 5 && named && metre, "It holds that part as it plays, repeats written out, with a name and a time signature");
      part.deleteFile();
      // Read back, tracks become parts.
      juce::MidiFile two;
      two.setTicksPerQuarterNote(480);
      for (int t = 0; t < 2; ++t) {
        juce::MidiMessageSequence track;
        track.addEvent(juce::MidiMessage::textMetaEvent(3, t ? "Bass" : "Keys"), 0);
        track.addEvent(juce::MidiMessage::noteOn(1, 60 - 24 * t, juce::uint8(90)), 480);
        track.addEvent(juce::MidiMessage::noteOff(1, 60 - 24 * t), 960);
        track.updateMatchedPairs();
        two.addTrack(track);
      }
      const juce::File tracks = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("auto-compose-two-tracks.mid");
      tracks.deleteFile();
      {
        juce::FileOutputStream stream(tracks);
        two.writeTo(stream, 1);
      }
      auto twoParts = std::make_unique<BendProcessor>();
      require(twoParts->importMidi(tracks), "A MIDI file with two tracks is read");
      const juce::var doc = juce::JSON::parse(twoParts->clipText());
      require(doc["parts"].size() == 2 && doc["parts"][0]["name"].toString() == "Keys" && doc["parts"][1]["name"].toString() == "Bass" && int(doc["notes"][1]["pt"]) == 2 && int(doc["notes"][0]["pt"]) == 1,
              "Its tracks become parts with the tracks' names");
      tracks.deleteFile();
      send(p, "clip", "json", loud);
    }
    // ---- 3.1.0: pause and play from a place, a bend heard while it is pulled, time signatures, a
    // controller lane, a drawn LFO, parts as blocks, separate outputs, the settings file.
    {
      auto made = std::make_unique<BendProcessor>();
      auto &q = *made;
      Head h;
      q.setPlayHead(&h);
      q.prepareToPlay(48000, 256);
      const auto tell = [&](std::initializer_list<std::pair<const char *, juce::var>> fields) {
        auto *d = new juce::DynamicObject();
        for (auto &f : fields)
          d->setProperty(f.first, f.second);
        q.command(juce::var(d));
      };
      const auto starts = [](const Heard &heard, int key) { return heard.count([key](const juce::MidiMessage &m) { return m.isNoteOn() && m.getNoteNumber() == key; }); };
      const auto ends = [](const Heard &heard, int key) { return heard.count([key](const juce::MidiMessage &m) { return m.isNoteOff() && m.getNoteNumber() == key; }); };
      // Pause holds the clip where it is; Play goes on from there.
      send(q, "clip", "json", R"({"length":8,"loop":false,"tempo":120,"notes":[{"id":1,"s":0,"l":3,"p":60},{"id":2,"s":4,"l":1,"p":64},{"id":3,"s":6,"l":1,"p":67}]})");
      send(q, "play", "value", true);
      const Heard begun = run(q, h, 1);
      require(starts(begun, 60) == 1 && std::abs(q.positionForTests() - 1) < .05 && !bool(q.snapshot(false)["paused"]), "The clip's own transport plays from its start");
      send(q, "pause");
      const Heard held = run(q, h, 1);
      require(ends(held, 60) == 1 && bool(q.snapshot(false)["paused"]) && std::abs(q.positionForTests() - 1) < .05 && bool(q.snapshot(false)["internal"]) && !bool(q.snapshot(false)["playing"]),
              "Pause ends what sounds and holds the clip where it is");
      send(q, "play", "value", true);
      const Heard resumed = run(q, h, 3.5);
      require(starts(resumed, 64) == 1 && starts(resumed, 60) == 0 && std::abs(q.positionForTests() - 4.5) < .05 && !bool(q.snapshot(false)["paused"]), "Play goes on from where it was held, not from the start");
      send(q, "play", "value", false);
      run(q, h, .2);
      require(q.positionForTests() < 0 && !bool(q.snapshot(false)["paused"]), "Stop ends it");
      // The start marker: where Play begins.
      tell({{"type", "seek"}, {"beat", 6.}});
      require(double(q.snapshot(false)["start"]) == 6., "The start marker is where it was put");
      send(q, "play", "value", true);
      const Heard later = run(q, h, .5);
      require(starts(later, 67) == 1 && starts(later, 60) == 0 && q.positionForTests() >= 6 && q.positionForTests() < 6.6, "Play begins at the start marker");
      tell({{"type", "seek"}, {"beat", 4.}});
      const Heard moved = run(q, h, .5);
      require(ends(moved, 67) == 1 && starts(moved, 64) == 1 && q.positionForTests() >= 4 && q.positionForTests() < 4.6, "Moving the marker while the clip plays sends it there at once");
      send(q, "play", "value", false);
      run(q, h, .2);
      tell({{"type", "play"}, {"value", true}, {"from", 0.}});
      const Heard fromTop = run(q, h, .5);
      require(starts(fromTop, 60) == 1 && q.positionForTests() < .6 && double(q.snapshot(false)["start"]) == 4., "Play can be told where to begin once, and the marker stays");
      send(q, "play", "value", false);
      run(q, h, .2);
      send(q, "play", "value", true);
      const Heard again = run(q, h, .5);
      require(starts(again, 64) == 1 && starts(again, 60) == 0, "The next Play begins at the marker again");
      send(q, "panic");
      run(q, h, .2);
      tell({{"type", "seek"}, {"beat", 0.}});
      run(q, h, 6);
      // A bend that is pulled is heard: the note, at the pitch the handle is at.
      send(q, "clip", "json", R"({"length":4,"tempo":120,"range":2,"channel":3,"notes":[{"id":1,"s":0,"l":1,"p":60}]})");
      run(q, h, .2);
      tell({{"type", "audition"}, {"pitch", 62}, {"offset", 1.}});
      float pulledLevel = 0;
      const Heard pulled = run(q, h, .5, nullptr, &pulledLevel);
      const auto wheelAt = [](const Heard &heard, int value) { return heard.count([value](const juce::MidiMessage &m) { return m.isPitchWheel() && m.getChannel() == 3 && m.getPitchWheelValue() == value; }); };
      require(starts(pulled, 62) == 1 && wheelAt(pulled, bend::bend14(1, 2)) == 1 && pulledLevel > .01f, "A bend that is being pulled sounds its note at the pitch the handle is at, in the plugin and for the host");
      require(pulled.events.front().second.isPitchWheel(), "The bend goes out before the note");
      tell({{"type", "audition"}, {"pitch", 62}, {"offset", 2.}});
      const Heard further = run(q, h, .2);
      require(starts(further, 62) == 0 && wheelAt(further, 16383) == 1, "Pulling on moves the pitch without striking the note again");
      tell({{"type", "audition"}, {"off", true}});
      const Heard released = run(q, h, 1.5);
      int64_t offAt = -1, centredAt = -1;
      for (auto &e : released.events) {
        if (e.second.isNoteOff() && e.second.getNoteNumber() == 62)
          offAt = e.first;
        if (e.second.isPitchWheel() && e.second.getPitchWheelValue() == 8192)
          centredAt = e.first;
      }
      require(offAt >= 0 && centredAt - offAt > 12000 && centredAt - offAt < 24000, "Letting go ends the note; the wheel goes back once the note has faded");
      send(q, "play", "value", true);
      tell({{"type", "audition"}, {"pitch", 70}, {"offset", 0.}});
      const Heard busy = run(q, h, .5);
      require(starts(busy, 70) == 0, "While the clip plays, nothing is auditioned over it");
      tell({{"type", "audition"}, {"off", true}});
      send(q, "play", "value", false);
      run(q, h, 6);
      // Time signatures.
      {
        bend::Clip c;
        BendProcessor::Settings s;
        require(BendProcessor::parse(R"({"length":12,"sig":[3,4],"notes":[]})", c, s) && s.sigNum == 3 && s.sigDen == 4 && s.bar == 3., "A clip in 3/4 has bars of three beats");
        require(BendProcessor::parse(R"({"length":12,"sig":[7,8],"notes":[]})", c, s) && s.bar == 3.5 && BendProcessor::parse(R"({"length":12,"sig":[4,5],"notes":[]})", c, s) && s.sigDen == 4 && s.bar == 4. &&
                    BendProcessor::parse(R"({"length":12,"notes":[]})", c, s) && s.sigNum == 4 && s.bar == 4.,
                "Seven eighths make three and a half beats; a note value that is none falls back to quarters; a clip without a signature is in 4/4");
        BendProcessor::Pick pick;
        pick.ids = {5};
        require(BendProcessor::parse(R"({"length":12,"sig":[3,4],"notes":[{"id":5,"s":4,"l":1,"p":60}]})", c, s, &pick) && c.notes.size() == 1 && c.notes[0].start == 1. && c.length == 3.,
                "Chosen notes are written from the bar they are in, as the signature counts bars");
        send(q, "clip", "json", R"({"length":6,"tempo":120,"metro":true,"sig":[3,4],"notes":[]})");
        send(q, "play", "value", true);
        std::vector<float> heard;
        juce::AudioBuffer<float> audio(2, 256);
        while (heard.size() < 100000) {
          audio.clear();
          juce::MidiBuffer none;
          q.processBlock(audio, none);
          heard.insert(heard.end(), audio.getReadPointer(0), audio.getReadPointer(0) + 256);
        }
        send(q, "play", "value", false);
        run(q, h, .5);
        const auto crossings = [&](int beat) {
          int n = 0;
          const size_t from = size_t(beat) * 24000;
          for (size_t i = from + 1; i < from + 192; ++i)
            n += (heard[i - 1] < 0) != (heard[i] < 0);
          return n;
        };
        require(crossings(0) > 11 && crossings(3) > 11 && crossings(1) < 11 && crossings(2) < 11 && crossings(1) > 5, "In 3/4 the metronome marks the first of every three beats");
        const juce::File written = q.exportMidi(false);
        juce::MidiFile threeFour;
        int n = 0, d = 0;
        {
          juce::FileInputStream stream(written);
          require(stream.openedOk() && threeFour.readFrom(stream), "The MIDI file of a clip in 3/4 is written");
        }
        for (int i = 0; i < threeFour.getTrack(0)->getNumEvents(); ++i)
          if (const auto &m = threeFour.getTrack(0)->getEventPointer(i)->message; m.isTimeSignatureMetaEvent())
            m.getTimeSignatureInfo(n, d);
        written.deleteFile();
        require(n == 3 && d == 4, "and says 3/4");
        juce::MidiFile six;
        six.setTicksPerQuarterNote(480);
        juce::MidiMessageSequence track;
        track.addEvent(juce::MidiMessage::timeSignatureMetaEvent(6, 8), 0);
        track.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8(90)), 0);
        track.addEvent(juce::MidiMessage::noteOff(1, 60), 480 * 4);
        track.updateMatchedPairs();
        six.addTrack(track);
        const juce::File source = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("auto-compose-six-eight.mid");
        source.deleteFile();
        {
          juce::FileOutputStream stream(source);
          six.writeTo(stream, 1);
        }
        auto sixReader = std::make_unique<BendProcessor>();
        send(*sixReader, "clip", "json", R"({"length":16,"sig":[4,4],"sigs":[{"bar":2,"sig":[3,4]}],"notes":[]})");
        require(sixReader->importMidi(source), "A MIDI file in 6/8 is read");
        const juce::var doc = juce::JSON::parse(sixReader->clipText());
        require(int(doc["sig"][0]) == 6 && int(doc["sig"][1]) == 8 && double(doc["length"]) == 6., "The clip takes the file's signature and ends on one of its bars");
        require(doc["sigs"].isVoid(), "and the changes of signature of the clip that was there are gone");
        source.deleteFile();
      }
      // One more controller, drawn per note; a drawn LFO; a part that repeats inside its block.
      {
        send(q, "clip", "json", R"({"length":4,"loop":false,"tempo":120,"cc":11,"notes":[{"id":1,"s":0,"l":2,"p":60,"cc":[{"t":0,"v":0.25},{"t":2,"v":1}]}]})");
        send(q, "play", "value", true);
        const Heard drawn = run(q, h, 2.5);
        send(q, "play", "value", false);
        run(q, h, 4);
        int first = -1, last = -1, count = 0;
        bool rising = true;
        for (auto &e : drawn.events)
          if (e.second.isController() && e.second.getControllerNumber() == 11) {
            if (first < 0)
              first = e.second.getControllerValue();
            else if (e.first < 47000)
              rising = rising && e.second.getControllerValue() >= last;
            if (e.first < 47000)
              last = e.second.getControllerValue();
            ++count;
          }
        require(first == 32 && last >= 125 && rising && count > 40, "The clip's own controller lane is sent as the controller the clip names");
        bend::Clip c;
        BendProcessor::Settings s;
        require(BendProcessor::parse(R"({"cc":74,"notes":[]})", c, s) && c.ccNumber == 1 && BendProcessor::parse(R"({"cc":2,"notes":[]})", c, s) && c.ccNumber == 2 && BendProcessor::parse(R"({"notes":[]})", c, s) && c.ccNumber == 1,
                "A controller the clip already uses for something else is not taken; without a choice it is the modulation wheel");
        require(BendProcessor::parse(R"({"notes":[{"id":1,"s":0,"l":1,"p":60,"vib":{"d":50,"r":2,"sync":true,"shape":4,"wave":[0,1,0,-1,9]}}]})", c, s) && c.notes[0].vib.shape == 4 && c.notes[0].vib.wave.size() == 5 &&
                    c.notes[0].vib.wave[1] == 1.f && c.notes[0].vib.wave[4] == 1.f,
                "A drawn LFO is read with its wave, kept inside its limits");
        const char *block = R"({"length":16,"parts":[{"id":1,"rep":4,"at":4,"end":12}],"notes":[{"id":1,"s":4,"l":1,"p":60},{"id":2,"s":7,"l":2,"p":62},{"id":3,"s":0,"l":1,"p":50}]})";
        require(BendProcessor::parse(block, c, s) && c.notes.size() == 5, "A part repeats the stretch from where its block begins to where its block ends, and no further");
        int at4 = 0, at8 = 0, at12 = 0, low = 0;
        double lastLength = 0;
        for (auto &n : c.notes) {
          at4 += n.start == 4.;
          at8 += n.start == 8.;
          at12 += n.start >= 12.;
          low += n.pitch == 50;
          if (n.start == 11.)
            lastLength = n.length;
        }
        require(at4 == 1 && at8 == 1 && at12 == 0 && low == 1 && lastLength == 1., "What lies before the block plays once; a repeat that would run past the block ends with it");
        require(BendProcessor::parse(juce::String(block).replace("\"at\":4,\"end\":12", "\"at\":4"), c, s) && c.notes.size() == 7, "Without an end, the block repeats to the end of the clip");
      }
      // Separate outputs.
      {
        auto wide = std::make_unique<BendProcessor>();
        auto layout = wide->getBusesLayout();
        require(layout.outputBuses.size() == 8 && wide->getBus(false, 1) != nullptr && !wide->getBus(false, 1)->isEnabled() && wide->getTotalNumOutputChannels() == 2, "The plugin has eight outputs; all but the main one are off until the host switches them on");
        auto wrong = layout;
        wrong.outputBuses.getReference(2) = juce::AudioChannelSet::mono();
        layout.outputBuses.getReference(2) = juce::AudioChannelSet::stereo();
        require(!wide->checkBusesLayoutSupported(wrong) && wide->setBusesLayout(layout) && wide->getTotalNumOutputChannels() == 4, "The host switches the third output on (stereo, nothing else)");
        wide->prepareToPlay(48000, 256);
        const int widePiano = int(wide->snapshot(false)["rack"][0]["id"]);
        send(*wide, "clip", "json", R"({"length":4,"tempo":120,"notes":[{"id":1,"s":0,"l":3,"p":60,"v":0.9}]})");
        const auto levels = [&](float &main, float &aux) {
          main = aux = 0;
          send(*wide, "play", "value", true);
          juce::AudioBuffer<float> audio(4, 256);
          for (int i = 0; i < 180; ++i) {
            audio.clear();
            juce::MidiBuffer none;
            wide->processBlock(audio, none);
            main = std::max({main, audio.getMagnitude(0, 0, 256), audio.getMagnitude(1, 0, 256)});
            aux = std::max({aux, audio.getMagnitude(2, 0, 256), audio.getMagnitude(3, 0, 256)});
          }
          send(*wide, "play", "value", false);
          for (int i = 0; i < 900; ++i) {
            audio.clear();
            juce::MidiBuffer none;
            wide->processBlock(audio, none);
          }
        };
        float main = 0, aux = 0;
        levels(main, aux);
        require(main > .01f && aux < 1.e-6f, "An instrument plays on the main output unless it is sent elsewhere");
        rackSet(*wide, widePiano, "out", 2);
        levels(main, aux);
        const juce::var outs = wide->snapshot(false)["outs"];
        require(aux > .01f && main < 1.e-6f && int(layerOf(*wide, widePiano)["out"]) == 2 && outs.size() == 1 && int(outs[0]) == 3, "Sent to the third output, it plays there and not on the main one");
        rackSet(*wide, widePiano, "out", 5);
        levels(main, aux);
        require(main > .01f && aux < 1.e-6f, "Sent to an output the host has not switched on, it stays on the main one");
      }
      // The page's settings: one more file of the user's.
      {
        const juce::File usual = BendProcessor::settingsFile();
        BendProcessor::settingsFile() = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("auto-compose-settings-test.json");
        BendProcessor::settingsFile().deleteFile();
        const juce::String text = R"({"scale":1.25,"keys":{"draw":"d"}})";
        send(q, "settings", "json", text);
        require(BendProcessor::settingsFile().existsAsFile() && q.snapshot(true)["settings"].toString() == text && q.snapshot(false)["settings"].isVoid(), "The page's settings are written to the user's file and come back with the clip");
        send(q, "settings", "json", "[1,2]");
        require(BendProcessor::readSettings() == text, "A text that is no settings object is not kept");
        BendProcessor::settingsFile().deleteFile();
        BendProcessor::settingsFile() = usual;
      }
      q.setPlayHead(nullptr);
    }
    // ---- 3.2.0: legato, a MIDI file that is always one track on one channel, the Listen tool's
    // notes, a stretch that repeats, a bend range that follows the clip.
    {
      auto made = std::make_unique<BendProcessor>();
      auto &q = *made;
      Head h;
      q.setPlayHead(&h);
      q.prepareToPlay(48000, 256);
      const auto tell = [&](std::initializer_list<std::pair<const char *, juce::var>> fields) {
        auto *d = new juce::DynamicObject();
        for (auto &f : fields)
          d->setProperty(f.first, f.second);
        q.command(juce::var(d));
      };
      const auto starts = [](const Heard &heard, int key) { return heard.count([key](const juce::MidiMessage &m) { return m.isNoteOn() && m.getNoteNumber() == key; }); };
      const auto ends = [](const Heard &heard, int key) { return heard.count([key](const juce::MidiMessage &m) { return m.isNoteOff() && m.getNoteNumber() == key; }); };
      // Legato: F sharp glides to E and E follows at once (one note); a second E is struck; C glides up a fifth into G (one note).
      const juce::String glide =
          R"({"length":8,"loop":false,"tempo":120,"autoRange":true,"range":2,"channel":1,"notes":[{"id":1,"s":0,"l":1,"p":66,"bend":[{"t":0.75,"v":0},{"t":1,"v":-2,"sm":true}]},{"id":2,"s":1,"l":1,"p":64},{"id":3,"s":2,"l":1,"p":64},{"id":4,"s":3,"l":1,"p":60,"bend":[{"t":0.5,"v":0},{"t":1,"v":7}]},{"id":5,"s":4,"l":1,"p":67}]})";
      {
        bend::Clip c;
        BendProcessor::Settings s;
        require(BendProcessor::parse(glide, c, s) && c.notes.size() == 3 && c.notes[0].pitch == 66 && c.notes[0].length == 2. && c.notes[1].pitch == 64 && c.notes[2].pitch == 60 && c.notes[2].length == 2.,
                "A note that glides into the next is played on as that note; a key struck again is struck again");
        require(c.needed == 12.f && c.range == 12.f, "The bend range follows the widest glide");
        require(BendProcessor::parse(glide.replace("\"length\":8", "\"length\":8,\"legato\":false"), c, s) && c.notes.size() == 5, "With legato switched off every note is struck");
        require(BendProcessor::parse(glide.replace("\"autoRange\":true,", ""), c, s) && c.range == 2.f && c.needed == 12.f, "A clip that names its own range keeps it");
      }
      // A part that stands in further places plays there what it plays where it is: its notes and its repeats.
      {
        bend::Clip c;
        BendProcessor::Settings s;
        const char *twice = R"({"length":32,"legato":false,"parts":[{"id":1,"also":[8,-4,0]},{"id":2,"rep":2,"at":16,"end":20,"also":[8]}],"notes":[{"id":1,"s":4,"l":1,"p":60},{"id":2,"s":5,"l":1,"p":62},{"id":3,"s":16,"l":1,"p":40,"pt":2}]})";
        require(BendProcessor::parse(twice, c, s), "A clip whose parts stand in further places is read");
        const auto at = [&](int pitch) {
          std::vector<double> out;
          for (auto &n : c.notes)
            if (n.pitch == pitch)
              out.push_back(n.start);
          std::sort(out.begin(), out.end());
          return out;
        };
        require(at(60) == std::vector<double>{0, 4, 12} && at(62) == std::vector<double>{1, 5, 13}, "A part plays in each of its places; a place of no distance is none");
        require(at(40) == std::vector<double>{16, 18, 24, 26}, "What a part repeats is repeated in its further places too");
        BendProcessor::Pick one;
        one.ids = {1};
        require(BendProcessor::parse(twice, c, s, &one) && c.notes.size() == 1, "Notes asked for by name are written once");
      }
      // Several controllers at once: the one the lane shows, and what was drawn for others before the lane was turned (`ccx`).
      {
        bend::Clip c;
        BendProcessor::Settings s;
        const char *two = R"({"length":4,"loop":false,"tempo":120,"cc":11,"notes":[{"id":1,"s":0,"l":2,"p":60,"cc":[{"t":0,"v":0.25},{"t":2,"v":1}],"ccx":{"1":[{"t":0,"v":1},{"t":2,"v":0}],"74":[{"t":0,"v":1}],"11":[{"t":0,"v":0}],"2":[]}}]})";
        require(BendProcessor::parse(two, c, s) && c.ccNumber == 11 && c.ccMore[0] == 1 && c.ccMore[1] == -1 && c.notes.size() == 1 && c.notes[0].more[0].size() == 2 && c.notes[0].more[1].empty(),
                "A note keeps a line for each further controller; one the clip uses for something else, the lane's own and an empty one are not taken");
        send(q, "clip", "json", two);
        send(q, "play", "value", true);
        const Heard both = run(q, h, 2.5);
        send(q, "play", "value", false);
        run(q, h, 4);
        int firstA = -1, lastA = -1, firstB = -1, lastB = -1, countA = 0, countB = 0;
        for (auto &e : both.events)
          if (e.second.isController() && e.first < 47000) {
            if (e.second.getControllerNumber() == 11) {
              firstA = firstA < 0 ? e.second.getControllerValue() : firstA;
              lastA = e.second.getControllerValue();
              ++countA;
            } else if (e.second.getControllerNumber() == 1) {
              firstB = firstB < 0 ? e.second.getControllerValue() : firstB;
              lastB = e.second.getControllerValue();
              ++countB;
            }
          }
        require(firstA == 32 && lastA >= 120 && countA > 40 && firstB == 127 && lastB <= 8 && countB > 40, "Both controllers are sent while the note sounds, each along its own line");
      }
      // A signature that changes inside the clip: the bars, the notes chosen from a later bar, the metronome, the MIDI file.
      {
        bend::Clip c;
        BendProcessor::Settings s;
        const char *mixed = R"({"length":20,"tempo":120,"sig":[4,4],"sigs":[{"bar":4,"sig":[6,8]},{"bar":1,"sig":[3,4]},{"bar":2,"sig":[3,4]},{"bar":0,"sig":[5,4]}],"notes":[{"id":1,"s":8,"l":1,"p":60}]})";
        require(BendProcessor::parse(mixed, c, s) && c.sigs.size() == 3 && c.sigs[0].num == 4 && c.sigs[1].beat == 4. && c.sigs[1].num == 3 && c.sigs[2].beat == 13. && c.sigs[2].num == 6 && c.sigs[2].den == 8,
                "A signature holds from its bar on; a change to what already holds, and one at the first bar, are none");
        require(c.barStart(3.9) == 0. && c.barStart(9.5) == 7. && c.barStart(14.9) == 13. && c.barStart(16.2) == 16., "Bars are counted in the signature that holds where they are");
        BendProcessor::Pick one;
        one.ids = {1};
        require(BendProcessor::parse(mixed, c, s, &one) && c.notes.size() == 1 && c.notes[0].start == 1. && c.length == 3. && s.sigNum == 3 && c.sigs.size() == 2 && c.sigs[1].beat == 6.,
                "Chosen notes are written from the bar they are in, in its signature, and a later change keeps its distance");
        send(q, "clip", "json", R"({"length":8,"tempo":120,"metro":true,"sig":[2,4],"sigs":[{"bar":1,"sig":[3,4]}],"notes":[]})");
        send(q, "play", "value", true);
        std::vector<float> heard;
        juce::AudioBuffer<float> audio(2, 256);
        while (heard.size() < 150000) {
          audio.clear();
          juce::MidiBuffer none;
          q.processBlock(audio, none);
          heard.insert(heard.end(), audio.getReadPointer(0), audio.getReadPointer(0) + 256);
        }
        const juce::File written = q.exportMidi(false);
        send(q, "play", "value", false);
        run(q, h, .5);
        const auto crossings = [&](int beat) {
          int n = 0;
          const size_t from = size_t(beat) * 24000;
          for (size_t i = from + 1; i < from + 192; ++i)
            n += (heard[i - 1] < 0) != (heard[i] < 0);
          return n;
        };
        require(crossings(0) > 11 && crossings(2) > 11 && crossings(5) > 11 && crossings(1) < 11 && crossings(3) < 11 && crossings(4) < 11 && crossings(3) > 5,
                "The metronome marks the first beat of every bar: one bar of two, then bars of three");
        juce::MidiFile changing;
        {
          juce::FileInputStream stream(written);
          require(stream.openedOk() && changing.readFrom(stream), "The MIDI file of a clip whose signature changes is written");
        }
        std::vector<std::array<int, 3>> metres;
        for (int i = 0; i < changing.getTrack(0)->getNumEvents(); ++i)
          if (const auto &m = changing.getTrack(0)->getEventPointer(i)->message; m.isTimeSignatureMetaEvent()) {
            int n = 0, d = 0;
            m.getTimeSignatureInfo(n, d);
            metres.push_back({int(std::lround(m.getTimeStamp())), n, d});
          }
        written.deleteFile();
        require(metres.size() == 2 && metres[0] == std::array<int, 3>{0, 2, 4} && metres[1] == std::array<int, 3>{1920, 3, 4}, "and says where the signature changes");
      }
      send(q, "clip", "json", glide);
      send(q, "play", "value", true);
      const Heard sung = run(q, h, 6);
      send(q, "play", "value", false);
      run(q, h, 6);
      require(starts(sung, 66) == 1 && starts(sung, 64) == 1 && starts(sung, 60) == 1 && starts(sung, 67) == 0 && sung.count([](const juce::MidiMessage &m) { return m.isNoteOn(); }) == 3,
              "Played, the glide into E and the glide into G sound without a new attack");
      int rpn = -1;
      for (auto &e : sung.events)
        if (e.second.isController() && e.second.getControllerNumber() == 6)
          rpn = e.second.getControllerValue();
      require(rpn == 12, "and the host's instrument is told the range that glide needs");
      // A file is one track on one channel, also for a clip that is sent live with a channel per note.
      {
        send(q, "clip", "json", R"({"length":4,"tempo":120,"mode":"mpe","range":48,"channel":2,"notes":[{"id":1,"s":0,"l":2,"p":60},{"id":2,"s":0,"l":2,"p":64,"bend":[{"t":1,"v":1}]},{"id":3,"s":0,"l":2,"p":67}]})");
        const juce::File written = q.exportMidi(false);
        juce::MidiFile flat;
        {
          juce::FileInputStream stream(written);
          require(stream.openedOk() && flat.readFrom(stream) && flat.getNumTracks() == 1, "The file of a clip that is sent with a channel per note is one track");
        }
        int ons = 0, otherChannel = 0;
        for (int i = 0; i < flat.getTrack(0)->getNumEvents(); ++i) {
          const auto &m = flat.getTrack(0)->getEventPointer(i)->message;
          ons += m.isNoteOn();
          otherChannel += !m.isMetaEvent() && m.getChannel() != 2;
        }
        written.deleteFile();
        require(ons == 3 && otherChannel == 0, "with its three notes on the clip's one channel, as a DAW shows them in one clip");
      }
      // A vibrato without limits: depth points far past its depth and below zero, and its speed over time, are read and counted in the range.
      {
        bend::Clip c;
        BendProcessor::Settings s;
        require(BendProcessor::parse(R"({"length":4,"autoRange":true,"notes":[{"id":1,"s":0,"l":4,"p":60,"vib":{"d":100,"r":4,"sync":true,"env":[{"t":0,"v":0},{"t":2,"v":-3},{"t":4,"v":9}],"spd":[{"t":0,"v":0.01},{"t":4,"v":40}]}}]})", c, s)
                    && c.notes[0].vib.env.size() == 3 && c.notes[0].vib.env[1].v == -3.f && c.notes[0].vib.env[2].v == 9.f && c.notes[0].vib.speed.size() == 2 && c.notes[0].vib.speed[0].v == 1.f / 16 && c.notes[0].vib.speed[1].v == 16.f && c.needed == 12.f,
                "A vibrato's depth points go past its depth either way, its speed runs from a sixteenth to sixteen times, and the range makes room for it");
      }
      // A file holds every note as it is drawn: E5 that glides into G5, and G5 that slides in from E5, stay two notes of their own lengths.
      {
        send(q, "clip", "json", R"({"length":8,"tempo":120,"range":2,"autoRange":true,"channel":1,"notes":[{"id":1,"s":0,"l":4,"p":64,"bend":[{"t":3,"v":0},{"t":4,"v":3,"sm":true}]},{"id":2,"s":4,"l":4,"p":67},{"id":3,"s":0,"l":4,"p":60}]})");
        const juce::File written = q.exportMidi(false);
        juce::MidiFile drawn;
        {
          juce::FileInputStream stream(written);
          require(stream.openedOk() && drawn.readFrom(stream), "The file of a clip with a glide is written");
        }
        written.deleteFile();
        auto *track = drawn.getTrack(0);
        std::map<int, std::pair<double, double>> notes; // pitch: start and end in ticks
        std::map<int, double> on;
        int wheels = 0;
        for (int i = 0; i < track->getNumEvents(); ++i) {
          const auto &m = track->getEventPointer(i)->message;
          if (m.isNoteOn())
            on[m.getNoteNumber()] = m.getTimeStamp();
          else if (m.isNoteOff() && on.count(m.getNoteNumber()))
            notes[m.getNoteNumber()] = {on[m.getNoteNumber()], m.getTimeStamp()};
          wheels += m.isPitchWheel();
        }
        require(notes.size() == 3 && notes[64] == std::make_pair(0., 3840.) && notes[67] == std::make_pair(3840., 7680.) && notes[60] == std::make_pair(0., 3840.) && wheels > 4,
                "A glide into the next note stays two notes in a file, each where and as long as it is drawn, with its bend");
      }
      // The Listen tool: several notes, each at its pitch, for as long as it is held.
      {
        send(q, "clip", "json", R"({"length":4,"tempo":120,"range":2,"channel":3,"notes":[]})");
        run(q, h, .2);
        const auto at = [](int pitch, double offset) { return juce::var(juce::Array<juce::var>{pitch, offset}); };
        tell({{"type", "listen"}, {"notes", juce::var(juce::Array<juce::var>{at(60, 0), at(63, .5), at(67, 0)})}});
        float heardLevel = 0;
        const Heard triad = run(q, h, .5, nullptr, &heardLevel);
        require(starts(triad, 60) == 1 && starts(triad, 63) == 1 && starts(triad, 67) == 1 && heardLevel > .01f && triad.count([](const juce::MidiMessage &m) { return m.isPitchWheel(); }) == 0,
                "The notes under the Listen tool sound together (for the host as plain notes: one channel has one wheel)");
        const Heard held = run(q, h, 2);
        require(held.count([](const juce::MidiMessage &m) { return m.isNoteOn() || m.isNoteOff(); }) == 0, "and go on sounding while it is held");
        tell({{"type", "listen"}, {"notes", juce::var(juce::Array<juce::var>{at(62, 0)})}});
        const Heard moved = run(q, h, .3);
        require(ends(moved, 60) == 1 && ends(moved, 63) == 1 && ends(moved, 67) == 1 && starts(moved, 62) == 1, "Moved on, the notes that were heard end and those under it now begin");
        tell({{"type", "listen"}, {"off", true}});
        const Heard let = run(q, h, 1);
        require(ends(let, 62) == 1, "Let go, they end");
      }
      // A stretch that repeats: from beat 1 to beat 3.
      {
        send(q, "clip", "json", R"({"length":8,"loop":false,"tempo":120,"notes":[{"id":1,"s":0,"l":0.5,"p":60},{"id":2,"s":1,"l":0.5,"p":62},{"id":3,"s":2,"l":0.5,"p":64},{"id":4,"s":3,"l":0.5,"p":65}]})");
        tell({{"type", "loop"}, {"from", 1.}, {"to", 3.}});
        const juce::var stretch = q.snapshot(false)["loop"];
        require(double(stretch[0]) == 1. && double(stretch[1]) == 3., "The stretch that repeats is where it was put");
        send(q, "play", "value", true);
        const Heard rounds = run(q, h, 6.9);
        send(q, "play", "value", false);
        run(q, h, 1);
        std::vector<int64_t> seconds;
        for (auto &e : rounds.events)
          if (e.second.isNoteOn() && e.second.getNoteNumber() == 62)
            seconds.push_back(e.first);
        if (!(starts(rounds, 60) == 1 && starts(rounds, 62) == 3 && starts(rounds, 64) == 3 && starts(rounds, 65) == 0)) {
          std::cout << "stretch: " << starts(rounds, 60) << " " << starts(rounds, 62) << " " << starts(rounds, 64) << " " << starts(rounds, 65) << " at";
          for (auto &e : rounds.events)
            if (e.second.isNoteOn())
              std::cout << " " << e.second.getNoteNumber() << "@" << e.first;
          std::cout << std::endl;
        }
        require(starts(rounds, 60) == 1 && starts(rounds, 62) == 3 && starts(rounds, 64) == 3 && starts(rounds, 65) == 0, "The clip's own transport plays up to the end of the stretch and goes on from its beginning");
        require(seconds.size() == 3 && std::abs(seconds[1] - 72000) <= 1 && std::abs(seconds[2] - 120000) <= 1, "to the sample: the first note of the stretch is there every time round");
        tell({{"type", "loop"}, {"from", 0.}, {"to", 0.}});
        send(q, "play", "value", true);
        const Heard straight = run(q, h, 4);
        send(q, "play", "value", false);
        run(q, h, 1);
        require(starts(straight, 65) == 1 && starts(straight, 62) == 1, "Taken away, the clip plays through");
      }
      // The bend range of an instrument follows the clip until one is chosen.
      {
        send(q, "clip", "json", glide);
        run(q, h, .1);
        const int first = int(q.snapshot(false)["rack"][0]["id"]);
        require(bool(layerOf(q, first)["autoRange"]) && double(layerOf(q, first)["needed"]) == 12., "A layer's bend range follows what the clip needs");
        rackSet(q, first, "range", 24);
        require(!bool(layerOf(q, first)["autoRange"]) && double(layerOf(q, first)["range"]) == 24., "until a range is chosen for it");
        rackSet(q, first, "range", "auto");
        require(bool(layerOf(q, first)["autoRange"]), "and again when it is set back to follow");
      }
      q.setPlayHead(nullptr);
    }
    // The rack: a VST3 instrument loaded inside the plugin. The instrument is the Auto Compose bundle of this build.
    const juce::File bundle = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getChildFile("AutoCompose_artefacts/Release/VST3/Auto Compose.vst3");
    bool hosted = false;
    if (bundle.exists()) {
      hosted = true;
      const auto loudness = [&](BendProcessor &q, Head &h) {
        send(q, "play", "value", true);
        float l = 0;
        run(q, h, 2, nullptr, &l);
        send(q, "play", "value", false);
        run(q, h, 6);
        return l;
      };
      const float pianoAlone = loudness(p, head);
      const int piano = int(p.snapshot(false)["rack"][0]["id"]);
      const int id = p.instruments().addPlugin(bundle.getFullPathName());
      require(id > 0 && layerOf(p, id)["status"].toString() == "loading" && p.instruments().busy(), "A VST3 instrument is added to the rack and shown as loading");
      require(loudness(p, head) > .01f, "While it loads, the piano goes on playing");
      require(settle(p), "The instrument finishes loading");
      const juce::var layer = layerOf(p, id);
      require(layer["status"].toString() == "ready" && layer["name"].toString() == "Auto Compose" && layer["kind"].toString() == "plugin" && int(layer["running"]) == 1, "It is ready, under its own name");
      // It was listened to when it was added: Auto Compose bends every channel by itself, so it is played with MPE.
      require(layer["mpe"].toString() == "yes" && layer["bend"].toString() == "mpe", "A new instrument is listened to; one that bends its notes one by one is set to MPE");
#if JUCE_WINDOWS
      require(double(layer["memory"]) >= 0, "What loading it took in memory is measured");
#endif
      require(layerOf(p, piano)["mpe"].toString() == "yes", "The piano bends note by note and says so");
      require(int(layer["wheel"]) == 0 && bool(layer["autoRange"]), "Its pitch wheel was heard to keep to the range it is told, so its range follows the clip");
      require(!bool(layerOf(p, piano)["mute"]), "A piano the user has muted or unmuted themselves is left as they set it");
      {
        // In an instance where it was never touched, the piano steps aside and comes back by itself.
        auto fresh = std::make_unique<BendProcessor>();
        fresh->prepareToPlay(48000, 256);
        const int ownId = int(fresh->snapshot(false)["rack"][0]["id"]);
        const int added = fresh->instruments().addPlugin(bundle.getFullPathName());
        require(settle(*fresh) && bool(layerOf(*fresh, ownId)["mute"]) && layerOf(*fresh, added)["status"].toString() == "ready", "The piano steps aside when the user's instrument is ready");
        fresh->instruments().remove(added);
        require(!bool(layerOf(*fresh, ownId)["mute"]), "and comes back when it is taken away");
        fresh.reset();
        pump(100);
      }
      rackSet(p, piano, "mute", true);
      const float heardThrough = loudness(p, head);
      require(heardThrough > .01f && double(layerOf(p, id)["peakL"]) >= 0, "The clip sounds through the loaded instrument");
      {
        // Listening again on request, while the instrument is in use: it answers the same and plays on.
        auto *d = new juce::DynamicObject();
        d->setProperty("type", "rack");
        d->setProperty("op", "probe");
        d->setProperty("id", id);
        p.command(juce::var(d));
        require(layerOf(p, id)["mpe"].toString() == "yes" && std::abs(loudness(p, head) - heardThrough) < heardThrough * .25f, "Asked again, it gives the same answer and plays as before");
        rackSet(p, id, "bend", "wheel");
        require(layerOf(p, id)["bend"].toString() == "wheel" && loudness(p, head) > .01f, "It can still be played through its pitch wheel");
        rackSet(p, id, "bend", "mpe");
      }
      // The piano beside it: two layers add up.
      rackSet(p, piano, "mute", false);
      const float both = loudness(p, head);
      require(both > heardThrough * 1.3f, "Two layers play the same clip together");
      rackSet(p, id, "solo", true);
      require(std::abs(loudness(p, head) - heardThrough) < heardThrough * .2f, "A layer on solo plays alone");
      rackSet(p, id, "solo", false);
      rackSet(p, piano, "mute", true);
      // Copies for per-note bends.
      rackSet(p, id, "bend", "copies");
      rackSet(p, id, "copies", 3);
      require(layerOf(p, id)["status"].toString() == "loading" && loudness(p, head) > .01f, "While copies are made the instrument goes on playing");
      require(settle(p) && int(layerOf(p, id)["running"]) == 3 && layerOf(p, id)["bend"].toString() == "copies" && layerOf(p, id)["status"].toString() == "ready", "Three copies of the instrument run, one note each");
      send(p, "clip", "json", R"({"length":4,"tempo":120,"mode":"mpe","notes":[{"id":1,"s":0,"l":2,"p":60,"bend":[{"t":1,"v":2}]},{"id":2,"s":0,"l":2,"p":64},{"id":3,"s":0,"l":2,"p":67,"bend":[{"t":1,"v":-1}]}]})");
      const float heardChord = loudness(p, head);
      require(heardChord > heardThrough * 1.2f, "A chord sounds through the copies");
      send(p, "clip", "json", loud);
      // Saved with the project and restored: the layer, its settings and the instrument's own state.
      rackSet(p, id, "gain", -6);
      rackSet(p, id, "transpose", 12);
      juce::MemoryBlock project;
      p.getStateInformation(project);
      auto again = std::make_unique<BendProcessor>();
      Head head2;
      again->setPlayHead(&head2);
      again->prepareToPlay(48000, 256);
      again->setStateInformation(project.getData(), int(project.getSize()));
      require(again->instruments().busy() && again->instruments().layerCount() == 2, "A saved rack comes back with its layers, the instrument loading");
      require(settle(*again), "The saved instrument loads again");
      const juce::var back = layerOf(*again, id);
      require(back["status"].toString() == "ready" && back["name"].toString() == "Auto Compose" && int(back["running"]) == 3 && std::abs(double(back["gain"]) + 6) < .01 && int(back["transpose"]) == 12 && back["bend"].toString() == "copies" &&
                  bool(layerOf(*again, piano)["mute"]),
              "It is restored with its copies, its level and its transposition");
      require(loudness(*again, head2) > .01f, "and plays");
      again->setPlayHead(nullptr);
      again.reset();
      pump(200);
      // A project made on another computer: the instrument is not there.
      {
        auto xml = juce::AudioProcessor::getXmlFromBinary(project.getData(), int(project.getSize()));
        auto *plugin = xml->getChildByName("Rack")->getChildByAttribute("kind", "plugin")->getChildByName("PLUGIN");
        plugin->setAttribute("file", "C:\\Nowhere\\Gone.vst3");
        juce::MemoryBlock moved;
        juce::AudioProcessor::copyXmlToBinary(*xml, moved);
        auto other = std::make_unique<BendProcessor>();
        other->prepareToPlay(48000, 256);
        other->setStateInformation(moved.getData(), int(moved.getSize()));
        require(settle(*other), "A missing instrument is not waited for");
        const juce::var gone = layerOf(*other, id);
        require(gone["status"].toString() == "missing" && gone["error"].toString().isNotEmpty() && other->instruments().layerCount() == 2, "It is shown as missing, in its place");
        juce::MemoryBlock kept;
        other->getStateInformation(kept);
        auto keptXml = juce::AudioProcessor::getXmlFromBinary(kept.getData(), int(kept.getSize()));
        require(keptXml->getChildByName("Rack")->getChildByAttribute("kind", "plugin")->getStringAttribute("state") == xml->getChildByName("Rack")->getChildByAttribute("kind", "plugin")->getStringAttribute("state"),
                "and its saved state is kept for the day it is there again");
        other.reset();
        pump(100);
      }
      // A file that is no instrument, and taking a layer away.
      const int bad = p.instruments().addPlugin(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("not-a-plugin.vst3").getFullPathName());
      require(bad > 0 && settle(p) && layerOf(p, bad)["status"].toString() == "failed" && layerOf(p, bad)["error"].toString().isNotEmpty(), "A file that is no VST3 instrument is reported on its layer");
      p.instruments().remove(bad);
      p.instruments().remove(id);
      pump(200);
      require(p.instruments().layerCount() == 1 && layerOf(p, id).isVoid(), "Layers are removed");
      rackSet(p, piano, "mute", false);
      require(std::abs(loudness(p, head) - pianoAlone) < pianoAlone * .2f, "and the piano plays as before");
      const juce::var list = p.instruments().plugins(true);
      require(list.isArray(), "The VST3 files of this computer are listed without loading them");
      for (auto &entry : *list.getArray())
        require(entry["name"].toString() != "Auto Compose" && entry["kind"].toString() == "instrument" && entry["path"].toString().isNotEmpty() && !entry["which"].isVoid(), "The list holds instruments only, each with the file it is in, and leaves out this suite");
      require(p.instruments().scanning() >= 0, "Files that say nothing about themselves are read in the background");
    } else
      std::cout << "NOTE: " << bundle.getFullPathName() << " is not built; hosting an instrument was not tested.\n";
    p.setPlayHead(nullptr);
    std::cout << "PASS Auto Compose: " << checks << " checks; clip JSON, host and own transport, bend before note, vibrato, loop, stop, thru, the piano, the rack (level, pan, mute, keys, velocities, volume), metronome, switch, preview key and chord, saved progressions, curve handles, slide, pan and LFO fields, state, MIDI file out and in, parts (mute, solo, repeat, routing, a part and chosen notes as a file, tracks read as parts), pause, start marker and play from a place, a bend heard while pulled, time signatures, a controller lane, a drawn LFO, blocks that repeat, separate outputs, the settings file"
              << (hosted ? ", a VST3 instrument hosted (load, listened to for MPE, memory, play, two layers, solo, three copies, saved and restored, missing, a file that is none, removal, the list)" : "") << ".\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "FAIL after " << checks << " checks: " << e.what() << "\n";
    return 1;
  }
}
