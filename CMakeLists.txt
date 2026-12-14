cmake_minimum_required(VERSION 3.22)
project(Skitter VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link the C++ runtime statically so the plugin loads on machines without it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps")
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(juce)

# The DSP core. Plain C++, no JUCE, so it can be tested on its own.
add_library(skitter_dsp STATIC
    src/dsp/GlitchEngine.cpp
    src/dsp/GlitchVoice.cpp
    src/dsp/SpectralFreeze.cpp)
target_include_directories(skitter_dsp PUBLIC src)
if(MSVC)
    target_compile_options(skitter_dsp PRIVATE /W4 /permissive-)
endif()

set(SKITTER_PLUGIN_SOURCES
    src/plugin/Parameters.cpp
    src/plugin/PluginEditor.cpp
    src/plugin/PluginProcessor.cpp
    src/plugin/StepGrid.cpp
    src/plugin/Style.cpp)

set(SKITTER_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

juce_add_plugin(Skitter
    PRODUCT_NAME "Skitter"
    COMPANY_NAME "Skitter"
    BUNDLE_ID "com.skitter.skitter"
    PLUGIN_MANUFACTURER_CODE Sktr
    PLUGIN_CODE Skt1
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Delay Distortion
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE)
target_sources(Skitter PRIVATE ${SKITTER_PLUGIN_SOURCES})
target_compile_definitions(Skitter PUBLIC ${SKITTER_JUCE_DEFINITIONS})
target_link_libraries(Skitter
    PRIVATE skitter_dsp juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

enable_testing()
add_executable(skitter_tests tests/EngineTests.cpp)
target_link_libraries(skitter_tests PRIVATE skitter_dsp)
add_test(NAME engine COMMAND skitter_tests)

# Loads the built .vst3 the way a DAW does, renders demo audio and captures the UI.
juce_add_console_app(skitter_hostcheck PRODUCT_NAME "skitter_hostcheck")
target_sources(skitter_hostcheck PRIVATE tools/HostCheck.cpp ${SKITTER_PLUGIN_SOURCES})
target_compile_definitions(skitter_hostcheck PRIVATE ${SKITTER_JUCE_DEFINITIONS} JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(skitter_hostcheck
    PRIVATE skitter_dsp juce::juce_audio_utils juce::juce_recommended_config_flags)
