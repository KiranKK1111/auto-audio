# Third-party notices

Dependencies retain their own licenses. This file identifies the bundled or build-time components; it does not replace their license texts.

| Component | Use | Notice |
|---|---|---|
| JUCE 8.0.12 | Native audio plugin framework, oversampling and WebView | `vendor/notices/JUCE-LICENSE.md`; framework modules offer AGPLv3/commercial licensing paths |
| Steinberg VST3 SDK bundled by JUCE | VST3 wrapper | `vendor/notices/VST3-LICENSE.txt` |
| libebur128 1.2.6 | Loudness and true-peak metering | `vendor/ebur128/LICENSE`; modified immutable histogram constants are documented in `docs/IMPLEMENTATION.md` |
| React / React DOM | Embedded interface | `vendor/notices/React-LICENSE.txt`, `React-DOM-LICENSE.txt` |
| Lucide | Interface icons | `vendor/notices/Lucide-LICENSE.txt` |
| esbuild | UI build tool, not an audio runtime dependency | License is included in the npm package |
| Microsoft WebView2 SDK/runtime | Windows embedded browser | Downloaded separately by the Windows build script; Microsoft package terms apply |

Frontend versions are fixed by `UI/package-lock.json`. JUCE is pinned by version and archive SHA-256 in CMake. The supplied VST3 builds contain JUCE and its bundled dependency code; preserve applicable notices when redistributing and select an appropriate JUCE licensing path for your distribution.
