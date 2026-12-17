#pragma once

#include <juce_core/juce_core.h>

/** In the standalone app, opens every MIDI input (including ones plugged in later) so the
    instrument just listens to MIDI without visiting the settings dialog. No-op inside a plugin host. */
namespace standalone
{
    bool isStandalone();
    /** Enables newly seen MIDI inputs (all of them on a fresh setup); inputs the user disabled stay off.
        Returns the names of all enabled inputs. */
    juce::StringArray enableAllMidiInputs();
    /** Shows the standalone wrapper's audio/MIDI settings dialog. */
    void showAudioSettings();
    /** Writes the plugin state to the standalone settings file now (normally that only happens on quit). */
    void saveState();
}
