<p align="center">
  <img src="docs/images/banner.svg" alt="Auto Audio: Auto Mixer, Auto Master and Auto Compose" width="100%">
</p>

<p align="center">
  <a href="https://github.com/KiranKK1111/auto-audio/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/KiranKK1111/auto-audio?style=flat-square&color=63CFE0&label=download"></a>
  <a href="https://github.com/KiranKK1111/auto-audio/actions/workflows/release.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/KiranKK1111/auto-audio/release.yml?style=flat-square&label=build"></a>
  <img alt="Windows VST3" src="https://img.shields.io/badge/Windows-VST3-A99CF7?style=flat-square">
  <a href="LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-F2B45E?style=flat-square"></a>
</p>

**Auto Audio** is a suite of three VST3 plugins for your DAW. Put **Auto Mixer** on your tracks and it
balances them. Put **Auto Master** on the mix bus and it gets the song release-ready. Write melodies,
glides and chords in **Auto Compose**, then hear them on any instrument you own. No presets to dig
through: the plugins listen, decide, apply, check their own work and hold it. Every decision stays
yours to steer.

<p align="center"><img src="docs/images/auto-compose.png" alt="Auto Compose: notes that bend and glide, a vibrato drawn on the note, instruments in a rack" width="100%"></p>

## The suite

<table>
<tr>
<td width="50%" valign="top">
<img src="docs/images/auto-mixer.png" alt="Auto Mixer"><br>
<h3>🎚️ Auto Mixer</h3>
On a vocal, an instrument, a group or the whole song. It listens for 20 seconds, then sets gain, EQ,
compression, de-essing, hum removal and room. Instances on different tracks hear each other and make
room for one another. Six knobs steer it; nothing is locked away.
</td>
<td width="50%" valign="top">
<img src="docs/images/auto-master.png" alt="Auto Master"><br>
<h3>💿 Auto Master</h3>
Last on the mix bus. Tonal balance, dynamics, width and a true-peak limiter, aimed at the loudness of
your choice (streaming, club, classical…) and verified against it. Every change can be compared A/B.
</td>
</tr>
</table>

### 🎹 Auto Compose

<table>
<tr>
<td width="50%" valign="top"><img src="docs/images/auto-compose-chords.png" alt="The chord panel"></td>
<td width="50%" valign="top"><img src="docs/images/auto-compose-instruments.png" alt="Choosing an instrument"></td>
</tr>
</table>

- **Notes that sing.** Bend, glide and slide any note. Draw a vibrato that grows, slows or speeds up.
  A glide into the next note plays as one legato note, so a nadaswaram or a guitar slide sounds like one.
- **Chords made easy.** Press a chord on the wheel to hear it, drag it into the roll to use it. Select a
  note to see every chord that holds it, and what could come next.
- **Your instruments.** Load up to eight of your VST3 instruments inside it (Omnisphere, Kontakt,
  Waves…). The bend range sets itself.
- **Straight into your DAW.** Select notes and drag them out of the window onto a track. The clip
  arrives exactly as drawn.

## Install

1. Download **`AutoAudio_<version>.exe`** from the [latest release](https://github.com/KiranKK1111/auto-audio/releases/latest).
2. Run it. It puts the three plugins in `C:\Program Files\Common Files\VST3`. Close your DAW first.
3. Open your DAW and rescan plugins. Auto Mixer and Auto Master go on audio tracks and buses;
   Auto Compose goes on an instrument track.

To remove them: Windows Settings › Apps › Installed apps › Auto Audio.

## Build from source

You need Windows 10/11, Visual Studio 2022 with C++, CMake, Ninja and Node.js 20+.

```powershell
cd AutoAudio\UI; npm ci; npm run build; cd ..
.\scripts\build-windows.ps1          # the three VST3 plugins, and the core tests
.\installer\build-installer.ps1      # AutoAudio_<version>.exe, next to this README
```

Pushing a tag such as `v3.2.2` builds the installer on GitHub Actions and publishes it as a release.

## More

[Changelog](AutoAudio/CHANGELOG.md) · [What is done and what was tested](status.md) ·
[Design system](DESIGN.md) · [How it works](AutoAudio/docs/IMPLEMENTATION.md)

Auto Audio is a development alpha: it is tested automatically on every build, but not yet in every DAW.

## License

[MIT](LICENSE) for the code in this repository. The plugins are built with
[JUCE 8](https://juce.com) (AGPLv3 or a JUCE commercial licence) and other components listed in
[THIRD_PARTY_NOTICES](AutoAudio/THIRD_PARTY_NOTICES.md).
