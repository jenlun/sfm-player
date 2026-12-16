#include "Kit.h"
#include "Library.h"
#include <regex>

namespace sfm
{

//==============================================================================
Classification classify (const juce::String& fileStem)
{
    auto tokens = juce::StringArray::fromTokens (fileStem.toLowerCase(), " _-", "");
    tokens.removeEmptyStrings();
    if (tokens.isEmpty())
        return { "?", Family::Other };

    const auto first = tokens[0];
    auto has = [&tokens] (std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (tokens.contains (w))
                return true;
        return false;
    };
    auto pos3 = [&] (const char* hi, const char* mid, const char* lo, const char* other)
    {
        if (has ({ "hi", "high" }))       return juce::String (hi);
        if (has ({ "mid", "med" }))       return juce::String (mid);
        if (has ({ "lo", "low" }))        return juce::String (lo);
        return juce::String (other);
    };

    if (first == "bd" || first == "kick" || first == "kik")   return { "BD", Family::Kick };
    if (first == "sd" || first == "snare")                    return { "SD", Family::Snare };
    if (first == "clap" || first == "cp")                     return { "CP", Family::Clap };
    if (first == "rim" || first == "rs" || first == "rimshot")return { "RS", Family::Rim };
    if (first == "tom")                                       return { pos3 ("HT", "MT", "LT", "TM"), Family::Tom };
    if (first == "ch")                                        return { "CH", Family::HiHat };
    if (first == "oh")                                        return { "OH", Family::HiHat };
    if (first == "hh" || first == "hat" || first == "hihat")
        return { has ({ "oh", "open" }) ? "OH" : has ({ "ch", "closed" }) ? "CH" : "HH", Family::HiHat };
    if (first == "ride")                                      return { "RD", Family::Cymbal };
    if (first == "crash")                                     return { "CR", Family::Cymbal };
    if (first.startsWith ("cym"))                             return { "CY", Family::Cymbal };
    if (first == "cowbell" || first == "cb")                  return { "CB", Family::Perc };
    if (first == "conga")                                     return { pos3 ("HC", "MC", "LC", "CG"), Family::Perc };
    if (first == "bongo")                                     return { pos3 ("HB", "MB", "LB", "BG"), Family::Perc };
    if (first.startsWith ("clave"))                           return { "CL", Family::Perc };
    if (first.startsWith ("marac"))                           return { "MA", Family::Perc };
    if (first == "shaker")                                    return { "SH", Family::Perc };
    if (first.startsWith ("tamb"))                            return { "TB", Family::Perc };
    if (first == "cabasa")                                    return { "CA", Family::Perc };
    if (first == "triangle")                                  return { "TR", Family::Perc };
    if (first == "guiro")                                     return { "GU", Family::Perc };
    if (first == "block" || first == "bell" || first == "perc") return { first.substring (0, 2).toUpperCase(), Family::Perc };
    if (first == "fx" || first == "laser" || first == "blip" || first == "zap" || first == "noise")
        return { "FX", Family::FX };

    return { first.substring (0, 3).toUpperCase(), Family::Other };
}

Family familyForCategory (const juce::String& folderName)
{
    const auto n = folderName.toLowerCase();
    auto has = [&n] (const char* w) { return n.contains (w); };
    if (has ("bass drum") || has ("kick"))                       return Family::Kick;
    if (has ("snare"))                                           return Family::Snare;
    if (has ("clap"))                                            return Family::Clap;
    if (has ("rim"))                                             return Family::Rim;
    if (has ("tom"))                                             return Family::Tom;
    if (has ("hh") || has ("hat"))                               return Family::HiHat;
    if (has ("cym") || has ("ride") || has ("crash"))            return Family::Cymbal;
    if (has ("fx") || has ("effect"))                            return Family::FX;
    if (has ("conga") || has ("bongo") || has ("clave") || has ("marac") || has ("cowbell") || has ("shaker")
        || has ("tamb") || has ("perc") || has ("block") || has ("bell") || has ("cabasa"))
        return Family::Perc;
    return Family::Other;
}

juce::String shortCategoryLabel (const juce::String& folderName)
{
    static const std::pair<const char*, const char*> names[] = {
        { "bass drum", "Kick" }, { "snare drum", "Snare" }, { "hand clap", "Clap" }, { "rim shot", "Rim" },
        { "closed hh", "CH" }, { "open hh", "OH" }, { "hi hat", "Hats" }, { "hihat", "Hats" },
        { "cymbal", "Cym" }, { "tambourine", "Tamb" }, { "percussion", "Perc" }, { "maracas", "Maraca" },
        { "low tom", "Lo Tom" }, { "low conga", "Lo Conga" }
    };
    const auto lower = folderName.toLowerCase().trim();
    for (auto& [from, to] : names)
        if (lower == from)
            return to;
    return folderName.trim();
}

//==============================================================================
namespace
{
    struct SfzRegion
    {
        juce::String sampleName;   // file name only
        int key = -1;
        juce::int64 end = -1;
    };

    int parseKey (const juce::String& v)
    {
        auto t = v.trim();
        if (t.containsOnly ("0123456789"))
            return t.getIntValue();

        // note names like c4 / C#3 / eb2 (SFZ uses C4 = 60)
        static const char* names[] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
        auto lower = t.toLowerCase().replace ("db", "c#").replace ("eb", "d#").replace ("gb", "f#")
                                     .replace ("ab", "g#").replace ("bb", "a#");
        for (int n = 11; n >= 0; --n)
            if (lower.startsWith (names[n]))
            {
                auto octave = lower.substring ((int) strlen (names[n]));
                if (octave.isNotEmpty() && octave.containsOnly ("-0123456789"))
                    return juce::jlimit (0, 127, (octave.getIntValue() + 1) * 12 + n);
            }
        return -1;
    }

    std::vector<SfzRegion> parseSfz (const juce::File& file)
    {
        std::vector<SfzRegion> regions;
        if (! file.existsAsFile())
            return regions;

        // drop // comments
        juce::StringArray lines;
        lines.addLines (file.loadFileAsString());
        for (auto& l : lines)
            if (auto c = l.indexOf ("//"); c >= 0)
                l = l.substring (0, c);
        const auto text = lines.joinIntoString ("\n");

        static const std::regex opcode (R"(([A-Za-z0-9_]+)=)");

        int start = text.indexOf ("<region>");
        while (start >= 0)
        {
            start += 8;
            auto next = text.indexOf (start, "<");
            auto body = text.substring (start, next < 0 ? text.length() : next).toStdString();

            SfzRegion r;
            int lokey = -1, keycenter = -1;
            std::vector<std::smatch> matches;
            for (auto it = std::sregex_iterator (body.begin(), body.end(), opcode); it != std::sregex_iterator(); ++it)
                matches.push_back (*it);

            for (size_t i = 0; i < matches.size(); ++i)
            {
                auto name = matches[i][1].str();
                auto valueStart = (size_t) (matches[i].position (0) + matches[i].length (0));
                auto valueEnd = i + 1 < matches.size() ? (size_t) matches[i + 1].position (0) : body.size();
                auto value = juce::String (body.substr (valueStart, valueEnd - valueStart)).trim();

                if (name == "sample")               r.sampleName = value.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false).trim();
                else if (name == "key")             r.key = parseKey (value);
                else if (name == "lokey")           lokey = parseKey (value);
                else if (name == "pitch_keycenter") keycenter = parseKey (value);
                else if (name == "end")             r.end = value.getLargeIntValue();
            }

            if (r.key < 0) r.key = lokey >= 0 ? lokey : keycenter;
            if (r.sampleName.isNotEmpty())
                regions.push_back (r);

            start = next < 0 ? -1 : text.indexOf (next, "<region>");
        }

        return regions;
    }

    std::vector<float> computePeaks (const juce::AudioBuffer<float>& audio, int bins)
    {
        std::vector<float> peaks ((size_t) bins, 0.0f);
        const int n = audio.getNumSamples();
        if (n == 0)
            return peaks;

        for (int b = 0; b < bins; ++b)
        {
            const int s0 = (int) ((juce::int64) n * b / bins);
            const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) n * (b + 1) / bins));
            float m = 0.0f;
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                m = juce::jmax (m, audio.getMagnitude (ch, s0, juce::jmin (s1, n) - s0));
            peaks[(size_t) b] = m;
        }
        return peaks;
    }
}

//==============================================================================
std::unique_ptr<KitData> loadKit (const juce::File& folder, const juce::File& sfz, juce::AudioFormatManager& formats)
{
    auto files = sortedChildren (folder, juce::File::findFiles, "*.wav;*.aif;*.aiff");
    if (files.isEmpty())
        return nullptr;

    struct Entry { juce::File file; Classification cls; int key; juce::int64 end; };
    std::vector<Entry> entries;

    const auto regions = parseSfz (sfz);
    for (auto& f : files)
    {
        Entry e { f, classify (f.getFileNameWithoutExtension()), -1, -1 };
        for (auto& r : regions)
            if (r.sampleName.equalsIgnoreCase (f.getFileName()))
            {
                e.key = r.key;
                e.end = r.end;
                break;
            }
        entries.push_back (e);
    }

    // SFZ-mapped samples first, in key order; then the rest grouped by instrument family.
    std::stable_sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b)
    {
        const bool am = a.key >= 0, bm = b.key >= 0;
        if (am != bm) return am;
        if (am)       return a.key < b.key;
        if (a.cls.family != b.cls.family)
            return (int) a.cls.family < (int) b.cls.family;
        // within a family: low to high toms/congas, closed before open hats
        static const juce::StringArray order { "LT", "MT", "TM", "HT", "CH", "HH", "OH", "CY", "RD", "CR",
                                               "LC", "MC", "CG", "HC", "LB", "MB", "BG", "HB" };
        const int ao = order.indexOf (a.cls.code), bo = order.indexOf (b.cls.code);
        if (ao != bo)
            return ao < bo;
        return a.file.getFileName().compareNatural (b.file.getFileName()) < 0;
    });

    auto kit = std::make_unique<KitData>();
    kit->folder = folder;
    kit->sfz = sfz;

    int pad = 0;
    for (auto& e : entries)
    {
        if (pad >= numPads)
        {
            ++kit->numSkipped;
            continue;
        }

        if (auto s = loadSample (e.file, formats, e.end))
        {
            s->sfzKey = e.key;
            kit->originalFiles[(size_t) pad] = e.file;
            kit->pads[(size_t) pad++] = std::move (s);
        }
    }

    return kit;
}

std::shared_ptr<PadSample> loadSample (const juce::File& file, juce::AudioFormatManager& formats, juce::int64 end)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return nullptr;

    auto length = reader->lengthInSamples;
    if (end > 0)
        length = juce::jmin (length, end + 1);
    length = juce::jmin (length, (juce::int64) (reader->sampleRate * 60.0)); // sanity cap: 60 s

    auto s = std::make_shared<PadSample>();
    const int channels = (int) juce::jlimit (1u, 2u, reader->numChannels);
    s->audio.setSize (channels, (int) length);
    reader->read (&s->audio, 0, (int) length, 0, true, channels > 1);
    s->sampleRate = reader->sampleRate;
    s->name = file.getFileNameWithoutExtension();
    const auto cls = classify (s->name);
    s->code = cls.code;
    s->family = cls.family;
    s->file = file;
    s->trimEnd = end > 0 ? end : -1;
    s->peaks = computePeaks (s->audio, 400);
    return s;
}

//==============================================================================
UserKit loadUserKit (const juce::File& file, juce::AudioFormatManager& formats, const juce::File& libraryRoot)
{
    UserKit result;
    const auto json = juce::JSON::parse (file);
    auto* root = json.getDynamicObject();
    if (root == nullptr)
        return result;

    auto kit = std::make_unique<KitData>();
    kit->name = file.getFileNameWithoutExtension();
    kit->folder = file;

    if (auto* pads = json["pads"].getArray())
    {
        for (int i = 0; i < juce::jmin (numPads, pads->size()); ++i)
        {
            const auto& p = pads->getReference (i);
            if (! p.isObject())
                continue;

            auto& s = result.settings[(size_t) i];
            s.level = (float) (double) p.getProperty ("level", 0.0);
            s.pan   = (float) (double) p.getProperty ("pan", 0.0);
            s.tune  = (float) (double) p.getProperty ("tune", 0.0);
            s.decay = (float) (double) p.getProperty ("decay", 1.0);
            s.choke = (int) p.getProperty ("choke", 0);

            juce::File sample (p.getProperty ("file", {}).toString());
            const auto relative = p.getProperty ("relative", {}).toString();
            if (! sample.existsAsFile() && relative.isNotEmpty() && libraryRoot.isDirectory())
                sample = libraryRoot.getChildFile (relative);
            if (! sample.existsAsFile())
            {
                ++result.missingFiles;
                continue;
            }

            if (auto loaded = loadSample (sample, formats, (juce::int64) p.getProperty ("end", -1)))
            {
                kit->originalFiles[(size_t) i] = sample;
                kit->pads[(size_t) i] = std::move (loaded);
            }
        }
    }

    result.kit = std::move (kit);
    return result;
}

bool saveUserKit (const juce::File& file, const KitData& kit, const std::array<PadSettings, numPads>& settings,
                  const juce::File& libraryRoot)
{
    juce::Array<juce::var> pads;
    for (int i = 0; i < numPads; ++i)
    {
        auto* s = kit.pads[(size_t) i].get();
        if (s == nullptr)
        {
            pads.add ({});
            continue;
        }

        auto* p = new juce::DynamicObject();
        p->setProperty ("file", s->file.getFullPathName());
        if (libraryRoot.isDirectory() && s->file.isAChildOf (libraryRoot))
            p->setProperty ("relative", s->file.getRelativePathFrom (libraryRoot));
        if (s->trimEnd > 0)
            p->setProperty ("end", s->trimEnd);
        const auto& st = settings[(size_t) i];
        auto tidy = [] (float v) { return std::round ((double) v * 100.0) / 100.0; };   // no float noise in the file
        p->setProperty ("level", tidy (st.level));
        p->setProperty ("pan", tidy (st.pan));
        p->setProperty ("tune", tidy (st.tune));
        p->setProperty ("decay", tidy (st.decay));
        p->setProperty ("choke", st.choke);
        pads.add (juce::var (p));
    }

    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "SFM Player kit");
    root->setProperty ("version", 1);
    if (kit.packName.isNotEmpty() && ! isUserKitFile (kit.folder))
        root->setProperty ("basedOn", kit.packName + " / " + kit.name);
    else if (kit.folder.existsAsFile())
        if (auto previous = juce::JSON::parse (kit.folder); previous.hasProperty ("basedOn"))
            root->setProperty ("basedOn", previous["basedOn"]);
    root->setProperty ("pads", pads);

    if (! file.getParentDirectory().createDirectory())
        return false;
    return file.replaceWithText (juce::JSON::toString (juce::var (root)));
}

} // namespace sfm
