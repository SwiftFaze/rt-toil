include(FetchContent)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps")
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(juce)

juce_add_binary_data(toil_fonts NAMESPACE fonts SOURCES
    ${CMAKE_SOURCE_DIR}/assets/fonts/ArchivoExpanded-ExtraBold.ttf
    ${CMAKE_SOURCE_DIR}/assets/fonts/Archivo-Medium.ttf
    ${CMAKE_SOURCE_DIR}/assets/fonts/MartianMono-Medium.ttf)

set(TOIL_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/BlockPane.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Controls.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Duct.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Editor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/LfoPane.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Library.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Parameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Processor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Recorder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Style.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Waves.cpp)

set(TOIL_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0) # or Live would see 2000 extra parameters

juce_add_plugin(RtToil
    PRODUCT_NAME "RT-TOIL"
    COMPANY_NAME "RAWT"
    BUNDLE_ID "com.rawt.rt-toil"
    PLUGIN_MANUFACTURER_CODE Rawt
    PLUGIN_CODE Toil
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE)
target_sources(RtToil PRIVATE ${TOIL_SOURCES})
target_compile_definitions(RtToil PUBLIC ${TOIL_DEFINITIONS})
target_link_libraries(RtToil
    PRIVATE toil_dsp toil_fonts juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Loads the built .vst3 the way a DAW does, renders demo audio and captures the UI.
juce_add_console_app(toil_hostcheck PRODUCT_NAME "toil_hostcheck")
target_sources(toil_hostcheck PRIVATE ${CMAKE_SOURCE_DIR}/tools/HostCheck.cpp ${TOIL_SOURCES})
target_compile_definitions(toil_hostcheck PRIVATE ${TOIL_DEFINITIONS} JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(toil_hostcheck
    PRIVATE toil_dsp toil_fonts juce::juce_audio_utils juce::juce_recommended_config_flags)
