cmake_minimum_required(VERSION 3.22)
project(VXDraw VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VXDRAW_ENABLE_ARA "Enable ARA support when SDK is available" ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
)
FetchContent_MakeAvailable(JUCE)

set(VXDRAW_DEFAULT_ARA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ARA_SDK")
if(EXISTS "${VXDRAW_DEFAULT_ARA_DIR}/ARA_API")
    set(VXDRAW_ARA_SDK_DIR "${VXDRAW_DEFAULT_ARA_DIR}" CACHE PATH "Path to Celemony ARA SDK")
else()
    set(VXDRAW_ARA_SDK_DIR "" CACHE PATH "Path to Celemony ARA SDK")
endif()

file(TO_CMAKE_PATH "${VXDRAW_ARA_SDK_DIR}" VXDRAW_ARA_SDK_DIR_NORM)

set(VXDRAW_BUILD_ARA OFF)
if(VXDRAW_ENABLE_ARA
   AND VXDRAW_ARA_SDK_DIR_NORM
   AND EXISTS "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_API/ARAInterface.h"
   AND EXISTS "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_Library/Utilities/ARAAudioReader.h")
    juce_set_ara_sdk_path("${VXDRAW_ARA_SDK_DIR_NORM}")
    set(VXDRAW_BUILD_ARA ON)
elseif(VXDRAW_ENABLE_ARA)
    message(WARNING "VXDraw ARA SDK not complete under: ${VXDRAW_ARA_SDK_DIR_NORM}")
endif()

set(VXDRAW_CORE_SOURCES
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/Core/RegionStore.h
    Source/Core/RegionStore.cpp
    Source/Core/VocalBuffer.h
    Source/Core/VocalBuffer.cpp
    Source/DSP/PhoneEffect.h
    Source/DSP/PhoneEffect.cpp
    Source/DSP/StutterEffect.h
    Source/DSP/StutterEffect.cpp
    Source/DSP/ReverseEffect.h
    Source/DSP/ReverseEffect.cpp
    Source/DSP/ThrowEffect.h
    Source/DSP/ThrowEffect.cpp
    Source/UI/WaveformCanvas.h
    Source/UI/WaveformCanvas.cpp
)

add_library(VXDrawCore OBJECT ${VXDRAW_CORE_SOURCES})
target_include_directories(VXDrawCore PUBLIC Source)
target_compile_definitions(VXDrawCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(VXDrawCore PUBLIC
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

function(vxdraw_attach_common target_name enable_ara)
    target_sources(${target_name} PRIVATE $<TARGET_OBJECTS:VXDrawCore>)
    target_include_directories(${target_name} PRIVATE Source)
    target_compile_definitions(${target_name} PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JucePlugin_Enable_ARA=${enable_ara}
    )
    target_link_libraries(${target_name} PRIVATE
        VXDrawCore
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
    )
endfunction()

juce_add_plugin(VXDrawFX
    COMPANY_NAME "MinhNhatAudio"
    IS_ARA_EFFECT FALSE
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Mnat
    PLUGIN_CODE Vxfx
    FORMATS VST3
    PRODUCT_NAME "VXDraw FX"
)
vxdraw_attach_common(VXDrawFX 0)

if(VXDRAW_BUILD_ARA)
    juce_add_plugin(VXDrawARA
        COMPANY_NAME "MinhNhatAudio"
        IS_ARA_EFFECT TRUE
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Mnat
        PLUGIN_CODE Vxar
        FORMATS VST3
        PRODUCT_NAME "VXDraw ARA"
    )
    vxdraw_attach_common(VXDrawARA 1)
    target_sources(VXDrawARA PRIVATE
        Source/ARA/VXDrawARADocumentController.h
        Source/ARA/VXDrawARADocumentController.cpp
    )
    target_include_directories(VXDrawARA PRIVATE
        "${VXDRAW_ARA_SDK_DIR_NORM}"
        "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_API"
        "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_Library"
    )
    target_compile_definitions(VXDrawARA PRIVATE JUCE_ARA=1)
endif()