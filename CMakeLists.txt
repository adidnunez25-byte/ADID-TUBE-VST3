cmake_minimum_required(VERSION 3.22)
project(ADIDTUBE VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ADIDTUBE
    COMPANY_NAME "Adid Nunez Custom DSP"
    COMPANY_WEBSITE "https://github.com/adidnunez25-byte"
    BUNDLE_ID "com.adidnunez.adidtube"
    PLUGIN_MANUFACTURER_CODE AdNz
    PLUGIN_CODE AdTb
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
    PRODUCT_NAME "ADID TUBE"
    VST3_CATEGORIES "Fx" "Dynamics" "Compressor"
)

juce_add_binary_data(ADIDTubeAssets
    SOURCES
        Resources/adid-logo-dark.png
        Resources/faceplate-base.jpg
        Resources/knob-century.png
)

juce_generate_juce_header(ADIDTUBE)

target_sources(ADIDTUBE
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
)

target_compile_definitions(ADIDTUBE
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(ADIDTUBE
    PRIVATE
        ADIDTubeAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
