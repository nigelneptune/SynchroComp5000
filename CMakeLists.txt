cmake_minimum_required(VERSION 3.24)

# Must be set before project()
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(SynchroComp5000 VERSION 0.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime -> no VC++ redistributable needed on users' machines
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------- JUCE
# Downloaded as a release archive (no git needed). Bump the tag deliberately.
include(FetchContent)
set(SC5K_JUCE_TAG "8.0.10" CACHE STRING "JUCE release tag")
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/${SC5K_JUCE_TAG}.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- Formats
if(APPLE)
    set(_sc5k_default_formats "AU;VST3")
else()
    set(_sc5k_default_formats "VST3")
endif()
set(SC5K_FORMATS "${_sc5k_default_formats}" CACHE STRING "Plugin formats to build")

option(SC5K_EMBED_FONTS "Embed Resources/Fonts/Michroma-Regular.ttf and ShareTechMono-Regular.ttf" OFF)

# ---------------------------------------------------------------- Plugin
juce_add_plugin(SynchroComp5000
    PRODUCT_NAME              "SynchroComp 5000"
    COMPANY_NAME              "Neptune Precision AudioWare"
    BUNDLE_ID                 com.neptuneprecision.synchrocomp5000
    PLUGIN_MANUFACTURER_CODE  Nptn
    PLUGIN_CODE               Sc5k
    FORMATS                   ${SC5K_FORMATS}
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE    # MIDI CC learn (AU stays an aufx effect)
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    AU_MAIN_TYPE              kAudioUnitType_Effect
    VST3_CATEGORIES           Fx Dynamics)

target_sources(SynchroComp5000 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/dsp/FetEngine.cpp
    Source/dsp/Saturator.cpp
    Source/gui/NeptuneLookAndFeel.cpp
    Source/gui/Faceplate.cpp
    Source/gui/GrMeter.cpp
    Source/gui/GrTraceView.cpp
    Source/gui/LessonPanel.cpp
    Source/gui/LoopLabView.cpp
    Source/gui/Overlays.cpp
    Source/loop/LoopLab.cpp)

target_include_directories(SynchroComp5000 PRIVATE Source)

if(SC5K_EMBED_FONTS)
    juce_add_binary_data(SC5K_BinaryData SOURCES
        Resources/Fonts/Michroma-Regular.ttf
        Resources/Fonts/ShareTechMono-Regular.ttf)
    target_link_libraries(SynchroComp5000 PRIVATE SC5K_BinaryData)
    target_compile_definitions(SynchroComp5000 PRIVATE SC5K_EMBED_FONTS=1)
endif()

target_compile_definitions(SynchroComp5000 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SynchroComp5000
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
