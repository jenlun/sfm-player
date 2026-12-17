<p align="center"><img src="Resources/icon.png" width="128" alt="SFM Player icon"></p>

# SFM Player

A simple drum instrument for [Samples From Mars](https://samplesfrommars.com) kits. Point it at the folder that holds your packs, browse packs and kits by their cover art, play the 16 pads with the mouse, your computer keyboard or MIDI, and build your own kits from the individual hits.

It runs as a **standalone app** and as an **Audio Unit** instrument. Both are built from the same code with [JUCE](https://juce.com).

> **No samples are included.** You need your own Samples From Mars packs (or other WAV kits laid out the same way). SFM Player is an unofficial project and is not affiliated with or endorsed by Samples From Mars.

## Install
Download the latest `SFM-Player-…-macOS.pkg` from [Releases](../../releases) and open it. It installs the app in `/Applications` and the Audio Unit in `/Library/Audio/Plug-Ins/Components`. Universal build for Apple Silicon and Intel, macOS 11 or later.

The release notes say whether that build is signed and notarized. If macOS ever blocks an unsigned build, go to **System Settings → Privacy & Security** and click **Open Anyway**.

On first launch, click the library button at the top and choose the folder that holds your packs.

## Build from source
```
brew install cmake ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/SFMPlayer_artefacts/Release/Standalone/SFM Player.app"
```
The first configure downloads JUCE 8.0.14 into `build/_deps`. The default build is universal (arm64 + x86_64); add `-DCMAKE_OSX_ARCHITECTURES=arm64` for a faster native-only build.
The AU is at `build/SFMPlayer_artefacts/Release/AU/SFM Player.component`. To use it in a DAW, copy it to `~/Library/Audio/Plug-Ins/Components/`.

`scripts/package.sh <version>` builds the installer and a zip into `dist/` from a Release build.

## Making a release
Push a version tag and the [release workflow](.github/workflows/release.yml) does the rest. It builds a universal binary, validates the Audio Unit with `auval`, builds the installer and publishes a GitHub release:
```
git tag v0.2.0 && git push origin v0.2.0
```
Releases are signed with a Developer ID and notarized by Apple when the repository has the signing secrets (`MACOS_CERT_P12`, `MACOS_CERT_PASSWORD`, `APPLE_ID`, `APPLE_APP_PASSWORD`, `APPLE_TEAM_ID`). To set them, export your Developer ID certificate(s) from Keychain Access as one `.p12` and run `scripts/setup-notarization.sh` in Terminal. It prompts for everything and stores nothing on disk. The app and the Audio Unit are signed with *Developer ID Application*, notarized and stapled. If the `.p12` also contains a *Developer ID Installer* certificate, the `.pkg` is signed, notarized and stapled too. Without the secrets, builds are ad-hoc signed.

## How kits are found
Below the library folder, a pack is any folder with a `WAV/` folder (or, without one, a `…Kits` folder within two levels). Inside a pack, SFM Player looks a few levels down for folders whose names end in `Kits`. Below those, every folder that holds audio files is a kit. This covers the layouts the packs use:

```
808 From Mars/WAV/02. Kits/01. Clean Kit 01/*.wav
505 From Mars/WAV/02. Kits/505/01. Clean Kit/*.wav           (grouped kits)
SP1200 From Mars/WAV/Drums/Kits/<kit>/*.wav                  (drums inside WAV)
Essential WAV From Mars/Drums/02. Kits/<pack>/<kit>/*.wav    (no WAV folder)
```
If an SFZ file in the pack's `SFZ/` folder matches the kit name, its key order sets the pads and its `end=` trims the samples. Without one, pads are ordered by instrument: kick, snare, clap, rim, toms (low to high), hats (closed to open), cymbals, percussion, FX. Individual sounds come from folders with "Individual" in the name or ending in "Hits".

Each pack's cover art is read from `Docs/`, preferring an image with "art" in its name.

## Pack artwork
Each pack's cover (an image in `Docs/` with "art" in its name, such as `808 From Mars - Art.jpg`) is used throughout:
- The sidebar shows the current pack as a banner, with its kits over a blurred copy of the cover.
- Click the banner or the cover in the header, or press `P`, to open the **pack browser**: a wall of covers built for large libraries. Type to filter, use the arrow keys and Enter to pick, Esc to close. The backdrop takes on the blurred art of the pack under the mouse. Picking a pack loads its first kit.
- The cover also appears next to the kit name. The app's highlight colour is taken from the cover and fades over when you switch packs. Thumbnails are cached in `~/Library/Caches/SFM Player/art`.

## Individual sounds
The **Sounds** tab in the sidebar lists the current pack's `Individual Hits`. The chips filter by instrument (taken from the top-level folders), and the search box matches the name and the folder path, e.g. "tape decay". Selecting a sound plays it through a preview voice, so you can audition with the arrow keys.

- **Drag a sound onto a pad** to replace it, or press Return to put it on the selected pad.
- **Drop WAV/AIFF files from Finder** onto a pad. Several files fill consecutive pads.
- **Drag a pad onto another pad** to swap them, with their level/pan/tune/decay/choke settings. Hold Option to copy instead.
- Drag a sound or pad **out of the window** to copy the file into a DAW or Finder.
- **Right-click a pad** to revert it to the kit's sound, clear it, or show it in Finder.

Edited pads get a dot, and the header shows EDITED and a **Revert** button. Edits are saved with the app state or DAW session. Switching kits starts from the kit as mapped.

## My Kits (user kits)
Save any kit, edited or not, with **Save** (shown next to the kit name when it's edited), **⌘S**, or *Save kit as…* in the library menu (**⌘⇧S**). A user kit stores each pad's sample, SFZ trim and level/pan/tune/decay/choke settings in a small JSON file:

```
~/Music/SFM Player/Kits/<name>.sfmkit
```

User kits appear as the **My Kits** pack at the top of the library. ⌘S on a user kit overwrites it. Right-click a user kit in the kit list to rename it, show it in Finder, or move it to the Trash (the samples aren't touched). Sample paths are stored both as absolute paths and relative to the library folder, so kits still load if you move the library and point SFM Player at its new location. If samples can't be found, a warning appears under the pads.

## Playing
| | |
|---|---|
| Pads | Pad 1 is bottom-left (MPC layout). Click a pad to play and select it. |
| Keyboard | `Z X C V` / `A S D F` / `Q W E R` / `1 2 3 4` (bottom to top row). `[` and `]` step to the previous/next kit. |
| Browser | Pick a pack (banner or `P`), then a kit. Arrow keys in the kit list load kits as you move, so you can audition quickly. |
| MIDI | The standalone app opens every MIDI input automatically, including devices you plug in later. Pad 1 is note 36 (C1) by default; change it with the *Pad 1 =* menu (choose 60 to match the SFZ/Kontakt mapping). A program change selects kit N of the current pack. Note-offs are ignored (one-shots). |
| Per pad | Level, pan, tune (±24 st), decay, choke group. Hats start in choke group 1. These reset when you switch kits. |

## Code layout
- `Source/Library.*`: scans the folder tree for packs and kits (directories only, no audio is read)
- `Source/Kit.*`: loads a kit (SFZ parsing, instrument classification, waveform peaks)
- `Source/PluginProcessor.*`: the engine (32 voices, Hermite resampling, choke groups), parameters and state. It is plugin-ready: all 82 parameters can be automated and the kit path is saved in the host session.
- `Source/PluginEditor.*`: the UI
- `Source/PackArt.*`: loads cover artwork in the background, caches thumbnails and picks colours from them
- `Source/StandaloneMidi.*`: automatic MIDI input setup for the standalone app

Dev aid (test runs use separate preferences and never save state; `SFM_USER_KITS=<dir>` redirects My Kits): `SFM_SNAPSHOT=/tmp/ui.png "…/SFM Player.app/Contents/MacOS/SFM Player"` writes a screenshot of the UI.

## Support
If SFM Player is useful to you, you can [buy me a coffee](https://buymeacoffee.com/jenlun) ☕

## Licence and credits
SFM Player is free software, licensed under the [GNU Affero General Public License v3](LICENSE).

It is built with [JUCE](https://juce.com) (© Raw Material Software Limited), used under the AGPLv3. JUCE bundles code from FLAC, Ogg Vorbis, libjpeg, libpng, zlib, HarfBuzz, SheenBidi and Apple's AudioUnitSDK; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The app icon and the "My Kits" cover are drawn in code (`tools/make_icon.swift`, `Source/PackArt.cpp`). The repository contains no artwork or samples from Samples From Mars. "Samples From Mars" is used only to say which libraries the app works with.
