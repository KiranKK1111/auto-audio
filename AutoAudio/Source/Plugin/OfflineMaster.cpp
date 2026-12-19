#include "PluginProcessor.h"
namespace autoaudio {
// Measures a complete file, derives the loudness goal from the file itself and tests up to three
// candidate renders through a non-realtime instance of the same processor. A candidate is accepted
// only if it meets the true-peak ceiling and the limiter gain-reduction budget; the closest
// loudness among accepted candidates wins. If none qualifies, nothing is applied.
FileResult masterFile(const juce::File &file, const FileOptions &options, bool verify,
                      const std::function<bool()> &canceled,
                      const std::function<void(float)> &progress) {
  FileResult result;
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
  if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->sampleRate < 8000 ||
      reader->sampleRate > 192000 || reader->lengthInSamples <= 0 ||
      reader->lengthInSamples > std::numeric_limits<juce::int64>::max() - 65536) {
    result.error = "Choose a readable mono or stereo file at 8-192 kHz.";
    return result;
  }
  constexpr int block = 4096;
  const int channels = int(reader->numChannels);
  juce::AudioBuffer<float> buffer(channels, block);
  std::vector<float> data(size_t(channels * block));
  auto measure = [&](PluginProcessor *renderer, float start, float span, Features &features) {
    auto meter = std::make_unique<Analysis>();
    meter->reset(reader->sampleRate, channels);
    const auto latency = renderer ? renderer->getLatencySamples() : 0;
    const auto end = reader->lengthInSamples + latency;
    juce::MidiBuffer midi;
    for (juce::int64 pos = 0; pos < end; pos += block) {
      if (canceled()) {
        result.canceled = true;
        return false;
      }
      int count = int(std::min<juce::int64>(block, end - pos));
      buffer.setSize(channels, count, false, false, true);
      buffer.clear();
      int readCount = int(std::clamp<juce::int64>(reader->lengthInSamples - pos, 0, count));
      if (readCount && !reader->read(&buffer, 0, readCount, pos, true, channels == 2)) {
        result.error = "Could not read the complete audio file.";
        return false;
      }
      for (int c = 0; c < channels; ++c)
        for (int i = 0; i < count; ++i)
          buffer.setSample(c, i, finite(buffer.getSample(c, i)));
      if (renderer)
        renderer->processBlock(buffer, midi);
      int skip = int(std::clamp<juce::int64>(latency - pos, 0, count));
      for (int i = skip; i < count; ++i)
        for (int c = 0; c < channels; ++c)
          data[size_t((i - skip) * channels + c)] = buffer.getSample(c, i);
      if (skip < count)
        meter->add(data.data(), size_t(count - skip));
      progress(start + span * float(double(pos + count) / double(end)));
    }
    features = meter->get();
    return true;
  };
  if (!measure(nullptr, 0, verify ? 1.f : .2f, result.input))
    return result;
  if (verify) {
    result.output = result.input;
    result.ok = true;
    return result;
  }
  if (!result.input.valid || result.input.lufs < -65) {
    result.error = "The file needs at least three active seconds at a measurable loudness.";
    return result;
  }
  Context ctx = options.context;
  ctx.hostTempo = options.tempo;
  Plan decision = decideMaster(result.input, ctx);
  const LoudnessGoal goal = loudnessGoal(result.input, ctx);
  auto candidate = decision.settings;
  const float maxGain = std::clamp(candidate.ceiling + 5 - result.input.truePeak, limits::minGainDb, limits::maxGainDb);
  std::string trialLog;
  float bestError = std::numeric_limits<float>::infinity();
  for (int trial = 0; trial < 3; ++trial) {
    if (canceled()) {
      result.canceled = true;
      return result;
    }
    auto renderer = std::make_unique<PluginProcessor>(true);
    auto layout = renderer->getBusesLayout();
    auto channelSet = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    layout.inputBuses.set(0, channelSet);
    layout.outputBuses.set(0, channelSet);
    if (!renderer->setBusesLayout(layout)) {
      result.error = "Unsupported render layout.";
      return result;
    }
    renderer->configureOffline(candidate);
    renderer->prepareToPlay(reader->sampleRate, block);
    Features output;
    if (!measure(renderer.get(), .2f + float(trial) * (.8f / 3), .8f / 3, output))
      return result;
    ++result.trials;
    const float limiterPeak = renderer->limiterPeakReduction();
    trialLog += " [" + number(candidate.gainDb) + " dB gain, " + number(output.lufs) + " LUFS, " +
                number(output.truePeak, 2) + " dBTP, limiter " + number(limiterPeak) + " dB]";
    const float delta = candidate.target - output.lufs;
    const float excess = output.truePeak - candidate.ceiling - .1f;
    const bool withinBudget = limiterPeak <= goal.limiterBudgetDb + 1;
    if (output.valid && excess <= 0 && withinBudget && std::abs(delta) < bestError) {
      bestError = std::abs(delta);
      result.output = output;
      result.limiterPeakDb = limiterPeak;
      decision.settings = candidate;
      result.ok = true;
    }
    if (bestError <= .25f)
      break;
    if (excess > 0 && candidate.peakReserve < 2.99f) {
      // A reconstructed transient can exceed the internal detector; a measured output reserve
      // affects peaks and loudness equally.
      candidate.peakReserve = std::min(3.f, std::ceil((candidate.peakReserve + excess + .25f) * 100) / 100);
      continue;
    }
    float change = excess > 0 ? -excess - .2f
                   : !withinBudget ? -(limiterPeak - goal.limiterBudgetDb)
                                   : std::clamp(delta, -3.f, 3.f);
    float next = std::clamp(candidate.gainDb + change, limits::minGainDb, maxGain);
    if (std::abs(next - candidate.gainDb) < .05f)
      break;
    candidate.gainDb = next;
  }
  if (result.ok) {
    decision.reasons.push_back("Measured " + std::to_string(result.trials) +
                               " complete-file candidate render(s); the limiter reduced peaks by at most " +
                               number(result.limiterPeakDb) + " dB (budget " + number(goal.limiterBudgetDb) + " dB).");
    if (decision.settings.peakReserve > 0)
      decision.reasons.push_back("Set a measured output reserve of " + number(decision.settings.peakReserve, 2) + " dB for this file.");
    if (bestError > .5f)
      decision.reasons.push_back("Achieved " + number(result.output.lufs) + " LUFS against a goal of " +
                                 number(decision.settings.target) + " LUFS; quality constraints took precedence.");
    decision.coverageSeconds = float(result.input.activeSeconds);
    decision.confidence = 1;
    decision.verified = true;
    result.plan = std::move(decision);
  } else
    result.error = "No candidate met the measured peak and limiting constraints." + juce::String(trialLog);
  progress(1);
  return result;
}
Reference measureFile(const juce::File &file, const std::function<bool()> &canceled, juce::String &error) {
  Reference ref;
  juce::AudioFormatManager formats;
  formats.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
  if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->sampleRate < 8000 ||
      reader->sampleRate > 192000 || reader->lengthInSamples <= 0 || reader->lengthInSamples > reader->sampleRate * 3600) {
    error = "Choose a readable mono or stereo file at 8-192 kHz, up to an hour long.";
    return ref;
  }
  constexpr int block = 4096;
  const int channels = int(reader->numChannels);
  juce::AudioBuffer<float> buffer(channels, block);
  std::vector<float> data(size_t(channels * block));
  auto meter = std::make_unique<Analysis>();
  meter->reset(reader->sampleRate, channels);
  for (juce::int64 pos = 0; pos < reader->lengthInSamples; pos += block) {
    if (canceled()) {
      error = "Reference analysis cancelled.";
      return ref;
    }
    const int count = int(std::min<juce::int64>(block, reader->lengthInSamples - pos));
    buffer.clear();
    if (!reader->read(&buffer, 0, count, pos, true, channels == 2)) {
      error = "Could not read the complete reference file.";
      return ref;
    }
    for (int i = 0; i < count; ++i)
      for (int c = 0; c < channels; ++c)
        data[size_t(i * channels + c)] = finite(buffer.getSample(c, i));
    meter->add(data.data(), size_t(count));
  }
  const Features f = meter->get();
  if (!f.valid || f.lufs < -65) {
    error = "The reference needs at least three active seconds at a measurable loudness.";
    return ref;
  }
  ref.valid = true;
  ref.lufs = f.lufs;
  ref.lra = f.lra;
  ref.crest = f.crest;
  ref.correlation = f.correlation;
  ref.sideRatio = f.sideRatio;
  ref.spectrum = f.spectrum;
  ref.name = file.getFileNameWithoutExtension().toStdString();
  return ref;
}
} // namespace autoaudio
