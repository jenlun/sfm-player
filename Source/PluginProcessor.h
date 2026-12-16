#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Kit.h"
#include "Library.h"

/** The drum instrument. All audio + state lives here so the same class works as a standalone app and an AU. */
class SFMPlayerProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::AsyncUpdater
{
public:
    SFMPlayerProcessor();
    ~SFMPlayerProcessor() override;

    //== AudioProcessor ============================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //== Library & kits (message thread) ===========================================
    const sfm::Library& getLibrary() const noexcept     { return library; }
    void setLibraryRoot (const juce::File& root);
    void rescanLibrary();

    bool loadKit (const sfm::KitRef& kit, bool resetPadParameters = true);
    void stepKit (int delta);
    std::shared_ptr<const sfm::KitData> getKit() const  { return currentKit; }

    //== Editing pads (message thread). Edits are kept in the saved state. ===========
    bool replacePad (int pad, const juce::File& file);
    void movePad (int from, int to, bool copy);   // swaps, or copies with copy = true
    void clearPad (int pad);
    void revertPad (int pad);
    void revertKit();

    //== User kits (message thread) ================================================
    bool isUserKit() const      { return currentKit != nullptr && sfm::isUserKitFile (currentKit->folder); }
    /** Saves the current kit (samples + pad settings) as a new user kit and switches to it. */
    juce::File saveAsUserKit (const juce::String& name);
    /** Overwrites the current user kit. */
    bool saveUserKit();
    bool renameUserKit (const juce::File& kitFile, const juce::String& newName);
    bool deleteUserKit (const juce::File& kitFile);
    /** Samples a user kit referred to but that couldn't be found when it was last loaded. */
    int getMissingSamples() const noexcept  { return missingSamples; }

    /** Plays a file once through the preview voice, e.g. while browsing sounds. */
    void previewFile (const juce::File&);

    //== Playing & MIDI settings ===================================================
    /** Trigger a pad from the UI (any thread). */
    void triggerPad (int pad, float velocity);

    int getBaseNote() const noexcept                    { return baseNote.load(); }
    void setBaseNote (int note);
    int getMidiChannel() const noexcept                 { return midiChannel.load(); } // 0 = omni
    void setMidiChannel (int ch);

    /** Counters the UI polls to flash pads / the MIDI light. */
    struct Activity
    {
        std::array<std::atomic<uint32_t>, sfm::numPads> hits {};
        std::array<std::atomic<float>, sfm::numPads> velocity {};
        std::atomic<uint32_t> midi { 0 };
    };
    const Activity& getActivity() const noexcept        { return activity; }

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return params; }
    static juce::String padParamID (int pad, const char* what);

private:
    void handleAsyncUpdate() override;
    juce::ApplicationProperties& prefs();
    void resetPadParameters (const sfm::KitData&);
    void commitPads (const std::array<std::shared_ptr<const sfm::PadSample>, sfm::numPads>&);
    void copyPadParameters (int from, int to);
    std::array<sfm::PadSettings, sfm::numPads> getPadSettings() const;
    void applyPadSettings (const std::array<sfm::PadSettings, sfm::numPads>&);
    const sfm::KitRef* findKitRef (const juce::File& folder) const;
    int missingSamples = 0;
    std::array<float, 5> getPadParameterValues (int pad) const;
    void setPadParameterValues (int pad, const std::array<float, 5>&);

    //== Engine (audio thread, guarded by engineLock) ==============================
    struct Voice
    {
        const sfm::PadSample* sample = nullptr;
        int pad = -1;
        bool active = false;
        double pos = 0.0, inc = 1.0, stopAt = 0.0;
        float gainL = 1.0f, gainR = 1.0f;
        double decayLength = 0.0;             // > 0: fade the tail out to silence at this source position
        float fade = 1.0f, fadeStep = 0.0f;   // fadeStep > 0 while being choked
        uint64_t age = 0;
    };

    void handleMidi (const juce::MidiMessage&);
    void noteOnPad (int pad, float velocity);
    void startVoice (const sfm::PadSample*, int tag, float gain, float pan, float tune, float decay);
    void render (juce::AudioBuffer<float>&, int start, int num);

    static constexpr int maxVoices = 32;
    std::array<Voice, maxVoices> voices;
    const sfm::KitData* engineKit = nullptr;
    static constexpr int previewSlot = sfm::numPads;   // voice tag for previews
    const sfm::PadSample* enginePreview = nullptr;
    std::shared_ptr<const sfm::PadSample> previewNow, previewBefore;
    std::atomic<bool> previewTrigger { false };
    juce::SpinLock engineLock;
    double outputRate = 44100.0;
    uint64_t voiceCounter = 0;
    juce::SmoothedValue<float> masterGain;

    //== Parameters & state ========================================================
    juce::AudioProcessorValueTreeState params;
    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* velSensParam = nullptr;
    struct PadParams { std::atomic<float>* level; std::atomic<float>* pan; std::atomic<float>* tune;
                       std::atomic<float>* decay; std::atomic<float>* choke; };
    std::array<PadParams, sfm::numPads> padParams {};

    std::atomic<int> baseNote { 36 }, midiChannel { 0 };
    std::array<std::atomic<float>, sfm::numPads> uiTriggers {};
    std::atomic<int> pendingProgram { -1 };
    Activity activity;

    sfm::Library library;
    std::shared_ptr<const sfm::KitData> currentKit;
    juce::AudioFormatManager formats;
    std::unique_ptr<juce::ApplicationProperties> appProperties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SFMPlayerProcessor)
};
