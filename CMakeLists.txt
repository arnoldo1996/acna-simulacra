cmake_minimum_required(VERSION 3.22)
project(SIMULACRA VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Prefer a local JUCE checkout (useful offline); otherwise fetch JUCE 8.0.6.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SIMULACRA_DSP_SOURCES
    DSP/AnalysisEngine.cpp
    DSP/BandManager.cpp
    DSP/BandProcessor.cpp
    DSP/MorphEngine.cpp
    DSP/ModulationEngine.cpp
    DSP/OscillatorBank.cpp
    DSP/PartialTracker.cpp
    DSP/ResidualEngine.cpp
    DSP/SpectralEngine.cpp
)

set(SIMULACRA_UI_SOURCES
    Source/UI/SimulacraLookAndFeel.cpp
    Source/UI/SimulacraKnob.cpp
    Source/UI/SpectrumDisplay.cpp
    Source/UI/EngineView.cpp
    Source/UI/MorphView.cpp
    Source/UI/HeaderBar.cpp
    Source/UI/OutputBar.cpp
    Source/UI/MainComponent.cpp
)

juce_add_plugin(SIMULACRA
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.simulacra"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcSm
    FORMATS VST3 Standalone
    PRODUCT_NAME "ACNA SIMULACRA"
    PLUGIN_CATEGORY "Fx"
    VST3_CATEGORIES "Fx"
    DESCRIPTION "Multiband spectral reconstruction and resynthesis engine"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(SIMULACRA PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${SIMULACRA_DSP_SOURCES}
    ${SIMULACRA_UI_SOURCES}
)

target_include_directories(SIMULACRA PRIVATE Source DSP)

target_compile_definitions(SIMULACRA PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
)

target_link_libraries(SIMULACRA PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

option(SIMULACRA_BUILD_TESTS "Build the SIMULACRA DSP and integration tests" ON)

if(SIMULACRA_BUILD_TESTS)
    juce_add_console_app(SIMULACRA_DSP_TESTS
        PRODUCT_NAME "SIMULACRA DSP Tests")

    target_sources(SIMULACRA_DSP_TESTS PRIVATE
        ${SIMULACRA_DSP_SOURCES}
        Tests/DSPTests.cpp
    )

    target_include_directories(SIMULACRA_DSP_TESTS PRIVATE DSP)

    target_compile_definitions(SIMULACRA_DSP_TESTS PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
    )

    target_link_libraries(SIMULACRA_DSP_TESTS PRIVATE
        juce::juce_audio_basics
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )

    juce_add_console_app(SIMULACRA_PROCESSOR_TEST
        PRODUCT_NAME "SIMULACRA Processor Test")

    target_sources(SIMULACRA_PROCESSOR_TEST PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        ${SIMULACRA_DSP_SOURCES}
        ${SIMULACRA_UI_SOURCES}
        Tests/ProcessorTest.cpp
    )

    target_include_directories(SIMULACRA_PROCESSOR_TEST PRIVATE Source DSP)

    target_compile_definitions(SIMULACRA_PROCESSOR_TEST PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
    )

    target_link_libraries(SIMULACRA_PROCESSOR_TEST PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )

    juce_add_console_app(SIMULACRA_UI_PREVIEW
        PRODUCT_NAME "SIMULACRA UI Preview")
    target_sources(SIMULACRA_UI_PREVIEW PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        ${SIMULACRA_DSP_SOURCES}
        ${SIMULACRA_UI_SOURCES}
        Tests/UIPreview.cpp
    )

    target_include_directories(SIMULACRA_UI_PREVIEW PRIVATE Source DSP)

    target_compile_definitions(SIMULACRA_UI_PREVIEW PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
    )

    target_link_libraries(SIMULACRA_UI_PREVIEW PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )

    juce_add_console_app(SIMULACRA_VST3_HOST_TEST
        PRODUCT_NAME "SIMULACRA VST3 Host Test")

    target_sources(SIMULACRA_VST3_HOST_TEST PRIVATE
        Tests/VST3HostTest.cpp
    )

    target_compile_definitions(SIMULACRA_VST3_HOST_TEST PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
    )

    target_link_libraries(SIMULACRA_VST3_HOST_TEST PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
endif()
