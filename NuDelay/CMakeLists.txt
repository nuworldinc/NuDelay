cmake_minimum_required(VERSION 3.22)
project(NuDelay VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location (same pattern as NuShine/NuDouble/NuLevel/NuReel/NuVerb):
# beside the project, else the shared dev-tree checkout. Override:
# -DJUCE_DIR=...
set(_NUDELAY_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NUDELAY_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NUDELAY_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NUDELAY_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NUDELAY_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NUDELAY_FORMATS AU)
endif()

# AAX (Pro Tools native) — in the tree from NuDelay's FIRST build
# (Dec 10, 2026), per Sonny's AAX-every-build rule, mirroring the
# Dec 8 NuVox/NuMic pattern. Requires Avid's AAX SDK + PACE signing.
# The SDK is Avid-confidential under Sonny's developer agreement:
# it is NEVER committed to this repo and never uploaded anywhere public.
# Point AAX_SDK_PATH at a local/private copy of the SDK (or set the
# AAX_SDK_PATH environment variable). Without the juce_set_aax_sdk_path
# call JUCE silently falls back to the headers-only stub bundled inside
# JUCE, which cannot build a real AAX.
option(NUDELAY_BUILD_AAX "Build AAX (requires the Avid AAX SDK)" OFF)
set(AAX_SDK_PATH "" CACHE PATH "Path to the Avid AAX SDK (confidential; never commit it)")
if(NUDELAY_BUILD_AAX)
    list(APPEND NUDELAY_FORMATS AAX)
    if(NOT AAX_SDK_PATH AND DEFINED ENV{AAX_SDK_PATH})
        set(AAX_SDK_PATH "$ENV{AAX_SDK_PATH}")
    endif()
    if(NOT AAX_SDK_PATH)
        message(FATAL_ERROR
            "NUDELAY_BUILD_AAX is ON but AAX_SDK_PATH is not set. "
            "Pass -DAAX_SDK_PATH=<path to the Avid AAX SDK folder>.")
    endif()
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
endif()

set(NUDELAY_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NUDELAY_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuDelay
    ${NUDELAY_VST3_MANIFEST_ARG}
    VERSION 1.0.0
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuDl
    FORMATS ${NUDELAY_FORMATS}
    PRODUCT_NAME "NuDelay"
    DESCRIPTION "Ducking tempo delay: repeats in time with the song that tuck under the vocal"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AAX_CATEGORY "AAX_ePlugInCategory_Delay"
    VST3_CATEGORIES "Fx")

juce_generate_juce_header(NuDelay)

# Face artwork EXTRACTED FROM THE APPROVED STILL by
# Assets/extract_assets.py (knobs, screws, face and panel textures —
# live and bypassed variants) and embedded, following the NuShine
# approach.
juce_add_binary_data(NuDelayAssets SOURCES
    Assets/face_bg.png
    Assets/face_bg_grey.png
    Assets/knob.png
    Assets/knob_grey.png
    Assets/panel_tex.png
    Assets/panel_tex_grey.png
    Assets/screw.png
    Assets/screw_grey.png)

target_sources(NuDelay PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuDelay PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuDelay PRIVATE -include cstring)
endif()

target_compile_definitions(NuDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuDelay PRIVATE
    NuDelayAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Duke's bench harness.
juce_add_console_app(NuDelayTest PRODUCT_NAME "NuDelayTest")
juce_generate_juce_header(NuDelayTest)
target_sources(NuDelayTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuDelayTest PRIVATE Source)
target_compile_definitions(NuDelayTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuDelayTest PRIVATE
    NuDelayAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Editor snapshot tool for the face pass.
juce_add_console_app(NuDelayShot PRODUCT_NAME "NuDelayShot")
juce_generate_juce_header(NuDelayShot)
target_sources(NuDelayShot PRIVATE Tests/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuDelayShot PRIVATE Source)
target_compile_definitions(NuDelayShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuDelayShot PRIVATE
    NuDelayAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
