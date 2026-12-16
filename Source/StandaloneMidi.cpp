#include "StandaloneMidi.h"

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
        juce::StringArray names;
        if (auto* h = holder())
        {
            for (auto& device : juce::MidiInput::getAvailableDevices())
            {
                if (! h->deviceManager.isMidiInputDeviceEnabled (device.identifier))
                    h->deviceManager.setMidiInputDeviceEnabled (device.identifier, true);
                names.add (device.name);
            }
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
