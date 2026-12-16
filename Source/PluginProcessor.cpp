#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier kLibraryRoot ("libraryRoot"), kKitFolder ("kitFolder"),
                           kBaseNote ("baseNote"), kMidiChannel ("midiChannel"), kPads ("PADS");
    const char* const padParamNames[] = { "level", "pan", "tune", "decay", "choke" };

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;

        auto dbText = [] (float v, int) { return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB"; };
        auto pctText = [] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; };
        auto panText = [] (float v, int)
        {
            auto p = roundToInt (v * 100.0f);
            return p == 0 ? String ("C") : p < 0 ? "L" + String (-p) : "R" + String (p);
        };
        auto stText = [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; };

        NormalisableRange<float> masterRange (-60.0f, 6.0f, 0.1f);
        masterRange.setSkewForCentre (-12.0f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master", masterRange, -6.0f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "velsens", 1 }, "Velocity Sensitivity",
                                                           NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));

        for (int i = 0; i < sfm::numPads; ++i)
        {
            const auto pad = "Pad " + String (i + 1) + " ";
            NormalisableRange<float> levelRange (-60.0f, 12.0f, 0.1f);
            levelRange.setSkewForCentre (-9.0f);

            auto group = std::make_unique<AudioProcessorParameterGroup> ("pad" + String (i + 1), pad.trim(), "|");
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { SFMPlayerProcessor::padParamID (i, "level"), 1 },
                             pad + "Level", levelRange, 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { SFMPlayerProcessor::padParamID (i, "pan"), 1 },
                             pad + "Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                             AudioParameterFloatAttributes().withStringFromValueFunction (panText)));
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { SFMPlayerProcessor::padParamID (i, "tune"), 1 },
                             pad + "Tune", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                             AudioParameterFloatAttributes().withStringFromValueFunction (stText)));
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { SFMPlayerProcessor::padParamID (i, "decay"), 1 },
                             pad + "Decay", NormalisableRange<float> (0.02f, 1.0f, 0.01f), 1.0f,
                             AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
            group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { SFMPlayerProcessor::padParamID (i, "choke"), 1 },
                             pad + "Choke Group", StringArray { "Off", "1", "2", "3", "4" }, 0));
            layout.add (std::move (group));
        }
        return layout;
    }
}

juce::String SFMPlayerProcessor::padParamID (int pad, const char* what)
{
    return "p" + juce::String (pad + 1) + "_" + what;
}

//==============================================================================
SFMPlayerProcessor::SFMPlayerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "SFMPlayer", createLayout())
{
    formats.registerBasicFormats();

    masterParam = params.getRawParameterValue ("master");
    velSensParam = params.getRawParameterValue ("velsens");
    for (int i = 0; i < sfm::numPads; ++i)
        padParams[(size_t) i] = { params.getRawParameterValue (padParamID (i, "level")),
                                  params.getRawParameterValue (padParamID (i, "pan")),
                                  params.getRawParameterValue (padParamID (i, "tune")),
                                  params.getRawParameterValue (padParamID (i, "decay")),
                                  params.getRawParameterValue (padParamID (i, "choke")) };

    // A fresh instance starts on the last used library + kit. A host/standalone state restore overrides this.
    auto& settings = *prefs().getUserSettings();
    baseNote = settings.getIntValue (kBaseNote.toString(), 36);
    library.scan (juce::File (settings.getValue (kLibraryRoot.toString())));

    auto [p, k] = library.find (juce::File (settings.getValue (kKitFolder.toString())));
    if (auto* kit = p >= 0 ? library.get (p, k) : library.get (0, 0))
        loadKit (*kit);
}

SFMPlayerProcessor::~SFMPlayerProcessor()
{
    cancelPendingUpdate();
}

juce::ApplicationProperties& SFMPlayerProcessor::prefs()
{
    if (appProperties == nullptr)
    {
        juce::PropertiesFile::Options o;
        // test runs (SFM_SNAPSHOT) use their own preferences so they never change the user's
        const bool testRun = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT", {}).isNotEmpty();
        o.applicationName = testRun ? "SFM Player Test" : "SFM Player";
        o.folderName = "SFM Player";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        appProperties = std::make_unique<juce::ApplicationProperties>();
        appProperties->setStorageParameters (o);
    }
    return *appProperties;
}

//==============================================================================
void SFMPlayerProcessor::setLibraryRoot (const juce::File& root)
{
    prefs().getUserSettings()->setValue (kLibraryRoot.toString(), root.getFullPathName());
    prefs().saveIfNeeded();
    params.state.setProperty (kLibraryRoot, root.getFullPathName(), nullptr);
    library.scan (root);

    if (currentKit == nullptr || library.find (currentKit->folder).first < 0)
        if (auto* kit = library.get (0, 0))
            loadKit (*kit);

    sendChangeMessage();
}

void SFMPlayerProcessor::rescanLibrary()
{
    library.scan (library.getRoot());
    sendChangeMessage();
}

bool SFMPlayerProcessor::loadKit (const sfm::KitRef& ref, bool resetParams)
{
    std::unique_ptr<sfm::KitData> loaded;
    std::optional<std::array<sfm::PadSettings, sfm::numPads>> storedSettings;
    missingSamples = 0;
    if (sfm::isUserKitFile (ref.folder))
    {
        auto userKit = sfm::loadUserKit (ref.folder, formats, library.getRoot());
        loaded = std::move (userKit.kit);
        storedSettings = userKit.settings;
        missingSamples = userKit.missingFiles;
    }
    else
    {
        loaded = sfm::loadKit (ref.folder, ref.sfz, formats);
    }
    if (loaded == nullptr)
        return false;

    loaded->name = ref.name;
    loaded->packName = ref.packName;
    std::shared_ptr<const sfm::KitData> kit (std::move (loaded));

    {
        const juce::SpinLock::ScopedLockType lock (engineLock);
        for (auto& v : voices)
            v.active = false;
        engineKit = kit.get();
    }
    currentKit = kit;   // the previous kit is freed here, on this thread, after the engine let go of it

    if (resetParams)
    {
        if (storedSettings)
            applyPadSettings (*storedSettings);   // a user kit brings its own pad settings
        else
            resetPadParameters (*kit);
    }

    params.state.setProperty (kKitFolder, ref.folder.getFullPathName(), nullptr);
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        prefs().getUserSettings()->setValue (kKitFolder.toString(), ref.folder.getFullPathName());
        prefs().saveIfNeeded();
    }
    sendChangeMessage();
    return true;
}

void SFMPlayerProcessor::resetPadParameters (const sfm::KitData& kit)
{
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = params.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    for (int i = 0; i < sfm::numPads; ++i)
    {
        auto* s = kit.pads[(size_t) i].get();
        set (padParamID (i, "level"), 0.0f);
        set (padParamID (i, "pan"), 0.0f);
        set (padParamID (i, "tune"), 0.0f);
        set (padParamID (i, "decay"), 1.0f);
        // Open and closed hats cut each other off, like on the real machine.
        set (padParamID (i, "choke"), s != nullptr && s->family == sfm::Family::HiHat ? 1.0f : 0.0f);
    }
}

void SFMPlayerProcessor::stepKit (int delta)
{
    if (auto* kit = library.step (currentKit != nullptr ? currentKit->folder : juce::File(), delta))
        loadKit (*kit);
}

void SFMPlayerProcessor::handleAsyncUpdate()
{
    // MIDI program change: select kit N of the current pack.
    const int program = pendingProgram.exchange (-1);
    if (program < 0 || currentKit == nullptr)
        return;

    auto [p, k] = library.find (currentKit->folder);
    juce::ignoreUnused (k);
    if (auto* kit = library.get (p, program))
        loadKit (*kit);
}

void SFMPlayerProcessor::setBaseNote (int note)
{
    baseNote = juce::jlimit (0, 127 - sfm::numPads + 1, note);
    params.state.setProperty (kBaseNote, baseNote.load(), nullptr);
    prefs().getUserSettings()->setValue (kBaseNote.toString(), baseNote.load());
    sendChangeMessage();
}

void SFMPlayerProcessor::setMidiChannel (int ch)
{
    midiChannel = juce::jlimit (0, 16, ch);
    params.state.setProperty (kMidiChannel, midiChannel.load(), nullptr);
}

void SFMPlayerProcessor::triggerPad (int pad, float velocity)
{
    if (pad >= 0 && pad < sfm::numPads)
        uiTriggers[(size_t) pad].store (juce::jlimit (0.01f, 1.0f, velocity));
}

//==============================================================================
void SFMPlayerProcessor::commitPads (const std::array<std::shared_ptr<const sfm::PadSample>, sfm::numPads>& pads)
{
    if (currentKit == nullptr)
        return;

    auto kit = std::make_shared<sfm::KitData> (*currentKit);
    kit->pads = pads;

    {
        const juce::SpinLock::ScopedLockType lock (engineLock);
        // stop voices whose sample is leaving the kit; everything else keeps ringing
        for (auto& v : voices)
            if (v.active && v.pad != previewSlot
                && std::none_of (pads.begin(), pads.end(), [&v] (const auto& p) { return p.get() == v.sample; }))
                v.active = false;
        engineKit = kit.get();
    }
    currentKit = kit;
    sendChangeMessage();
}

std::array<float, 5> SFMPlayerProcessor::getPadParameterValues (int pad) const
{
    std::array<float, 5> values {};
    for (size_t k = 0; k < values.size(); ++k)
        values[k] = params.getRawParameterValue (padParamID (pad, padParamNames[k]))->load();
    return values;
}

void SFMPlayerProcessor::setPadParameterValues (int pad, const std::array<float, 5>& values)
{
    for (size_t k = 0; k < values.size(); ++k)
        if (auto* p = params.getParameter (padParamID (pad, padParamNames[k])))
            p->setValueNotifyingHost (p->convertTo0to1 (values[k]));
}

void SFMPlayerProcessor::copyPadParameters (int from, int to)
{
    setPadParameterValues (to, getPadParameterValues (from));
}

bool SFMPlayerProcessor::replacePad (int pad, const juce::File& file)
{
    if (currentKit == nullptr || pad < 0 || pad >= sfm::numPads)
        return false;
    auto sample = sfm::loadSample (file, formats);
    if (sample == nullptr)
        return false;

    auto pads = currentKit->pads;
    pads[(size_t) pad] = sample;
    commitPads (pads);
    return true;
}

void SFMPlayerProcessor::movePad (int from, int to, bool copy)
{
    if (currentKit == nullptr || from == to || juce::jmin (from, to) < 0 || juce::jmax (from, to) >= sfm::numPads)
        return;

    auto pads = currentKit->pads;
    if (copy)
    {
        pads[(size_t) to] = pads[(size_t) from];
        copyPadParameters (from, to);
    }
    else
    {
        std::swap (pads[(size_t) from], pads[(size_t) to]);
        const auto a = getPadParameterValues (from), b = getPadParameterValues (to);
        setPadParameterValues (from, b);
        setPadParameterValues (to, a);
    }
    commitPads (pads);
}

void SFMPlayerProcessor::clearPad (int pad)
{
    if (currentKit == nullptr || pad < 0 || pad >= sfm::numPads)
        return;
    auto pads = currentKit->pads;
    pads[(size_t) pad] = nullptr;
    commitPads (pads);
}

void SFMPlayerProcessor::revertPad (int pad)
{
    if (currentKit == nullptr || pad < 0 || pad >= sfm::numPads)
        return;
    // the original kit gives us the sample exactly as mapped (incl. SFZ trim)
    auto original = isUserKit() ? sfm::loadUserKit (currentKit->folder, formats, library.getRoot()).kit
                                : sfm::loadKit (currentKit->folder, currentKit->sfz, formats);
    if (original != nullptr)
    {
        auto pads = currentKit->pads;
        pads[(size_t) pad] = original->pads[(size_t) pad];
        commitPads (pads);
    }
}

void SFMPlayerProcessor::revertKit()
{
    if (currentKit == nullptr)
        return;
    sfm::KitRef ref;
    ref.name = currentKit->name;
    ref.packName = currentKit->packName;
    ref.folder = currentKit->folder;
    ref.sfz = currentKit->sfz;
    loadKit (ref, false);
}

std::array<sfm::PadSettings, sfm::numPads> SFMPlayerProcessor::getPadSettings() const
{
    std::array<sfm::PadSettings, sfm::numPads> settings;
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const auto v = getPadParameterValues (i);
        settings[(size_t) i] = { v[0], v[1], v[2], v[3], juce::roundToInt (v[4]) };
    }
    return settings;
}

void SFMPlayerProcessor::applyPadSettings (const std::array<sfm::PadSettings, sfm::numPads>& settings)
{
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const auto& s = settings[(size_t) i];
        setPadParameterValues (i, { s.level, s.pan, s.tune, s.decay, (float) s.choke });
    }
}

const sfm::KitRef* SFMPlayerProcessor::findKitRef (const juce::File& folder) const
{
    auto [p, k] = library.find (folder);
    return library.get (p, k);
}

juce::File SFMPlayerProcessor::saveAsUserKit (const juce::String& name)
{
    if (currentKit == nullptr)
        return {};

    const auto legal = juce::File::createLegalFileName (name.trim());
    if (legal.isEmpty())
        return {};

    auto dir = sfm::Library::userKitsFolder();
    auto file = dir.getChildFile (legal + sfm::userKitExtension);
    if (file.exists())
        file = dir.getNonexistentChildFile (legal, sfm::userKitExtension, true);

    if (! sfm::saveUserKit (file, *currentKit, getPadSettings(), library.getRoot()))
        return {};

    library.refreshUserKits();
    if (auto* ref = findKitRef (file))
        loadKit (*ref, false);   // switch to the new kit, keeping the current pad settings
    return file;
}

bool SFMPlayerProcessor::saveUserKit()
{
    if (! isUserKit())
        return false;
    const auto file = currentKit->folder;
    if (! sfm::saveUserKit (file, *currentKit, getPadSettings(), library.getRoot()))
        return false;

    library.refreshUserKits();
    if (auto* ref = findKitRef (file))
        loadKit (*ref, false);   // reload so the saved state counts as unedited
    return true;
}

bool SFMPlayerProcessor::renameUserKit (const juce::File& kitFile, const juce::String& newName)
{
    const auto legal = juce::File::createLegalFileName (newName.trim());
    const auto target = kitFile.getSiblingFile (legal + sfm::userKitExtension);
    if (legal.isEmpty() || target.exists() || ! kitFile.moveFileTo (target))
        return false;

    const bool wasCurrent = currentKit != nullptr && currentKit->folder == kitFile;
    library.refreshUserKits();
    if (wasCurrent)
    {
        // keep any unsaved edits: re-point the current kit at the renamed file
        auto kit = std::make_shared<sfm::KitData> (*currentKit);
        kit->folder = target;
        kit->name = target.getFileNameWithoutExtension();
        {
            const juce::SpinLock::ScopedLockType lock (engineLock);
            engineKit = kit.get();
        }
        currentKit = kit;
        params.state.setProperty (kKitFolder, target.getFullPathName(), nullptr);
        prefs().getUserSettings()->setValue (kKitFolder.toString(), target.getFullPathName());
    }
    sendChangeMessage();
    return true;
}

bool SFMPlayerProcessor::deleteUserKit (const juce::File& kitFile)
{
    if (! sfm::isUserKitFile (kitFile) || ! kitFile.moveToTrash())
        return false;

    library.refreshUserKits();
    if (currentKit != nullptr && currentKit->folder == kitFile)
        if (auto* kit = library.get (0, 0))
            loadKit (*kit);
    sendChangeMessage();
    return true;
}

void SFMPlayerProcessor::previewFile (const juce::File& file)
{
    auto sample = sfm::loadSample (file, formats);
    if (sample == nullptr)
        return;

    {
        const juce::SpinLock::ScopedLockType lock (engineLock);
        // previews two steps back are freed below, so make sure nothing still plays them
        for (auto& v : voices)
            if (v.active && v.pad == previewSlot && v.sample == previewBefore.get())
                v.active = false;
        enginePreview = sample.get();
    }
    previewBefore = std::move (previewNow);
    previewNow = std::move (sample);
    previewTrigger = true;
}

//==============================================================================
void SFMPlayerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    state.setProperty (kLibraryRoot, library.getRoot().getFullPathName(), nullptr);
    state.setProperty (kKitFolder, currentKit != nullptr ? currentKit->folder.getFullPathName() : juce::String(), nullptr);
    state.setProperty (kBaseNote, baseNote.load(), nullptr);
    state.setProperty (kMidiChannel, midiChannel.load(), nullptr);

    // edited pads: the file on every pad ("" = empty)
    state.removeChild (state.getChildWithName (kPads), nullptr);
    if (currentKit != nullptr && currentKit->isModified())
    {
        juce::ValueTree padsTree (kPads);
        for (int i = 0; i < sfm::numPads; ++i)
            padsTree.setProperty ("p" + juce::String (i), currentKit->padFile (i).getFullPathName(), nullptr);
        state.appendChild (padsTree, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SFMPlayerProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    params.replaceState (state);

    baseNote = (int) state.getProperty (kBaseNote, 36);
    midiChannel = (int) state.getProperty (kMidiChannel, 0);

    const juce::File root (state.getProperty (kLibraryRoot).toString());
    if (root.isDirectory() && root != library.getRoot())
        library.scan (root);

    const juce::File kitFolder (state.getProperty (kKitFolder).toString());
    if (currentKit == nullptr || currentKit->folder != kitFolder)
    {
        auto [p, k] = library.find (kitFolder);
        if (auto* kit = library.get (p, k))
            loadKit (*kit, false);
        else if (kitFolder.isDirectory())   // kit outside the current library: load it directly
        {
            sfm::KitRef ref;   // kit outside the current library: load it directly
            ref.name = sfm::stripNumberPrefix (kitFolder.getFileName());
            ref.packName = kitFolder.getParentDirectory().getFileName();
            ref.folder = kitFolder;
            loadKit (ref, false);
        }
    }

    // re-apply edited pads, reusing samples already loaded (keeps SFZ trims)
    if (auto padsTree = state.getChildWithName (kPads); padsTree.isValid() && currentKit != nullptr)
    {
        auto pads = currentKit->pads;
        for (int i = 0; i < sfm::numPads; ++i)
        {
            const auto path = padsTree.getProperty ("p" + juce::String (i)).toString();
            if (path == currentKit->padFile (i).getFullPathName())
                continue;

            std::shared_ptr<const sfm::PadSample> sample;
            for (auto& existing : currentKit->pads)
                if (existing != nullptr && existing->file.getFullPathName() == path)
                    sample = existing;
            if (sample == nullptr && path.isNotEmpty())
                sample = sfm::loadSample (juce::File (path), formats);
            pads[(size_t) i] = sample;
        }
        commitPads (pads);
    }
    else if (currentKit != nullptr && currentKit->isModified())
    {
        revertKit();
    }
    sendChangeMessage();
}

//==============================================================================
bool SFMPlayerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SFMPlayerProcessor::prepareToPlay (double sampleRate, int)
{
    outputRate = sampleRate;
    masterGain.reset (sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -59.9f));
}

void SFMPlayerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const juce::SpinLock::ScopedTryLockType lock (engineLock);
    if (! lock.isLocked())
        return;   // a kit is being swapped in right now; skip this block

    for (int i = 0; i < sfm::numPads; ++i)
        if (auto v = uiTriggers[(size_t) i].exchange (0.0f); v > 0.0f)
            noteOnPad (i, v);

    if (previewTrigger.exchange (false) && enginePreview != nullptr)
        startVoice (enginePreview, previewSlot, 0.8f, 0.0f, 0.0f, 1.0f);

    const int numSamples = buffer.getNumSamples();
    int cursor = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (cursor, numSamples, meta.samplePosition);
        render (buffer, cursor, t - cursor);
        cursor = t;
        handleMidi (meta.getMessage());
    }
    render (buffer, cursor, numSamples - cursor);

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -59.9f));
    masterGain.applyGain (buffer, numSamples);
}

void SFMPlayerProcessor::handleMidi (const juce::MidiMessage& m)
{
    const int ch = midiChannel.load();
    if (ch != 0 && m.getChannel() != ch)
        return;

    if (m.isNoteOn())
    {
        activity.midi.fetch_add (1);
        const int pad = m.getNoteNumber() - baseNote.load();
        if (pad >= 0 && pad < sfm::numPads)
            noteOnPad (pad, m.getFloatVelocity());
    }
    else if (m.isProgramChange())
    {
        activity.midi.fetch_add (1);
        pendingProgram = m.getProgramChangeNumber();
        triggerAsyncUpdate();
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices)
            v.active = false;
    }
    // Note-offs are ignored: pads are one-shots.
}

void SFMPlayerProcessor::noteOnPad (int pad, float velocity)
{
    if (engineKit == nullptr)
        return;
    auto* s = engineKit->pads[(size_t) pad].get();
    if (s == nullptr)
        return;

    const auto& pp = padParams[(size_t) pad];
    const float vs = velSensParam->load();
    const float gain = juce::Decibels::decibelsToGain (pp.level->load(), -59.9f) * ((1.0f - vs) + vs * velocity);
    startVoice (s, pad, gain, pp.pan->load(), pp.tune->load(), pp.decay->load());

    activity.hits[(size_t) pad].fetch_add (1);
    activity.velocity[(size_t) pad].store (velocity);
}

void SFMPlayerProcessor::startVoice (const sfm::PadSample* s, int tag, float gain, float pan, float tune, float decay)
{
    const int group = tag < sfm::numPads ? juce::roundToInt (padParams[(size_t) tag].choke->load()) : 0;
    const float fadeStep = 1.0f / (float) juce::jmax (1.0, outputRate * 0.004);   // 4 ms choke fade
    auto chokeOf = [this] (int t) { return t < sfm::numPads ? juce::roundToInt (padParams[(size_t) t].choke->load()) : 0; };

    // Each pad (and the preview) retriggers itself; pads in the same choke group cut each other.
    for (auto& v : voices)
        if (v.active && v.fadeStep == 0.0f && (v.pad == tag || (group > 0 && chokeOf (v.pad) == group)))
            v.fadeStep = fadeStep;

    Voice* voice = nullptr;
    for (auto& v : voices)
        if (! v.active) { voice = &v; break; }
    if (voice == nullptr)
        voice = &*std::min_element (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b) { return a.age < b.age; });

    const double length = s->audio.getNumSamples();
    const double inc = s->sampleRate / outputRate * std::pow (2.0, tune / 12.0);

    *voice = {};
    voice->sample = s;
    voice->pad = tag;
    voice->active = true;
    voice->inc = inc;
    voice->stopAt = length;
    voice->age = ++voiceCounter;

    if (decay < 0.995f)
    {
        // Shorten the sound to decay^2 of its length (squared for finer short settings), fading
        // with 1 - (t/D)^4: the attack and body stay intact and only the tail is faded, so 99%
        // sounds almost like 100% and lower settings shorten smoothly.
        const double decayLength = juce::jmax (64.0, (double) decay * decay * length);
        voice->stopAt = juce::jmin (length, decayLength);
        voice->decayLength = decayLength;
    }

    const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    voice->gainL = gain * std::cos (angle) * juce::MathConstants<float>::sqrt2;
    voice->gainR = gain * std::sin (angle) * juce::MathConstants<float>::sqrt2;
}

namespace
{
    inline float hermite (const float* d, int len, double pos) noexcept
    {
        const int i = (int) pos;
        const float f = (float) (pos - i);
        auto at = [d, len] (int k) { return (k >= 0 && k < len) ? d[k] : 0.0f; };
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
}

void SFMPlayerProcessor::render (juce::AudioBuffer<float>& buffer, int start, int num)
{
    if (num <= 0)
        return;

    auto* outL = buffer.getWritePointer (0, start);
    auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, start) : nullptr;

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        const auto& audio = v.sample->audio;
        const int len = audio.getNumSamples();
        const float* srcL = audio.getReadPointer (0);
        const float* srcR = audio.getNumChannels() > 1 ? audio.getReadPointer (1) : srcL;

        for (int i = 0; i < num; ++i)
        {
            if (v.pos >= v.stopAt || v.fade <= 0.0f)
            {
                v.active = false;
                break;
            }

            float env = 1.0f;
            if (v.decayLength > 0.0)
            {
                const auto q = (float) (v.pos / v.decayLength);
                env = juce::jmax (0.0f, 1.0f - (q * q) * (q * q));
            }
            const float g = env * v.fade;
            const float l = hermite (srcL, len, v.pos) * g;
            const float r = (srcR == srcL ? l : hermite (srcR, len, v.pos) * g);

            if (outR != nullptr)
            {
                outL[i] += l * v.gainL;
                outR[i] += r * v.gainR;
            }
            else
            {
                outL[i] += 0.5f * (l * v.gainL + r * v.gainR);
            }

            v.pos += v.inc;
            v.fade -= v.fadeStep;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* SFMPlayerProcessor::createEditor()
{
    return new SFMPlayerEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SFMPlayerProcessor();
}
