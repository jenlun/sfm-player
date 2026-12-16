#include "Library.h"
#include "Kit.h"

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

    addUserPack();
}

juce::File Library::userKitsFolder()
{
    // SFM_USER_KITS overrides the location (used by tests so they don't touch ~/Music)
    if (auto dir = juce::SystemStats::getEnvironmentVariable ("SFM_USER_KITS", {}); juce::File::isAbsolutePath (dir))
        return juce::File (dir);
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("SFM Player").getChildFile ("Kits");
}

bool Library::isUserPack (int pack) const
{
    return pack >= 0 && pack < (int) packs.size() && packs[(size_t) pack].folder == userKitsFolder();
}

void Library::addUserPack()
{
    Pack pack;
    pack.name = userPackName;
    pack.folder = userKitsFolder();
    for (auto& f : sortedChildren (pack.folder, juce::File::findFiles, juce::String ("*") + userKitExtension))
    {
        KitRef kit;
        kit.name = f.getFileNameWithoutExtension();
        kit.packName = pack.name;
        kit.folder = f;
        pack.kits.push_back (std::move (kit));
    }

    if (! pack.kits.empty())
        packs.insert (packs.begin(), std::move (pack));   // My Kits first
}

void Library::refreshUserKits()
{
    packs.erase (std::remove_if (packs.begin(), packs.end(), [] (const Pack& p) { return p.folder == userKitsFolder(); }),
                 packs.end());
    addUserPack();
}

//==============================================================================
// Pack layouts seen in the wild:
//   Pack/WAV/02. Kits/<kit>/*.wav                  (808, 909, Vinyl ...)
//   Pack/WAV/02. Kits/<group>/<kit>/*.wav          (505, 606, 707, DMX, Vinyl Drums)
//   Pack/WAV/Drums/02. Kits/<kit>/*.wav            (S612, SP1200, S950)
//   Pack/WAV/One Shots/Kits/<kit>/*.wav            (CR78)
//   Pack/Drums/02. Kits/<source pack>/<kit>/*.wav  (Essential WAV, no WAV folder)
// So: look a few levels down for "...Kits" folders, and below those, any folder holding audio is a kit.

static bool isKitsFolder (const juce::File& d)
{
    return stripNumberPrefix (d.getFileName()).endsWithIgnoreCase ("Kits");
}

static bool isHitsFolder (const juce::File& d)
{
    const auto n = stripNumberPrefix (d.getFileName());
    return n.containsIgnoreCase ("Individual") || n.endsWithIgnoreCase ("Hits");
}

static bool hasAudio (const juce::File& d)
{
    return ! sortedChildren (d, juce::File::findFiles, audioPattern).isEmpty();
}

/** Folders below `dir` (at most `depth` levels) that match; doesn't look inside a match. */
static void findFolders (const juce::File& dir, int depth, const std::function<bool (const juce::File&)>& matches,
                         juce::Array<juce::File>& out)
{
    for (auto& sub : sortedChildren (dir, juce::File::findDirectories))
    {
        if (matches (sub))
            out.add (sub);
        else if (depth > 1)
            findFolders (sub, depth - 1, matches, out);
    }
}

static juce::File contentRoot (const juce::File& pack)
{
    auto wav = pack.getChildFile ("WAV");
    return wav.isDirectory() ? wav : pack;
}

static juce::String relativeLabel (const juce::File& from, const juce::File& to)
{
    juce::StringArray parts;
    for (auto d = to; d != from && d.isAChildOf (from); d = d.getParentDirectory())
        parts.insert (0, stripNumberPrefix (d.getFileName()));
    return parts.joinIntoString (" / ");
}

void Library::findPacks (const juce::File& dir, int depth)
{
    if (dir.getChildFile ("WAV").isDirectory())
    {
        addPack (dir);
        return;
    }

    if (depth > 0)
    {
        juce::Array<juce::File> kitRoots;
        findFolders (dir, 2, isKitsFolder, kitRoots);
        if (! kitRoots.isEmpty())
        {
            addPack (dir);
            return;
        }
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

    juce::Array<juce::File> kitRoots;
    findFolders (contentRoot (packDir), 3, isKitsFolder, kitRoots);

    std::function<void (const juce::File&, const juce::File&, int)> collect;
    collect = [&] (const juce::File& kitRoot, const juce::File& dir, int depth)
    {
        for (auto& sub : sortedChildren (dir, juce::File::findDirectories))
        {
            if (hasAudio (sub))
            {
                KitRef kit;
                kit.name = stripNumberPrefix (sub.getFileName(), &kit.number);
                kit.group = relativeLabel (kitRoot, sub.getParentDirectory());
                kit.packName = pack.name;
                kit.folder = sub;
                kit.sfz = findSfz (kit.name);
                pack.kits.push_back (std::move (kit));
            }
            else if (depth > 1)
            {
                collect (kitRoot, sub, depth - 1);
            }
        }
    };

    for (auto& kitRoot : kitRoots)
        collect (kitRoot, kitRoot, 3);

    if (! pack.kits.empty())
        packs.push_back (std::move (pack));
}

SoundIndex scanSounds (const juce::File& packFolder)
{
    SoundIndex index;
    juce::Array<juce::File> hitRoots;
    findFolders (contentRoot (packFolder), 3, isHitsFolder, hitRoots);

    for (auto& group : hitRoots)
    {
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
                index.sounds.push_back ({ f, f.getFileNameWithoutExtension(), category,
                                          relativeLabel (categoryDir, f.getParentDirectory()) });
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
