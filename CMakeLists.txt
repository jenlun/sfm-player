cmake_minimum_required(VERSION 3.22)
project(SFMPlayer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.14
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# One target, several formats: Standalone today, AU (and VST3 if wanted) from the same code.
juce_add_plugin(SFMPlayer
    PRODUCT_NAME "SFM Player"
    COMPANY_NAME "SFM Player"
    BUNDLE_ID "com.sfmplayer.drums"
    PLUGIN_MANUFACTURER_CODE Sfmp
    PLUGIN_CODE Sfdr
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS Standalone AU)

target_sources(SFMPlayer PRIVATE
    Source/Library.cpp
    Source/Kit.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PackArt.cpp
    Source/StandaloneMidi.cpp)

target_compile_definitions(SFMPlayer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SFMPlayer
    PRIVATE juce::juce_audio_utils juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
