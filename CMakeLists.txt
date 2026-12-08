cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "Minimum macOS version")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Windows: link the C++ runtime statically, so the plugins need no Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(CONCERTPHX_BUILD_PLUGIN "Build the plugin (needs JUCE in libs/JUCE)" ON)
option(CONCERTPHX_BUILD_STANDALONE "Build the standalone app" ON)
option(CONCERTPHX_COPY_AFTER_BUILD "Install plugins into the user plugin folders after building" OFF)

project(CONCERTPHX VERSION 0.1.0 LANGUAGES C CXX)
set(CONCERTPHX_RELEASE_STAGE "beta")   # empty for a final release
if(CONCERTPHX_RELEASE_STAGE)
    set(CONCERTPHX_VERSION_STRING "${PROJECT_VERSION}-${CONCERTPHX_RELEASE_STAGE}")
else()
    set(CONCERTPHX_VERSION_STRING "${PROJECT_VERSION}")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Reverb engine: plain C++, shared by the plugin and the calibration tools
# ---------------------------------------------------------------------------
file(GLOB FEENX_DSP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/*.h")
add_library(feenx_dsp STATIC ${FEENX_DSP_SOURCES})
target_include_directories(feenx_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(MSVC)
    target_compile_options(feenx_dsp PRIVATE /bigobj /utf-8)
else()
    target_compile_options(feenx_dsp PRIVATE -O3 -Wall -Wextra)
endif()

# offline renderer of the engine (impulse responses, preset decay calibration)
add_executable(feenx-render "${CMAKE_CURRENT_SOURCE_DIR}/tools/render/main.cpp")
target_link_libraries(feenx-render PRIVATE feenx_dsp)

if(NOT CONCERTPHX_BUILD_PLUGIN)
    return()
endif()

# JUCE: a local copy in libs/JUCE when present, otherwise the pinned release is fetched
set(CONCERTPHX_JUCE_TAG "8.0.15")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
    add_subdirectory(libs/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${CONCERTPHX_JUCE_TAG}
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(plugin_formats VST3)
if(APPLE)
    list(APPEND plugin_formats AU)
elseif(UNIX)
    list(APPEND plugin_formats LV2)
endif()
if(CONCERTPHX_BUILD_STANDALONE)
    list(APPEND plugin_formats Standalone)
endif()

juce_add_plugin(ConcertPHX
    COMPANY_NAME "Concert-PHX"
    COMPANY_WEBSITE "https://github.com/pschopen/concert-phx"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    JUCE_VST3_CAN_REPLACE_VST2 FALSE
    COPY_PLUGIN_AFTER_BUILD ${CONCERTPHX_COPY_AFTER_BUILD}
    # codes kept from Feen-X Reverb so that existing sessions still find the plugin
    PLUGIN_MANUFACTURER_CODE FnxA
    PLUGIN_CODE FxRv
    FORMATS ${plugin_formats}
    PRODUCT_NAME "Concert-PHX"
    BUNDLE_ID "com.github.pschopen.concertphx"
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Reverb
    LV2URI "https://github.com/pschopen/concert-phx"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Concert-PHX processes audio input in the standalone app.")

juce_add_binary_data(feenx_presets SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/data/presets.json")

file(GLOB FEENX_PLUGIN_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.h")
target_sources(ConcertPHX PRIVATE ${FEENX_PLUGIN_SOURCES})
target_include_directories(ConcertPHX PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(ConcertPHX PUBLIC
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    CONCERTPHX_VERSION="${CONCERTPHX_VERSION_STRING}")
target_link_libraries(ConcertPHX
    PRIVATE
        feenx_dsp
        feenx_presets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# offscreen UI snapshot tool (development)
juce_add_gui_app(ConcertPHXSnapshot PRODUCT_NAME "ConcertPHXSnapshot")
target_sources(ConcertPHXSnapshot PRIVATE tools/snapshot/main.cpp ${FEENX_PLUGIN_SOURCES})
target_include_directories(ConcertPHXSnapshot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(ConcertPHXSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_VersionString="${PROJECT_VERSION}"
    CONCERTPHX_VERSION="${CONCERTPHX_VERSION_STRING}"
    JucePlugin_Build_Standalone=0 JUCE_STANDALONE_APPLICATION=0)
target_link_libraries(ConcertPHXSnapshot PRIVATE feenx_dsp feenx_presets juce::juce_audio_utils juce::juce_dsp)
# a console program with main() on Windows (JUCE makes apps WIN32 subsystem executables)
set_target_properties(ConcertPHXSnapshot PROPERTIES WIN32_EXECUTABLE FALSE)
