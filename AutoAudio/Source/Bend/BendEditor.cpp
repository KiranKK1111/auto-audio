#include "BendEditor.h"
#include "ComposeData.h"
using namespace juce;
BendEditor::BendEditor(BendProcessor &p) : AudioProcessorEditor(p), processor(p) {
  setResizable(true, true);
  setResizeLimits(860, 520, 2600, 1600);
  setSize(1280, 780);
  auto options = WebBrowserComponent::Options{}
                     .withNativeIntegrationEnabled()
                     .withEventListener("command", [this](var data) { handle(data); })
                     .withResourceProvider([](const String &path) -> std::optional<WebBrowserComponent::Resource> {
                       if (path != "/" && path != "/index.html")
                         return std::nullopt;
                       const auto size = static_cast<size_t>(ComposeData::compose_htmlSize);
                       std::vector<std::byte> data(size);
                       std::memcpy(data.data(), ComposeData::compose_html, size);
                       WebBrowserComponent::Resource resource;
                       resource.data = std::move(data);
                       resource.mimeType = "text/html";
                       return resource;
                     });
#if JUCE_WINDOWS
  options = options.withBackend(WebBrowserComponent::Options::Backend::webview2)
                .withWinWebView2Options(
                    WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(File::getSpecialLocation(File::tempDirectory).getChildFile("AutoAudioWebView")));
#endif
  fallback.setJustificationType(Justification::centred);
  fallback.setColour(Label::textColourId, Colour(0xffa8acb3));
  addChildComponent(fallback);
  if (WebBrowserComponent::areOptionsSupported(options)) {
    browser = std::make_unique<Browser>(options);
    addAndMakeVisible(*browser);
    browser->setBounds(getLocalBounds());
    browser->goToURL(WebBrowserComponent::getResourceProviderRoot());
    startedMs = Time::currentTimeMillis();
    processor.uiReadyMs.store(0);
  } else {
    fallback.setText("Auto Compose needs the Microsoft Edge WebView2 runtime to show its piano roll.\nThe clip saved with the project keeps playing through its instruments.", dontSendNotification);
    fallback.setVisible(true);
  }
  startTimerHz(30);
}
BendEditor::~BendEditor() {
  stopTimer();
  processor.instruments().closeEditors(); // the windows of the loaded instruments go with this one
}
void BendEditor::paint(Graphics &g) { g.fillAll(Colour(0xff0d0e10)); } // the page's ground (--bg), so a resize never flashes another colour
void BendEditor::resized() {
  fallback.setBounds(getLocalBounds().reduced(40));
  if (browser) {
    browser->setBounds(getLocalBounds());
    relayoutPending = true; // see PluginEditor::resized: WebView2 can keep a stale size on scaled displays
    relayoutDueMs = Time::currentTimeMillis() + 120;
  }
}
void BendEditor::handle(const var &data) {
  const auto type = data["type"].toString();
  if (type == "import") {
    if (chooser)
      return;
    chooser = std::make_unique<FileChooser>("Read the notes of a MIDI file", File{}, "*.mid;*.midi");
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const FileChooser &c) {
      const auto file = c.getResult();
      if (file.existsAsFile())
        processor.importMidi(file);
      chooser.reset();
    });
    return;
  }
  if (type == "dragMidi") {
    // Notes or a part were dragged out of the page: they are written as a MIDI file and handed to the
    // system as a file being dragged, so it can be dropped on a track of the host (or anywhere).
    // The whole clip, one part of it, or the selected notes ({part} / {ids}).
    BendProcessor::Pick pick;
    pick.part = data["part"].isVoid() ? 0 : int(data["part"]);
    if (auto *ids = data["ids"].getArray())
      for (auto &id : *ids)
        pick.ids.push_back(int(id));
    const File file = processor.exportMidi(false, pick);
    if (file.existsAsFile())
      DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, this);
    return;
  }
  if (type == "ready")
    sentRevision = -1; // the page starts empty: it gets the clip with the next state
  processor.command(data);
}
void BendEditor::timerCallback() {
  if (!browser)
    return;
  if (relayoutPending && Time::currentTimeMillis() >= relayoutDueMs) {
    relayoutPending = false;
    browser->setBounds(getLocalBounds().withTrimmedBottom(1));
    browser->setBounds(getLocalBounds());
  }
  const bool ready = processor.uiReadyMs.load() > 0;
  if (!ready) {
    if (Time::currentTimeMillis() - startedMs > 10000 || processor.uiError.isNotEmpty()) {
      browser.reset();
      fallback.setText("The piano roll could not be shown" + (processor.uiError.isNotEmpty() ? " (" + processor.uiError + ")" : String()) +
                           ".\nThe clip saved with the project keeps playing.",
                       dontSendNotification);
      fallback.setVisible(true);
    }
    return;
  }
  if (!isShowing())
    return;
  // The clip text travels only when the processor replaced it (a project was opened, a MIDI file
  // was read); the page is the one that edits it otherwise.
  const bool withClip = sentRevision != processor.clipRevision();
  sentRevision = processor.clipRevision();
  browser->emitEventIfBrowserIsVisible("state", processor.snapshot(withClip));
}
