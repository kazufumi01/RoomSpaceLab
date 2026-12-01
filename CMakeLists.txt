cmake_minimum_required(VERSION 3.22)

# ---- macOS 設定（project() より前に書く必要がある） ----------------------
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures")

# ---- Windows 設定 ----------------------------------------------------------
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(RoomSpaceLab VERSION 0.1.6 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RSL_COPY_AFTER_BUILD "Copy plugins to the user plug-in folders after build" ON)

set(JUCE_PATH "" CACHE PATH "Local JUCE folder (optional)")
set(JUCE_GIT_TAG "9.0.4" CACHE STRING "JUCE tag to fetch when JUCE_PATH is empty")
if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${JUCE_GIT_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(RSL_FORMATS AU VST3 Standalone)
else()
    set(RSL_FORMATS VST3 Standalone)
endif()

juce_add_plugin(RoomSpaceLab
    PRODUCT_NAME              "Room Space"
    COMPANY_NAME              "JPK"
    BUNDLE_ID                 com.jpk.roomspacelab
    PLUGIN_MANUFACTURER_CODE  Jpkl
    PLUGIN_CODE               RmSp
    FORMATS                   ${RSL_FORMATS}
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    AU_MAIN_TYPE              kAudioUnitType_Effect
    VST3_CATEGORIES           Fx Reverb
    COPY_PLUGIN_AFTER_BUILD   ${RSL_COPY_AFTER_BUILD})

target_sources(RoomSpaceLab PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(RoomSpaceLab PRIVATE Source)

target_compile_definitions(RoomSpaceLab PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1)

if(MSVC)
    target_compile_options(RoomSpaceLab PRIVATE /utf-8)
endif()

target_link_libraries(RoomSpaceLab
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
