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

/** Family for an Individual Hits folder name like "Bass Drum", "Closed HH" or "Tambourine". */
Family familyForCategory (const juce::String& folderName);

/** Short chip label for an Individual Hits folder: "Bass Drum" -> "Kick", "Closed HH" -> "CH". */
juce::String shortCategoryLabel (const juce::String& folderName);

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
    juce::int64 trimEnd = -1;         // SFZ end point used when loading (-1 = whole file)
    std::vector<float> peaks;         // abs peak per bin, for drawing the waveform
};

/** A loaded kit: up to 16 pads. Immutable once built, shared between UI and audio.
    Editing a pad builds a new KitData that shares the untouched samples. */
struct KitData
{
    juce::String name, packName;
    juce::File folder, sfz;
    std::array<std::shared_ptr<const PadSample>, numPads> pads;
    std::array<juce::File, numPads> originalFiles;   // what the kit had on each pad when loaded
    int numSkipped = 0;   // files that didn't fit on the 16 pads

    juce::File padFile (int i) const           { return pads[(size_t) i] != nullptr ? pads[(size_t) i]->file : juce::File(); }
    bool isPadModified (int i) const           { return padFile (i) != originalFiles[(size_t) i]; }
    bool isModified() const
    {
        for (int i = 0; i < numPads; ++i)
            if (isPadModified (i))
                return true;
        return false;
    }
};

/** Loads one sample. `end` (inclusive sample index, from an SFZ) trims it if >= 0. */
std::shared_ptr<PadSample> loadSample (const juce::File&, juce::AudioFormatManager&, juce::int64 end = -1);

//==============================================================================
/** User kits: a JSON file (.sfmkit) listing each pad's sample and settings. */
constexpr const char* userKitExtension = ".sfmkit";

struct PadSettings
{
    float level = 0.0f, pan = 0.0f, tune = 0.0f, decay = 1.0f;
    int choke = 0;
};

struct UserKit
{
    std::unique_ptr<KitData> kit;
    std::array<PadSettings, numPads> settings;
    int missingFiles = 0;   // samples that couldn't be found
};

inline bool isUserKitFile (const juce::File& f)   { return f.hasFileExtension (userKitExtension); }

/** Reads a user kit. Sample paths are tried as stored, then relative to `libraryRoot`. */
UserKit loadUserKit (const juce::File& file, juce::AudioFormatManager&, const juce::File& libraryRoot);

/** Writes a user kit. Returns false if the file couldn't be written. */
bool saveUserKit (const juce::File& file, const KitData&, const std::array<PadSettings, numPads>&,
                  const juce::File& libraryRoot);

/** Reads all samples of a kit folder. Uses the SFZ (if it exists) for pad order and trim points,
    otherwise orders pads by instrument family. */
std::unique_ptr<KitData> loadKit (const juce::File& folder, const juce::File& sfz, juce::AudioFormatManager&);

} // namespace sfm
