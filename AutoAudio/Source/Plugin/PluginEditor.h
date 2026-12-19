#pragma once
#include "PluginProcessor.h"
// WebView interface (bundled React build) with a native fallback that exposes the primary
// surface: Auto, Undo, Bypass, status and the diagnostic summary. If the page does not report
// ready within a few seconds, the editor switches to the native controls. The editor also owns
// the file chooser for reference recordings (a native dialog the page cannot open itself).
class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
  explicit PluginEditor(PluginProcessor &);
  ~PluginEditor() override;
  void resized() override;
  void paint(juce::Graphics &) override;

private:
  PluginProcessor &processor;
  std::unique_ptr<juce::FileChooser> chooser;
  void handleCommand(const juce::var &);
  void chooseReference();
#if AUTO_WEB_UI
  class Browser : public juce::WebBrowserComponent {
  public:
    using WebBrowserComponent::WebBrowserComponent;
    bool pageAboutToLoad(const juce::String &url) override {
      return url.startsWith(getResourceProviderRoot()) || url == "about:blank";
    }
  };
  std::unique_ptr<Browser> browser;
  int64_t browserStartedMs = 0, relayoutDueMs = 0;
  bool relayoutPending = false, fullSent = false;
  uint32_t fullSentMs = 0;
#endif
  bool fallbackBuilt = false;
  juce::TextButton action{"Auto"}, undo{"Undo"}, bypass{"Bypass"}, reference{"Reference…"};
  juce::Label title, hint, status, summary;
  void buildFallback(const juce::String &reason);
  void timerCallback() override;
};
