#pragma once
#include "BendProcessor.h"
// The piano roll (bundled page in a WebView). The page owns editing and undo; this window passes
// its commands to the processor, sends back where playback is, and owns the one native dialog the
// page cannot open: choosing a MIDI file to read. It also starts the drag of the clip as a MIDI
// file when the page's MIDI chip is dragged (a page cannot drag a file out of its window).
class BendEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
  explicit BendEditor(BendProcessor &);
  ~BendEditor() override;
  void resized() override;
  void paint(juce::Graphics &) override;

private:
  BendProcessor &processor;
  class Browser : public juce::WebBrowserComponent {
  public:
    using WebBrowserComponent::WebBrowserComponent;
    bool pageAboutToLoad(const juce::String &url) override { return url.startsWith(getResourceProviderRoot()) || url == "about:blank"; }
  };
  std::unique_ptr<Browser> browser;
  std::unique_ptr<juce::FileChooser> chooser;
  juce::Label fallback;
  int64_t startedMs = 0, relayoutDueMs = 0;
  bool relayoutPending = false;
  int sentRevision = -1;
  void handle(const juce::var &);
  void timerCallback() override;
};
