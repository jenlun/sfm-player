#include "Library.h"

namespace sfm
{

juce::String stripNumberPrefix (const juce::String& s, int* numberOut)
{
    auto t = s.trimStart();
    int digits = 0;
    while (digits < t.length() && juce::CharacterFunctions::isDigit (t[digits]))
        ++digits;

    if (digits > 0 && digits < t.length() && t[digits] == '.')
    {
        if (numberOut != nullptr)
            *numberOut = t.substring (0, digits).getIntValue();
        return t.substring (digits + 1).trim();
    }

    if (numberOut != nullptr)
        *numberOut = 0;
    return t.trim();
}

juce::Array<juce::File> sortedChildren (const juce::File& dir, int whatToLookFor, const juce::String& pattern)
{
    auto files = dir.findChildFiles (whatToLookFor, false, pattern, juce::File::FollowSymlinks::noCycles);
    files.removeIf ([] (const juce::File& f) { return f.getFileName().startsWithChar ('.'); });
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareNatural (b.getFileName()) < 0;
    });
    return files;
}

static const juce::String audioPattern = "*.wav;*.aif;*.aiff";

void Library::scan (const juce::File& newRoot)
{
    root = newRoot;
    packs.clear();

    if (root.isDirectory())
        findPacks (root, 0);

    std::sort (packs.begin(), packs.end(), [] (const Pack& a, const Pack& b)
    {
        return a.name.compareNatural (b.name) < 0;
    });
}

void Library::findPacks (const juce::File& dir, int depth)
{
    if (dir.getChildFile ("WAV").isDirectory())
    {
        addPack (dir);
        return;
    }

    if (depth >= 4)
        return;

    for (auto& sub : sortedChildren (dir, juce::File::findDirectories))
        findPacks (sub, depth + 1);
}

void Library::addPack (const juce::File& packDir)
{
    Pack pack;
    pack.name = packDir.getFileName();
    pack.folder = packDir;

    auto sfzFiles = packDir.getChildFile ("SFZ").findChildFiles (juce::File::findFiles, true, "*.sfz");

    auto findSfz = [&sfzFiles] (const juce::String& kitName)
    {
        for (auto& f : sfzFiles)
        {
            auto stem = f.getFileNameWithoutExtension();
            if (stem.equalsIgnoreCase (kitName) || stem.startsWithIgnoreCase (kitName + " -"))
                return f;
        }
        return juce::File();
    };

    for (auto& group : sortedChildren (packDir.getChildFile ("WAV"), juce::File::findDirectories))
    {
        if (! stripNumberPrefix (group.getFileName()).endsWithIgnoreCase ("Kits"))
            continue;

        for (auto& kitDir : sortedChildren (group, juce::File::findDirectories))
        {
            if (sortedChildren (kitDir, juce::File::findFiles, audioPattern).isEmpty())
                continue;

            KitRef kit;
            kit.name = stripNumberPrefix (kitDir.getFileName(), &kit.number);
            kit.packName = pack.name;
            kit.folder = kitDir;
            kit.sfz = findSfz (kit.name);
            pack.kits.push_back (std::move (kit));
        }
    }

    if (! pack.kits.empty())
        packs.push_back (std::move (pack));
}

SoundIndex scanSounds (const juce::File& packFolder)
{
    SoundIndex index;
    for (auto& group : sortedChildren (packFolder.getChildFile ("WAV"), juce::File::findDirectories))
    {
        const auto groupName = stripNumberPrefix (group.getFileName());
        if (! (groupName.containsIgnoreCase ("Individual") || groupName.endsWithIgnoreCase ("Hits")
               || groupName.containsIgnoreCase ("One Shot")))
            continue;

        for (auto& categoryDir : sortedChildren (group, juce::File::findDirectories))
        {
            const auto category = stripNumberPrefix (categoryDir.getFileName());
            auto files = categoryDir.findChildFiles (juce::File::findFiles, true, audioPattern, juce::File::FollowSymlinks::noCycles);
            files.removeIf ([] (const juce::File& f) { return f.getFileName().startsWithChar ('.'); });
            if (files.isEmpty())
                continue;

            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
            {
                return a.getFullPathName().compareNatural (b.getFullPathName()) < 0;
            });

            index.categories.addIfNotAlreadyThere (category);
            for (auto& f : files)
            {
                juce::StringArray parts;
                for (auto dir = f.getParentDirectory(); dir != categoryDir && dir.isAChildOf (categoryDir); dir = dir.getParentDirectory())
                    parts.insert (0, stripNumberPrefix (dir.getFileName()));
                index.sounds.push_back ({ f, f.getFileNameWithoutExtension(), category, parts.joinIntoString (" / ") });
            }
        }
    }
    return index;
}

std::pair<int, int> Library::find (const juce::File& kitFolder) const
{
    for (int p = 0; p < (int) packs.size(); ++p)
        for (int k = 0; k < (int) packs[(size_t) p].kits.size(); ++k)
            if (packs[(size_t) p].kits[(size_t) k].folder == kitFolder)
                return { p, k };
    return { -1, -1 };
}

const KitRef* Library::get (int pack, int kit) const
{
    if (pack < 0 || pack >= (int) packs.size())
        return nullptr;
    auto& kits = packs[(size_t) pack].kits;
    if (kit < 0 || kit >= (int) kits.size())
        return nullptr;
    return &kits[(size_t) kit];
}

const KitRef* Library::step (const juce::File& fromKitFolder, int delta) const
{
    std::vector<const KitRef*> all;
    for (auto& p : packs)
        for (auto& k : p.kits)
            all.push_back (&k);

    if (all.empty())
        return nullptr;

    int current = -1;
    for (int i = 0; i < (int) all.size(); ++i)
        if (all[(size_t) i]->folder == fromKitFolder)
            current = i;

    if (current < 0)
        return all.front();

    auto n = (int) all.size();
    return all[(size_t) (((current + delta) % n + n) % n)];
}

} // namespace sfm
