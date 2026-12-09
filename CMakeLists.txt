cmake_minimum_required(VERSION 3.22)
# Must be set BEFORE project() or CMake ignores it.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version" FORCE)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary" FORCE)

project(NoiseReducer VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(PLUGIN_FORMATS AU VST3)
else()
    set(PLUGIN_FORMATS VST3)
endif()

juce_add_plugin(NoiseReducer
    COMPANY_NAME "TSTstudios"
    PLUGIN_MANUFACTURER_CODE Tsts
    PLUGIN_CODE Nrdc
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "TST Noise Reducer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(NoiseReducer PRIVATE
    NoiseReducer.h
    PluginProcessor.h
    PluginProcessor.cpp
    PluginEditor.h
    PluginEditor.cpp)

target_compile_definitions(NoiseReducer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(NoiseReducer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Second plugin: TST Dereverb (removes room sound from a recording)
# ---------------------------------------------------------------------------
juce_add_plugin(Dereverb
    COMPANY_NAME "TSTstudios"
    PLUGIN_MANUFACTURER_CODE Tsts
    PLUGIN_CODE Drvb
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "TST Dereverb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Dereverb PRIVATE
    DerevCore.h
    DerevProcessor.h
    DerevProcessor.cpp
    DerevEditor.h
    DerevEditor.cpp)

target_compile_definitions(Dereverb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Dereverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
