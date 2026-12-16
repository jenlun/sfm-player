#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <memory>

namespace sfm
{

constexpr int numPads = 16;

/** Instrument families, in default pad order. */
enum class Family { Kick, Snare, Clap, Rim, Tom, HiHat, Cymbal, Perc, FX, Other };

struct Classification
{
    juce::String code;   // short label: BD, SD, CH, OH, LT ...
    Family family = Family::Other;
};

/** Guesses the instrument from a file name like "Tom Low B 808 11" or "HH 606 Dust OH Vinyl". */
Classification classify (const juce::String& fileStem);

/** One loaded, immutable sample on a pad. */
struct PadSample
{
    juce::AudioBuffer<float> audio;   // 1 or 2 channels, trimmed to the SFZ end point if given
    double sampleRate = 44100.0;
    juce::String name;                // file name without extension
    juce::String code;
    Family family = Family::Other;
    juce::File file;
    int sfzKey = -1;
    std::vector<float> peaks;         // abs peak per bin, for drawing the waveform
};

/** A loaded kit: up to 16 pads. Immutable once built, shared between UI and audio. */
struct KitData
{
    juce::String name, packName;
    juce::File folder, sfz;
    std::array<std::unique_ptr<PadSample>, numPads> pads;
    int numSkipped = 0;   // files that didn't fit on the 16 pads
};

/** Reads all samples of a kit folder. Uses the SFZ (if it exists) for pad order and trim points,
    otherwise orders pads by instrument family. */
std::unique_ptr<KitData> loadKit (const juce::File& folder, const juce::File& sfz, juce::AudioFormatManager&);

} // namespace sfm
