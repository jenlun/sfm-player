#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <optional>

namespace ui
{

/** A pack's cover artwork, scaled down, plus colours picked from it. */
struct PackArt
{
    juce::Image thumb;      // square, thumbSize px; invalid if the pack has no artwork
    juce::Image blurred;    // small, heavily blurred version for backdrops (draw it scaled up)
    juce::Colour accent;    // the cover's most prominent vivid colour, made readable on dark backgrounds
    juce::Colour base;      // the cover's most common colour
};

/** Loads pack artwork on a background thread. Thumbnails are cached on disk, so large covers
    (some are 3000 px / 5 MB) are only decoded once. Sends a change message when new art is ready. */
class ArtCache : public juce::ChangeBroadcaster,
                 private juce::Thread
{
public:
    static constexpr int thumbSize = 256;

    ArtCache();
    ~ArtCache() override;

    /** Returns the art if loaded (thumb may be invalid if the pack has none); otherwise queues it and returns nothing. */
    std::optional<PackArt> get (const juce::File& packFolder);

    /** Finds the cover image of a pack: an image in Docs/ with "art" in its name, else any image in Docs/ or the pack folder. */
    static juce::File findArtwork (const juce::File& packFolder);

    /** Packs in this folder get a generated cover instead of artwork from disk. */
    juce::File userKitsFolder;

private:
    void run() override;
    static PackArt load (const juce::File& packFolder);
    static void pickColours (PackArt&);

    juce::CriticalSection lock;
    std::map<juce::String, PackArt> loaded;
    juce::StringArray queue;
    juce::WaitableEvent wake;
};

} // namespace ui
