cmake_minimum_required(VERSION 3.22)

# Windows: static runtime, so the plugin needs no extra installs
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# macOS: universal binary (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")

project(GCODrums VERSION 1.0.0)

# ---------------------------------------------------------------------------
# Which kit to build. The engine and UI are the same; Source/Kit.h holds the
# kit's channels, drums and names.
#   StudioA  -> "GCO Drums - Studio A"
#   Mirifico -> "GCO Drums - Mirifico"
# ---------------------------------------------------------------------------
set(SAD_KIT "StudioA" CACHE STRING "Kit to build: StudioA or Mirifico")
set_property(CACHE SAD_KIT PROPERTY STRINGS StudioA Mirifico)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Identity (same manufacturer as GCO BusComp, so they group together in DAWs)
# ---------------------------------------------------------------------------
set(SAD_COMPANY_NAME      "GCO Studios")
set(SAD_MANUFACTURER_CODE "Gcos")
if(SAD_KIT STREQUAL "Mirifico")
    set(SAD_PRODUCT_NAME  "GCO Drums - Mirifico")
    set(SAD_BUNDLE_ID     "com.gcostudios.gcodrumsmirifico")
    set(SAD_PLUGIN_CODE   "Gdmf")
    set(SAD_KIT_MIRIFICO  1)
    set(SAD_BACKGROUND    Resources/mirifico/background.jpg)
else()
    set(SAD_PRODUCT_NAME  "GCO Drums - Studio A")
    set(SAD_BUNDLE_ID     "com.gcostudios.gcodrums")
    set(SAD_PLUGIN_CODE   "Gdrm")
    set(SAD_KIT_MIRIFICO  0)
    set(SAD_BACKGROUND    Resources/background.jpg)
endif()

option(SAD_COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" OFF)

# ---------------------------------------------------------------------------
# Dependencies (downloaded automatically). To use a local copy instead, pass
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
#   -DFETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS=/path/to/clap-juce-extensions
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG        6da5b6dc5b3c342c99409410c2251c3f95a0b761)
FetchContent_MakeAvailable(clap-juce-extensions)

set(SAD_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SAD_FORMATS AU)
endif()

juce_add_plugin(GCODrums
    COMPANY_NAME                "${SAD_COMPANY_NAME}"
    BUNDLE_ID                   "${SAD_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE    "${SAD_MANUFACTURER_CODE}"
    PLUGIN_CODE                 "${SAD_PLUGIN_CODE}"
    PRODUCT_NAME                "${SAD_PRODUCT_NAME}"
    FORMATS                     ${SAD_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${SAD_COPY_AFTER_BUILD}
    VST3_CATEGORIES             Instrument Drum Sampler
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE)

clap_juce_extensions_plugin(TARGET GCODrums
    CLAP_ID       "${SAD_BUNDLE_ID}"
    CLAP_FEATURES instrument drum sampler stereo)

juce_add_binary_data(GCODrumsData SOURCES ${SAD_BACKGROUND} Resources/gco_logo.png)

target_sources(GCODrums PRIVATE
    Source/DrumLibrary.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(GCODrums PUBLIC
    SAD_KIT_MIRIFICO=${SAD_KIT_MIRIFICO}
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GCODrums
    PRIVATE
        GCODrumsData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
