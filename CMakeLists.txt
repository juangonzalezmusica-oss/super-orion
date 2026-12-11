cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(SuperOrion VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(SO_FORMATS AU VST3)
else()
    set(SO_FORMATS VST3)
endif()

juce_add_plugin(SuperOrion
    COMPANY_NAME "Juanigator"
    BUNDLE_ID "com.juanigator.superorion"
    PLUGIN_MANUFACTURER_CODE Jgtr
    PLUGIN_CODE Sori
    FORMATS ${SO_FORMATS}
    PRODUCT_NAME "Super Orion"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)

# Samples de la capa C (dentro del plugin, no hace falta instalar nada aparte)
file(GLOB SO_SAMPLES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/samples/*.ogg")
juce_add_binary_data(SuperOrionSamples HEADER_NAME BinaryData.h NAMESPACE BinaryData SOURCES ${SO_SAMPLES})
set_target_properties(SuperOrionSamples PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(SuperOrion PRIVATE
    Source/dsp/OrionEngine.cpp
    Source/dsp/SampleBank.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

set(SO_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_definitions(SuperOrion PUBLIC ${SO_DEFS})
target_link_libraries(SuperOrion
    PRIVATE SuperOrionSamples juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(SO_BUILD_TESTS "Compilar tests de DSP" OFF)
if(SO_BUILD_TESTS)
    juce_add_console_app(SuperOrionTests PRODUCT_NAME "SuperOrionTests")
    target_sources(SuperOrionTests PRIVATE tests/Tests.cpp Source/dsp/OrionEngine.cpp Source/dsp/SampleBank.cpp)
    target_include_directories(SuperOrionTests PRIVATE Source)
    target_compile_definitions(SuperOrionTests PRIVATE ${SO_DEFS})
    target_link_libraries(SuperOrionTests
        PRIVATE SuperOrionSamples juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

option(SO_BUILD_SNAPSHOT "Compilar herramienta de captura de la UI" OFF)
if(SO_BUILD_SNAPSHOT)
    juce_add_console_app(SuperOrionSnapshot PRODUCT_NAME "SuperOrionSnapshot")
    target_sources(SuperOrionSnapshot PRIVATE tests/Snapshot.cpp)
    target_include_directories(SuperOrionSnapshot PRIVATE Source)
    target_compile_definitions(SuperOrionSnapshot PRIVATE ${SO_DEFS} JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(SuperOrionSnapshot PRIVATE SuperOrion juce::juce_audio_utils juce::juce_dsp)
endif()
