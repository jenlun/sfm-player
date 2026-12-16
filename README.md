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

## Playing
| | |
|---|---|
| Pads | Pad 1 is bottom-left (MPC layout). Click a pad to play and select it. Drag a pad to copy its WAV into your DAW or Finder. |
| Keyboard | `Z X C V` / `A S D F` / `Q W E R` / `1 2 3 4` (bottom to top row). `[` and `]` step to the previous/next kit. |
| Browser | Pick a pack, then a kit. Arrow keys in the kit list load kits as you move, so you can audition quickly. |
| MIDI | The standalone app opens every MIDI input automatically, including devices you plug in later. Pad 1 is note 36 (C1) by default; change it with the *Pad 1 =* menu (choose 60 to match the SFZ/Kontakt mapping). A program change selects kit N of the current pack. Note-offs are ignored (one-shots). |
| Per pad | Level, pan, tune (±24 st), decay, choke group. Hats start in choke group 1. These reset when you switch kits. |

## Code layout
- `Source/Library.*`: scans the folder tree for packs and kits (directories only, no audio is read)
- `Source/Kit.*`: loads a kit (SFZ parsing, instrument classification, waveform peaks)
- `Source/PluginProcessor.*`: the engine (32 voices, Hermite resampling, choke groups), parameters and state. It is plugin-ready: all 82 parameters can be automated and the kit path is saved in the host session.
- `Source/PluginEditor.*`: the UI
- `Source/StandaloneMidi.*`: automatic MIDI input setup for the standalone app

Dev aid: `SFM_SNAPSHOT=/tmp/ui.png "…/SFM Player.app/Contents/MacOS/SFM Player"` writes a screenshot of the UI.
