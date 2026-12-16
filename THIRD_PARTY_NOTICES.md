# SFM Player: licence and third-party notices

SFM Player
Copyright (C) 2026 Jens Lundberg

This program is free software: you can redistribute it and/or modify it under the terms of the
GNU Affero General Public License as published by the Free Software Foundation, version 3.
This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License (LICENSE) for details.
Source code: https://github.com/jenlun/sfm-player

## Not affiliated with Samples From Mars

SFM Player is an unofficial, independent project. It is not affiliated with, sponsored or endorsed
by Samples From Mars. "Samples From Mars" and the pack names are used only to describe which
sample libraries the software can read. No samples, artwork or other content from Samples From Mars
are included in this repository or in the released builds; the app reads packs the user owns.

## JUCE

SFM Player is built with the JUCE framework (https://juce.com), used under the GNU AGPLv3.
Copyright (c) Raw Material Software Limited.
JUCE is distributed WITHOUT ANY WARRANTY. Source: https://github.com/juce-framework/JUCE (version 8.0.14).

## Code bundled with JUCE and compiled into SFM Player

| Component | Licence |
|---|---|
| Apple AudioUnitSDK | Apache License 2.0 |
| FLAC (libFLAC) | BSD 3-Clause, Copyright (C) Josh Coalson and Xiph.Org Foundation |
| Ogg Vorbis (libogg, libvorbis) | BSD 3-Clause, Copyright (C) Xiph.Org Foundation |
| libjpeg | Independent JPEG Group licence. This software is based in part on the work of the Independent JPEG Group. |
| libpng | PNG Reference Library License / zlib licence |
| zlib | zlib licence, Copyright (C) Jean-loup Gailly and Mark Adler |
| HarfBuzz | "Old MIT" licence |
| SheenBidi | Apache License 2.0 |

The full licence texts are in the JUCE source tree (`LICENSE.md` and the files it links to under
`modules/`), which the build downloads into `build/_deps/juce-src`.

## Tools used in the build

CMake (BSD 3-Clause) and Ninja (Apache 2.0) are used to build the software but are not part of it.
