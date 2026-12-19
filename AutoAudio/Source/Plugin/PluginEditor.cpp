#include "PluginEditor.h"
#if AUTO_WEB_UI
#include "BinaryData.h"
#endif
using namespace juce;
PluginEditor::PluginEditor(PluginProcessor &p) : AudioProcessorEditor(p), processor(p) {
  setResizable(true, true);
  setResizeLimits(640, 520, 1700, 1200);
  setSize(980, 720);
#if AUTO_WEB_UI
  auto options = WebBrowserComponent::Options{}
                     .withNativeIntegrationEnabled()
                     .withEventListener("command", [this](var data) { handleCommand(data); })
                     .withResourceProvider(
                         [](const String &path) -> std::optional<WebBrowserComponent::Resource> {
                           if (path != "/" && path != "/index.html")
                             return std::nullopt;
                           const auto size = static_cast<size_t>(BinaryData::index_htmlSize);
                           std::vector<std::byte> data;
                           data.resize(size);
                           std::memcpy(data.data(), BinaryData::index_html, size);
                           WebBrowserComponent::Resource resource;
                           resource.data = std::move(data);
                           resource.mimeType = "text/html";
                           return resource;
                         });
#if JUCE_WINDOWS
  options =
      options.withBackend(WebBrowserComponent::Options::Backend::webview2)
          .withWinWebView2Options(WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(
              File::getSpecialLocation(File::tempDirectory).getChildFile("AutoAudioWebView")));
#endif
  if (WebBrowserComponent::areOptionsSupported(options)) {
    browser = std::make_unique<Browser>(options);
    addAndMakeVisible(*browser);
    // setSize() above ran resized() before the browser existed: lay it out now, or WebView2 keeps
    // a 0x0 host window and the page stays invisible.
    browser->setBounds(getLocalBounds());
    browser->goToURL(WebBrowserComponent::getResourceProviderRoot());
    browserStartedMs = Time::currentTimeMillis();
    processor.uiReadyMs.store(0);
    processor.uiLog("webview created; navigating to " + WebBrowserComponent::getResourceProviderRoot());
  } else
    buildFallback("WebView options are not supported on this system.");
#else
  buildFallback("Built without the web interface.");
#endif
  startTimerHz(15);
}
PluginEditor::~PluginEditor() {
  stopTimer();
  processor.editorVisible.store(false);
}
void PluginEditor::handleCommand(const var &data) {
  if (data["type"].toString() == "reference")
    chooseReference();
  else
    processor.command(data);
}
void PluginEditor::chooseReference() {
  if (chooser)
    return;
  chooser = std::make_unique<FileChooser>("Choose a reference recording", File{}, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
  chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const FileChooser &c) {
    const auto file = c.getResult();
    if (file.existsAsFile())
      processor.setReferenceFile(file);
    chooser.reset();
  });
}
void PluginEditor::buildFallback(const String &reason) {
  if (fallbackBuilt)
    return;
  fallbackBuilt = true;
  processor.uiLog("native fallback: " + reason);
  title.setText(PluginProcessor::master ? "Auto Master" : "Auto Mixer", dontSendNotification);
  title.setFont(Font(FontOptions(30)));
  title.setColour(Label::textColourId, Colour(0xffdce7e6));
  addAndMakeVisible(title);
  hint.setText("Native interface. Play the song; analysis and processing start automatically.",
               dontSendNotification);
  hint.setColour(Label::textColourId, Colour(0xff97a6b5));
  addAndMakeVisible(hint);
  for (auto *b : {&action, &undo, &bypass, &reference}) {
    addAndMakeVisible(b);
    b->setColour(TextButton::buttonColourId, Colour(0xff354c46));
  }
  reference.onClick = [this] { chooseReference(); };
  auto send = [this](String type) {
    auto *d = new DynamicObject();
    d->setProperty("type", type);
    processor.command(d);
  };
  action.onClick = [send] { send("auto"); };
  undo.onClick = [send] { send("undo"); };
  bypass.setClickingTogglesState(true);
  bypass.onClick = [this] {
    auto *d = new DynamicObject();
    d->setProperty("type", "bypass");
    d->setProperty("value", bypass.getToggleState());
    processor.command(d);
  };
  status.setColour(Label::textColourId, Colour(0xffc7ccd6));
  addAndMakeVisible(status);
  summary.setJustificationType(Justification::topLeft);
  summary.setColour(Label::textColourId, Colour(0xff9ba8b7));
  summary.setFont(Font(FontOptions(13)));
  addAndMakeVisible(summary);
  resized();
}
void PluginEditor::paint(Graphics &g) { g.fillAll(Colour(0xff0d0e10)); } // the page's ground (--bg), so a resize never flashes another colour
void PluginEditor::resized() {
#if AUTO_WEB_UI
  if (browser) {
    browser->setBounds(getLocalBounds());
    // On DPI-scaled displays WebView2 can keep a stale scale/bounds pair when the host resizes the
    // window (the page then lays out larger than the visible area). Re-apply the bounds once the
    // host has settled; the two distinct rectangles force the controller bounds to be re-sent.
    relayoutPending = true;
    relayoutDueMs = juce::Time::currentTimeMillis() + 120;
  }
#endif
  if (!fallbackBuilt)
    return;
  title.setBounds(24, 15, getWidth() - 48, 42);
  hint.setBounds(24, 60, getWidth() - 48, 25);
  action.setBounds(24, 95, 150, 35);
  undo.setBounds(184, 95, 100, 35);
  bypass.setBounds(294, 95, 120, 35);
  reference.setBounds(424, 95, 120, 35);
  status.setBounds(24, 140, getWidth() - 48, 28);
  summary.setBounds(24, 175, getWidth() - 48, getHeight() - 195);
}
void PluginEditor::timerCallback() {
  // A window that is not on screen costs nothing: no state is built, and the processor stops
  // keeping the meters that only the interface reads.
  const bool showing = isShowing();
  processor.editorVisible.store(showing);
#if AUTO_WEB_UI
  if (browser && relayoutPending && juce::Time::currentTimeMillis() >= relayoutDueMs) {
    relayoutPending = false;
    browser->setBounds(getLocalBounds().withTrimmedBottom(1));
    browser->setBounds(getLocalBounds());
  }
  if (browser) {
    const bool ready = processor.uiReadyMs.load() > 0;
    const bool pageFailed = processor.uiError.isNotEmpty() && !ready;
    if (!ready && (pageFailed || Time::currentTimeMillis() - browserStartedMs > 8000)) {
      // The page never came up: remove the web view and show the native controls instead.
      browser.reset();
      buildFallback(pageFailed ? "page error: " + processor.uiError : "no ready signal within 8 s");
    } else {
      if (!showing || !ready)
        return;
      // The full state (every control, field and reason) goes out when something may have changed
      // it and four times a second besides; in between only the values that move with the audio.
      const auto now = Time::getMillisecondCounter();
      const bool full = processor.stateDirty.exchange(false) || !fullSent || now - fullSentMs >= 250;
      if (full) {
        fullSent = true;
        fullSentMs = now;
      }
      browser->emitEventIfBrowserIsVisible("state", full ? processor.snapshot() : processor.liveSnapshot());
      return;
    }
  }
#endif
  if (!fallbackBuilt || !showing)
    return;
  auto state = processor.snapshot();
  const auto statusText = state["status"].toString();
  action.setButtonText(statusText == "listening" ? "Cancel" : bool(state["committed"]) ? "Auto again" : "Auto");
  undo.setEnabled(bool(state["canUndo"]));
  bypass.setToggleState(bool(state["bypass"]), dontSendNotification);
  status.setText(statusText + "  " + String(int(float(state["progress"]) * 100)) + "%  " +
                     state["message"].toString(),
                 dontSendNotification);
  String text = state["character"].toString();
  if (auto *reasons = state["reasons"].getArray())
    for (auto &r : *reasons)
      text += "\n• " + r.toString();
  if (state["verification"].toString().isNotEmpty())
    text += "\n\n" + state["verification"].toString();
  if (processor.uiError.isNotEmpty())
    text += "\n\nInterface note: " + processor.uiError;
  summary.setText(text, dontSendNotification);
}
