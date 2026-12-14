cmake_minimum_required(VERSION 3.22)

project(MojoBox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Zielprozessor: AMD Phenom II (nur SSE/SSE2/SSE3, kein SSSE3/SSE4/AVX).
# MSVC x64 erzeugt ohne /arch-Schalter ausschliesslich SSE2-Code. Wir setzen
# bewusst KEIN /arch und verbieten es zur Sicherheit explizit.
# Unter GCC/Clang (nur fuer lokale Tests) ebenfalls auf Basis-x86-64 bleiben.
# ---------------------------------------------------------------------------
if(MSVC)
    # Statische Laufzeit: das Plugin braucht keine separat installierte VC++-Runtime
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    string(FIND "${CMAKE_CXX_FLAGS}" "/arch:" _archpos)
    if(NOT _archpos EQUAL -1)
        message(FATAL_ERROR "Kein /arch-Flag erlaubt (Zielprozessor hat kein AVX/SSE4)")
    endif()
else()
    add_compile_options(-march=x86-64 -mtune=generic)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MojoBox
    COMPANY_NAME                "Homebrew Audio"
    BUNDLE_ID                   "org.homebrew.mojobox"
    PLUGIN_MANUFACTURER_CODE    Hbrw
    PLUGIN_CODE                 MjBx
    PRODUCT_NAME                "Mojo Box"
    FORMATS                     VST3
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Distortion EQ)

target_sources(MojoBox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(MojoBox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MojoBox
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline-Tests (Stille, sehr laute Signale, Denormals, Samplerates, Blockgroessen)
# ---------------------------------------------------------------------------
option(MOJOBOX_BUILD_TESTS "Offline-Tests bauen" ON)
if(MOJOBOX_BUILD_TESTS)
    juce_add_console_app(MojoBoxTests PRODUCT_NAME "MojoBoxTests")
    target_sources(MojoBoxTests PRIVATE
        tests/OfflineTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_compile_definitions(MojoBoxTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        MOJOBOX_OFFLINE_TEST=1
        JucePlugin_Name="Mojo Box"
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0)
    target_link_libraries(MojoBoxTests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
