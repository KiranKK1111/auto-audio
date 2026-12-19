#pragma once
// Complete-file analysis. masterFile(): two-stage "full analysis" for files (integration tests and
// the command-line report). measureFile(): long-term measurement of a file, used for reference
// recordings chosen in the interface.
#include "../Core/Types.h"
#include <functional>
#include <juce_core/juce_core.h>
namespace autoaudio {
struct FileOptions {
  float tempo = 0;
  Context context{};
};
struct FileResult {
  Features input, output;
  Plan plan;
  int trials = 0;
  float limiterPeakDb = 0;
  bool ok = false, canceled = false;
  juce::String error;
};
FileResult masterFile(const juce::File &, const FileOptions &, bool verify,
                      const std::function<bool()> &canceled,
                      const std::function<void(float)> &progress);
// Measures a file; returns an invalid Reference with `error` set when it cannot be read.
Reference measureFile(const juce::File &, const std::function<bool()> &canceled, juce::String &error);
} // namespace autoaudio
