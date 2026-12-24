cmake_minimum_required(VERSION 3.22)

# macOS defaults (Universal Binary arm64 + x86_64, macOS 11.0+)
if(APPLE)
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET OR CMAKE_OSX_DEPLOYMENT_TARGET STREQUAL "")
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
    endif()
    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES OR CMAKE_OSX_ARCHITECTURES STREQUAL "")
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS build architectures")
    endif()
endif()

project(Modenfeld82 VERSION 1.0.1 LANGUAGES C CXX)

if(UNIX AND CMAKE_BINARY_DIR MATCHES "'")
    message(FATAL_ERROR
        "CMAKE_BINARY_DIR contains a single quote ('): ${CMAKE_BINARY_DIR}\n"
        "JUCE's vst3_helper post-build command uses shell redirection that breaks on single quotes in the build path.\n"
        "Please pass an out-of-tree build directory without quotes (e.g. -B /tmp/modenfeld82-build) "
        "or rename the checkout directory (e.g. Modenfeld-82).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Static MSVC runtime so Windows VST3/Standalone need no external VC++ redistributable
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Default to Release on single-config generators if no build type was specified
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

# ------------------------------------------------------------------------------
# JUCE Discovery: local path (-DJUCE_DIR=...) or automatic FetchContent fallback
# ------------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional; falls back to FetchContent)")
set(JUCE_TAG "9.0.7" CACHE STRING "JUCE Git tag to fetch when JUCE_DIR is not provided")

if(NOT JUCE_DIR)
    get_filename_component(_default_local_juce "${CMAKE_CURRENT_SOURCE_DIR}/../../../git/JUCE" ABSOLUTE)
    if(EXISTS "${_default_local_juce}/CMakeLists.txt")
        set(JUCE_DIR "${_default_local_juce}" CACHE PATH "Path to a local JUCE checkout" FORCE)
    endif()
endif()

if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "Modenfeld '82: Using local JUCE at ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    message(STATUS "Modenfeld '82: Fetching JUCE ${JUCE_TAG} via FetchContent")
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        "${JUCE_TAG}"
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
# Platform-specific plugin formats
#   Linux:   VST3, LV2, Standalone
#   Windows: VST3, Standalone
#   macOS:   VST3, AU, Standalone
# ------------------------------------------------------------------------------
if(APPLE)
    set(_default_formats AU VST3 Standalone)
elseif(WIN32)
    set(_default_formats VST3 Standalone)
else()
    set(_default_formats VST3 LV2 Standalone)
endif()

set(MODENFELD_FORMATS "${_default_formats}" CACHE STRING "Plugin formats to build")

option(MODENFELD_COPY_PLUGIN_AFTER_BUILD "Install built plugins to user plugin folders after build" OFF)
if(MODENFELD_COPY_PLUGIN_AFTER_BUILD)
    set(_copy_after_build TRUE)
else()
    set(_copy_after_build FALSE)
endif()

message(STATUS "Modenfeld '82: Building formats: ${MODENFELD_FORMATS}")

# ------------------------------------------------------------------------------
# Plugin Target
# ------------------------------------------------------------------------------
juce_add_plugin(Modenfeld82
    VERSION                     "${PROJECT_VERSION}"
    COMPANY_NAME                "Haba the Jut"
    COMPANY_WEBSITE             "https://hagenbarz.de"
    COMPANY_EMAIL               "mail@hagenbarz.de"
    BUNDLE_ID                   "com.HabatheJut.Modenfeld82"
    PLUGIN_NAME                 "Modenfeld '82"
    PRODUCT_NAME                "Modenfeld 82"
    DESCRIPTION                 "Quantec-inspired time-invariant modal room simulator"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${_copy_after_build}
    PLUGIN_MANUFACTURER_CODE    HbTJ
    PLUGIN_CODE                 MF82
    FORMATS                     ${MODENFELD_FORMATS}
    VST3_CATEGORIES             Fx Reverb
    LV2URI                      "https://hagenbarz.de/plugins/Modenfeld82"
    LV2_PLUGIN_CLASS            ReverbPlugin
    AU_MAIN_TYPE                kAudioUnitType_Effect
    AU_EXPORT_PREFIX            Modenfeld82AU
    NEEDS_WEB_BROWSER           FALSE
    NEEDS_CURL                  FALSE
)

juce_generate_juce_header(Modenfeld82)

target_sources(Modenfeld82
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/QrsParameters.h
        Source/QrsDsp.h
        Source/QrsLookAndFeel.h
)

target_compile_definitions(Modenfeld82
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_compile_options(Modenfeld82
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
        $<$<CXX_COMPILER_ID:MSVC>:/MP>
)

target_link_libraries(Modenfeld82
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        $<$<AND:$<CXX_COMPILER_ID:GNU>,$<CONFIG:Release>>:-flto=auto>
        juce::juce_recommended_warning_flags
)
