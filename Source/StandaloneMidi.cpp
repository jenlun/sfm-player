#include "StandaloneMidi.h"

#include <set>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace standalone
{
#if JucePlugin_Build_Standalone
    static juce::StandalonePluginHolder* holder()
    {
        return juce::PluginHostType::getPluginLoadedAs() == juce::AudioProcessor::wrapperType_Standalone
                   ? juce::StandalonePluginHolder::getInstance()
                   : nullptr;
    }

    bool isStandalone() { return holder() != nullptr; }

    juce::StringArray enableAllMidiInputs()
    {
        // Only auto-enable devices we haven't seen before (first run with nothing enabled, or a
        // device plugged in later). Devices the user switched off in the settings stay off.
        static std::set<juce::String> seen;
        static bool firstPass = true;

        juce::StringArray names;
        if (auto* h = holder())
        {
            auto& dm = h->deviceManager;
            const auto devices = juce::MidiInput::getAvailableDevices();

            bool anyEnabled = false;
            for (auto& d : devices)
                anyEnabled = anyEnabled || dm.isMidiInputDeviceEnabled (d.identifier);

            for (auto& device : devices)
            {
                const bool isNew = seen.insert (device.identifier).second;
                if (isNew && (! firstPass || ! anyEnabled) && ! dm.isMidiInputDeviceEnabled (device.identifier))
                    dm.setMidiInputDeviceEnabled (device.identifier, true);
                if (dm.isMidiInputDeviceEnabled (device.identifier))
                    names.add (device.name);
            }
            firstPass = false;
        }
        return names;
    }

    void showAudioSettings()
    {
        if (auto* h = holder())
            h->showAudioSettingsDialog();
    }

    void saveState()
    {
        if (auto* h = holder())
        {
            h->savePluginState();
            if (auto* file = dynamic_cast<juce::PropertiesFile*> (h->settings.get()))
                file->saveIfNeeded();
        }
    }
#else
    bool isStandalone() { return false; }
    juce::StringArray enableAllMidiInputs() { return {}; }
    void showAudioSettings() {}
    void saveState() {}
#endif
}
