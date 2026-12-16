#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier kLibraryRoot ("libraryRoot"), kKitFolder ("kitFolder"),
                           kBaseNote ("baseNote"), kMidiChannel ("midiChannel");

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
        o.applicationName = "SFM Player";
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
    auto loaded = sfm::loadKit (ref.folder, ref.sfz, formats);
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
        resetPadParameters (*kit);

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
void SFMPlayerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    state.setProperty (kLibraryRoot, library.getRoot().getFullPathName(), nullptr);
    state.setProperty (kKitFolder, currentKit != nullptr ? currentKit->folder.getFullPathName() : juce::String(), nullptr);
    state.setProperty (kBaseNote, baseNote.load(), nullptr);
    state.setProperty (kMidiChannel, midiChannel.load(), nullptr);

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
            loadKit ({ kitFolder.getFileName(), kitFolder.getParentDirectory().getFileName(), kitFolder, {}, 0 }, false);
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
    const int group = juce::roundToInt (pp.choke->load());
    const float fadeStep = 1.0f / (float) juce::jmax (1.0, outputRate * 0.004);   // 4 ms choke fade

    // Each pad retriggers itself; pads in the same choke group cut each other.
    for (auto& v : voices)
        if (v.active && v.fadeStep == 0.0f
            && (v.pad == pad || (group > 0 && juce::roundToInt (padParams[(size_t) v.pad].choke->load()) == group)))
            v.fadeStep = fadeStep;

    Voice* voice = nullptr;
    for (auto& v : voices)
        if (! v.active) { voice = &v; break; }
    if (voice == nullptr)
        voice = &*std::min_element (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b) { return a.age < b.age; });

    const double length = s->audio.getNumSamples();
    const double inc = s->sampleRate / outputRate * std::pow (2.0, pp.tune->load() / 12.0);
    const float decay = pp.decay->load();

    *voice = {};
    voice->sample = s;
    voice->pad = pad;
    voice->active = true;
    voice->inc = inc;
    voice->stopAt = length;
    voice->age = ++voiceCounter;

    if (decay < 0.995f)
    {
        // Exponential fade reaching -60 dB at decay^2 of the sample length (squared for finer short settings).
        const double decayLength = juce::jmax (64.0, (double) decay * decay * length);
        voice->stopAt = juce::jmin (length, decayLength);
        voice->envCoeff = (float) std::pow (0.001, inc / decayLength);
    }

    const float vs = velSensParam->load();
    const float gain = juce::Decibels::decibelsToGain (pp.level->load(), -59.9f) * ((1.0f - vs) + vs * velocity);
    const float angle = (pp.pan->load() + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    voice->gainL = gain * std::cos (angle) * juce::MathConstants<float>::sqrt2;
    voice->gainR = gain * std::sin (angle) * juce::MathConstants<float>::sqrt2;

    activity.hits[(size_t) pad].fetch_add (1);
    activity.velocity[(size_t) pad].store (velocity);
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

            const float g = v.env * v.fade;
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
            v.env *= v.envCoeff;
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
