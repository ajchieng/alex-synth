cmake_minimum_required(VERSION 3.22)

# ---------------------------------------------------------------------------------------------
# Soliton - hybrid wavetable / sample / granular synthesizer
#
#   AU (Logic, GarageBand, MainStage) . VST3 (Ableton Live, FL Studio, Cubase, Studio One,
#   Reaper, Bitwig ...) . CLAP (Bitwig, Reaper, Studio One, FL Studio) . Standalone
#
# Everything that identifies the product lives in the block below. Once you have shipped a
# release, never change the two four-character codes or the bundle id: hosts key saved
# sessions and automation on them.
# ---------------------------------------------------------------------------------------------
set(SOLITON_PRODUCT_NAME      "Soliton"             CACHE STRING "Name shown in hosts and in the UI")
set(SOLITON_COMPANY_NAME      "Chieng"              CACHE STRING "Manufacturer name shown in hosts")
set(SOLITON_BUNDLE_ID         "com.chieng.soliton"  CACHE STRING "Bundle identifier / CLAP id")
set(SOLITON_MANUFACTURER_CODE "Chng"                CACHE STRING "4 characters, at least one upper case")
set(SOLITON_PLUGIN_CODE       "Sltn"                CACHE STRING "4 characters, at least one upper case")
set(SOLITON_COPYRIGHT         "Copyright (c) 2026 ${SOLITON_COMPANY_NAME}" CACHE STRING "Copyright line written into the bundles")

option(SOLITON_UNIVERSAL   "Build a universal (arm64 + x86_64) binary on macOS"             OFF)
option(SOLITON_BUILD_CLAP  "Also build the CLAP format (needs ./clap-juce-extensions)"      ON)
option(SOLITON_BUILD_TESTS "Build the engine tests, the offline renderer and the UI snapshot tool" ON)
option(SOLITON_COPY_AFTER_BUILD "Install the plug-ins into the user's plug-in folders after each build" OFF)

# These two must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
if(SOLITON_UNIVERSAL)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

project(Soliton VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# JUCE lives in ./JUCE (see scripts/bootstrap.sh). Override with -DJUCE_PATH=/path/to/JUCE.
set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "Path to the JUCE framework")
if(NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${JUCE_PATH}. Run scripts/bootstrap.sh first.")
endif()
add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

if(APPLE)
    set(SOLITON_FORMATS AU VST3 Standalone)
else()
    set(SOLITON_FORMATS VST3 Standalone)
endif()

# ---------------------------------------------------------------------------------------------
# Engine: plain C++20, no JUCE. Everything that makes sound lives here.
# ---------------------------------------------------------------------------------------------
include(cmake/Sources.cmake)

add_library(soliton_engine STATIC ${SOLITON_ENGINE_SOURCES})
target_include_directories(soliton_engine PUBLIC Source)
target_compile_features(soliton_engine PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(soliton_engine PRIVATE /W4 /fp:fast)
else()
    target_compile_options(soliton_engine PRIVATE
        -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion
        -fno-math-errno -fno-trapping-math -ffp-contract=fast)
endif()

# ---------------------------------------------------------------------------------------------
# Assets
# ---------------------------------------------------------------------------------------------
include(cmake/Licences.cmake)
file(GLOB_RECURSE SOLITON_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Presets/*.solpreset")
juce_add_binary_data(SolitonAssets
    NAMESPACE SolitonAssets
    HEADER_NAME SolitonAssets.h
    SOURCES
        Assets/Fonts/Inter-Regular.ttf
        Assets/Fonts/Inter-Medium.ttf
        Assets/Fonts/Inter-SemiBold.ttf
        Assets/Fonts/Inter-Bold.ttf
        "Assets/Manual/Soliton Manual.html"
        "${SOLITON_LICENCES_FILE}"
        ${SOLITON_PRESET_FILES})
set_target_properties(SolitonAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------------------------
# Plug-in
# ---------------------------------------------------------------------------------------------
juce_add_plugin(Soliton
    VERSION                     ${PROJECT_VERSION}
    COMPANY_NAME                "${SOLITON_COMPANY_NAME}"
    PRODUCT_NAME                "${SOLITON_PRODUCT_NAME}"
    BUNDLE_ID                   ${SOLITON_BUNDLE_ID}
    PLUGIN_MANUFACTURER_CODE    ${SOLITON_MANUFACTURER_CODE}
    PLUGIN_CODE                 ${SOLITON_PLUGIN_CODE}
    COMPANY_COPYRIGHT           "${SOLITON_COPYRIGHT}"
    DESCRIPTION                 "Hybrid wavetable, sample and granular synthesizer"
    ICON_BIG                    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Icon/Soliton.png"
    FORMATS                     ${SOLITON_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    VST3_CATEGORIES             Instrument Synth
    MICROPHONE_PERMISSION_ENABLED FALSE
    PLIST_TO_MERGE              "<plist><dict><key>LSMinimumSystemVersion</key><string>${CMAKE_OSX_DEPLOYMENT_TARGET}</string></dict></plist>"
    COPY_PLUGIN_AFTER_BUILD     ${SOLITON_COPY_AFTER_BUILD})

target_sources(Soliton PRIVATE ${SOLITON_PLUGIN_SOURCES} ${SOLITON_UI_SOURCES})
target_include_directories(Soliton PRIVATE Source)

target_compile_definitions(Soliton PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    SOLITON_VERSION_STRING="${PROJECT_VERSION}"
    SOLITON_PRODUCT_NAME="${SOLITON_PRODUCT_NAME}"
    SOLITON_COMPANY_NAME="${SOLITON_COMPANY_NAME}")

target_link_libraries(Soliton
    PRIVATE
        soliton_engine
        SolitonAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(SOLITON_BUILD_CLAP AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/clap-juce-extensions/CMakeLists.txt")
    add_subdirectory(clap-juce-extensions EXCLUDE_FROM_ALL)
    clap_juce_extensions_plugin(TARGET Soliton
        CLAP_ID "${SOLITON_BUNDLE_ID}"
        CLAP_FEATURES instrument synthesizer stereo)
    if(APPLE AND TARGET Soliton_CLAP)
        set_target_properties(Soliton_CLAP PROPERTIES
            MACOSX_BUNDLE_COPYRIGHT   "${SOLITON_COPYRIGHT}"
            MACOSX_BUNDLE_INFO_STRING "${SOLITON_PRODUCT_NAME} ${PROJECT_VERSION}")
    endif()
endif()

# ---------------------------------------------------------------------------------------------
# Tests and tools
# ---------------------------------------------------------------------------------------------
if(SOLITON_BUILD_TESTS)
    include(cmake/Tests.cmake)
endif()
