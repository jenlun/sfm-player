# SFM Player

A simple drum instrument for Samples From Mars kits. Point it at the folder that holds your SFM packs, browse packs and kits, and play the 16 pads with the mouse, your computer keyboard or MIDI.

Built with JUCE. The same code builds a **standalone app** and an **AU plugin**.

## Build
```
brew install cmake ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build
open "build/SFMPlayer_artefacts/Release/Standalone/SFM Player.app"
```
The first configure downloads JUCE 8.0.14 into `build/_deps`.
The AU is at `build/SFMPlayer_artefacts/Release/AU/SFM Player.component`. To use it in a DAW, copy it to `~/Library/Audio/Plug-Ins/Components/`.

## How kits are found
Any folder below the library root (up to 4 levels deep) that contains a `WAV/` folder counts as a pack. Every folder inside `WAV/<…>Kits/` that contains audio files is a kit:

```
808 From Mars/
  WAV/02. Kits/01. Clean Kit 01/*.wav   -> kit "Clean Kit 01"
  SFZ/.../Clean Kit 01 - 808.sfz         -> pad order + trim points (optional)
```
If an SFZ file matches the kit, its key order sets the pads and its `end=` trims the samples. Without one, pads are ordered by instrument: kick, snare, clap, rim, toms (low to high), hats (closed to open), cymbals, percussion, FX.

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
