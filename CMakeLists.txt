cmake_minimum_required(VERSION 3.22)

project(MojoBox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Zielprozessor: AMD Phenom II (SSE, SSE2, SSE3, SSE4a - KEIN SSSE3/SSE4.1/AVX).
#
# ACHTUNG: Der Microsoft-Compiler cl.exe (MSVC 19.5x / VS 2026) erzeugt auf x64
# auch ohne /arch-Schalter SSE4.1-Befehle (z. B. pminud) - nachgewiesen im CI.
# Deshalb wird unter Windows clang-cl mit -march=x86-64 (= reines SSE2) benutzt.
# ---------------------------------------------------------------------------
if(MSVC)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "Bitte clang-cl verwenden: cl.exe erzeugt SSE4.1-Code, der auf dem Phenom II abstuerzt.")
    endif()
    # Statische Laufzeit: das Plugin braucht keine separat installierte VC++-Runtime
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    string(FIND "${CMAKE_CXX_FLAGS}" "/arch:" _archpos)
    if(NOT _archpos EQUAL -1)
        message(FATAL_ERROR "Kein /arch-Flag erlaubt (Zielprozessor hat kein AVX/SSE4)")
    endif()
endif()
add_compile_options(-march=x86-64 -mtune=generic)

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

juce_add_binary_data(MojoBoxAssets
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        Resources/fonts/Yellowtail-Regular.ttf
        Resources/fonts/BarlowSemiCondensed-Medium.ttf
        Resources/fonts/BarlowSemiCondensed-SemiBold.ttf)

target_sources(MojoBox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(MojoBox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Nicht benoetigte Audio-Codecs abschalten (weniger Code, keine fremden SIMD-Pfade)
    JUCE_USE_FLAC=0
    JUCE_USE_OGGVORBIS=0
    JUCE_USE_OPUS=0
    JUCE_USE_WEBP=0
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_USE_LAME_AUDIO_FORMAT=0
    JUCE_USE_WINDOWS_MEDIA_FORMAT=0)

target_link_libraries(MojoBox
    PRIVATE
        MojoBoxAssets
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
    # Unveraenderte Airwindows-Originale als Referenz fuer Bit-Vergleiche
    set(AW_PLUGINS PearLiteEQ WoodenBox WoodenChest Weave Tube2)
    set(AW_REF_SOURCES)
    foreach(aw ${AW_PLUGINS})
        set(_f1 third_party/airwindows/${aw}/${aw}.cpp)
        set(_f2 third_party/airwindows/${aw}/${aw}Proc.cpp)
        set(_f3 tests/reference/Ref_${aw}.cpp)
        list(APPEND AW_REF_SOURCES ${_f1} ${_f2} ${_f3})
        set_source_files_properties(${_f1} ${_f2} ${_f3} PROPERTIES
            COMPILE_DEFINITIONS "createEffectInstance=createEffectInstance_${aw}"
            INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/airwindows/${aw}")
    endforeach()
    add_library(AirwindowsReference STATIC ${AW_REF_SOURCES} tests/reference/RefFactory.cpp)
    target_include_directories(AirwindowsReference PUBLIC tests/reference)
    if(MSVC)
        target_compile_options(AirwindowsReference PRIVATE /w)
    else()
        target_compile_options(AirwindowsReference PRIVATE -w)
    endif()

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
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_WEBP=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0
        JucePlugin_Name="Mojo Box"
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0)
    target_include_directories(MojoBoxTests PRIVATE third_party/airwindows)
    target_link_libraries(MojoBoxTests PRIVATE
        AirwindowsReference
        MojoBoxAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    # Laedt die gebaute .vst3 wie eine DAW (Latenz, Impuls, Zustand)
    juce_add_console_app(MojoBoxHostTest PRODUCT_NAME "MojoBoxHostTest")
    target_sources(MojoBoxHostTest PRIVATE tests/HostTest.cpp)
    target_compile_definitions(MojoBoxHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_WEBP=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0)
    target_link_libraries(MojoBoxHostTest PRIVATE
        juce::juce_audio_processors
        juce::juce_recommended_config_flags)
endif()
