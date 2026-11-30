cmake_minimum_required(VERSION 3.22)

# Statically link the MSVC runtime so the plugin loads without a matching VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(BassSaucener VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BASS_SAUCENER_BUILD_VST3 "Build VST3 plugin" ON)
option(BASS_SAUCENER_BUILD_STANDALONE "Build standalone app" ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(BassSaucenerAssets
    SOURCES
        Assets/lamp_on.png
        Assets/lamp_off.png
        Assets/logo.png
        Assets/vu_meter.png
        Assets/panel_background.png
        Assets/knob.png
        Assets/silver_knob.png
        Assets/advanced_panel_back.jpg
        Assets/GeistSemiBold.ttf
)

set(PLUGIN_FORMATS "")
if(BASS_SAUCENER_BUILD_VST3)
    list(APPEND PLUGIN_FORMATS VST3)
endif()
if(BASS_SAUCENER_BUILD_STANDALONE)
    list(APPEND PLUGIN_FORMATS Standalone)
endif()

juce_add_plugin(BassSaucener
    COMPANY_NAME "Bass Saucener Audio"
    BUNDLE_ID "audio.basssaucener.plugin"
    PLUGIN_MANUFACTURER_CODE Bsau
    PLUGIN_CODE BSau
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "Bass Saucener"
    DESCRIPTION "808 saturation, tone shaping and mono-conscious stereo enhancement"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

# Generate JuceHeader.h for the plugin target's source files.
juce_generate_juce_header(BassSaucener)

target_sources(BassSaucener PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_compile_definitions(BassSaucener PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(BassSaucener PRIVATE
    BassSaucenerAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(MSVC)
    target_compile_options(BassSaucener PRIVATE /O2 /permissive-)
else()
    target_compile_options(BassSaucener PRIVATE -O3)
endif()
