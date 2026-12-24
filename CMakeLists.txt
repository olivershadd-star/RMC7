cmake_minimum_required(VERSION 3.22)

project(MCR7 VERSION 0.14.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- JUCE -------------------------------------------------------------------
# Si un dossier JUCE est fourni (-DMCR7_JUCE_DIR=...), on l'utilise.
# Sinon, JUCE est telecharge automatiquement depuis GitHub.
set(MCR7_JUCE_DIR "" CACHE PATH "Dossier JUCE local (optionnel)")

if(MCR7_JUCE_DIR)
    add_subdirectory(${MCR7_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- Plugin -----------------------------------------------------------------
juce_add_plugin(MCR7
    COMPANY_NAME "ANKS Labs"
    COMPANY_WEBSITE "https://github.com"
    BUNDLE_ID "com.ankslabs.mcr7"
    PLUGIN_MANUFACTURER_CODE Anks
    PLUGIN_CODE Mcr7
    PRODUCT_NAME "RMC7"
    DESCRIPTION "Groovebox 6 pistes ANKS Labs"
    VERSION ${PROJECT_VERSION}
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Sampler
    VST3_AUTO_MANIFEST FALSE)

target_sources(MCR7 PRIVATE
    Source/Core/Params.cpp
    Source/Core/Project.cpp
    Source/Core/Presets.cpp
    Source/Core/DrumSynth.cpp
    Source/Core/Control.cpp
    Source/Engine/SamplerEngine.cpp
    Source/Engine/ToneEngine.cpp
    Source/Engine/DrumEngine.cpp
    Source/Engine/GlobalFx.cpp
    Source/Engine/Mfx.cpp
    Source/Engine/Scatter.cpp
    Source/DSP/Wavetables.cpp
    Source/Engine/Sequencer.cpp
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Widgets.cpp
    Source/UI/Pages.cpp
    Source/UI/PluginEditor.cpp
    Source/UI/EditorFiles.cpp
    Source/UI/EditorSequence.cpp
    Source/UI/Workspace.cpp)

target_include_directories(MCR7 PRIVATE Source)

target_compile_definitions(MCR7 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    MCR7_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(MCR7
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Outil de test hors ligne (rendu audio sans interface) ------------------
option(MCR7_BUILD_TESTS "Construire le test de rendu hors ligne" OFF)
if(MCR7_BUILD_TESTS)
    juce_add_console_app(MCR7RenderTest PRODUCT_NAME "MCR7RenderTest")
    target_sources(MCR7RenderTest PRIVATE
        Tests/RenderTest.cpp
        Source/Core/Params.cpp
        Source/Core/Project.cpp
        Source/Core/Presets.cpp
        Source/Core/DrumSynth.cpp
        Source/Core/Control.cpp
        Source/Engine/SamplerEngine.cpp
        Source/Engine/ToneEngine.cpp
        Source/Engine/DrumEngine.cpp
        Source/Engine/GlobalFx.cpp
        Source/Engine/Mfx.cpp
        Source/Engine/Scatter.cpp
        Source/DSP/Wavetables.cpp
        Source/Engine/Sequencer.cpp)
    target_include_directories(MCR7RenderTest PRIVATE Source)
    target_compile_definitions(MCR7RenderTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 MCR7_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(MCR7RenderTest PRIVATE
        juce::juce_audio_basics juce::juce_audio_formats juce::juce_data_structures juce::juce_dsp juce::juce_events
        juce::juce_recommended_config_flags)

    juce_add_console_app(MCR7Snapshot PRODUCT_NAME "MCR7Snapshot")
    target_sources(MCR7Snapshot PRIVATE
        Tests/Snapshot.cpp
        Source/Core/Params.cpp Source/Core/Project.cpp Source/Core/Presets.cpp Source/Core/DrumSynth.cpp Source/Core/Control.cpp
        Source/Engine/SamplerEngine.cpp
        Source/Engine/ToneEngine.cpp Source/Engine/DrumEngine.cpp Source/Engine/GlobalFx.cpp Source/Engine/Mfx.cpp Source/Engine/Scatter.cpp Source/DSP/Wavetables.cpp Source/Engine/Sequencer.cpp
        Source/PluginProcessor.cpp
        Source/UI/LookAndFeel.cpp Source/UI/Widgets.cpp Source/UI/Pages.cpp Source/UI/PluginEditor.cpp Source/UI/EditorFiles.cpp Source/UI/EditorSequence.cpp Source/UI/Workspace.cpp)
    target_include_directories(MCR7Snapshot PRIVATE Source)
    target_compile_definitions(MCR7Snapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Build_Standalone=0 MCR7_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(MCR7Snapshot PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
