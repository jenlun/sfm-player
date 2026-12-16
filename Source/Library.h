#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace sfm
{

/** One kit folder inside a pack, e.g. ".../WAV/02. Kits/01. Clean Kit 01". */
struct KitRef
{
    juce::String name;      // "Clean Kit 01" (number prefix stripped)
    juce::String packName;  // "808 From Mars"
    juce::File folder;
    juce::File sfz;         // matching SFZ mapping, may not exist
    int number = 0;         // from the "NN. " prefix, 0 if none
};

/** A Samples From Mars style pack: a folder containing WAV/<something>Kits/<kit>/. */
struct Pack
{
    juce::String name;
    juce::File folder;
    std::vector<KitRef> kits;
};

/** Strips a leading "NN. " and optionally returns the number. */
juce::String stripNumberPrefix (const juce::String& s, int* numberOut = nullptr);

/** Folder listing sorted naturally (so "2" sorts before "10"), hidden entries skipped. */
juce::Array<juce::File> sortedChildren (const juce::File& dir, int whatToLookFor, const juce::String& pattern = "*");

/** Scans a root folder for packs and their kits. Only directory listings, no audio is read. */
class Library
{
public:
    void scan (const juce::File& root);

    const juce::File& getRoot() const noexcept            { return root; }
    const std::vector<Pack>& getPacks() const noexcept    { return packs; }
    bool isEmpty() const noexcept                         { return packs.empty(); }

    /** Finds a kit by folder. Returns {packIndex, kitIndex} or {-1,-1}. */
    std::pair<int, int> find (const juce::File& kitFolder) const;

    const KitRef* get (int pack, int kit) const;

    /** Steps through all kits of all packs in order, wrapping around. */
    const KitRef* step (const juce::File& fromKitFolder, int delta) const;

private:
    void findPacks (const juce::File& dir, int depth);
    void addPack (const juce::File& packDir);

    juce::File root;
    std::vector<Pack> packs;
};

} // namespace sfm
