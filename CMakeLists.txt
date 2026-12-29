cmake_minimum_required(VERSION 3.22)
project(VXDraw VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VXDRAW_ENABLE_ARA "Enable ARA support for VXDrawARA" ON)
set(VXDRAW_ARA_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ARA_SDK" CACHE PATH "Path to ARA SDK")

# Giữ khối nạp JUCE của bạn ở đây (find_package hoặc FetchContent_MakeAvailable)
# Ví dụ:
# find_package(JUCE CONFIG REQUIRED)

set(VXDRAW_HAS_LOCAL_ARA_SDK FALSE)
if(VXDRAW_ENABLE_ARA
   AND EXISTS "${VXDRAW_ARA_SDK_DIR}/ARA_API/ARAInterface.h"
   AND EXISTS "${VXDRAW_ARA_SDK_DIR}/ARA_Library/Utilities/ARAAudioReader.h")
    set(VXDRAW_HAS_LOCAL_ARA_SDK TRUE)
    juce_set_ara_sdk_path("${VXDRAW_ARA_SDK_DIR}")
endif()

set(VXDRAW_CORE_SOURCES
    Source/Core/RegionStore.cpp
    Source/Core/VocalBuffer.cpp
    Source/DSP/PhoneEffect.cpp
    Source/DSP/StutterEffect.cpp
    Source/DSP/ReverseEffect.cpp
    Source/DSP/ThrowEffect.cpp
    Source/PluginEditor.cpp
)

add_library(VXDrawCore OBJECT ${VXDRAW_CORE_SOURCES})
target_include_directories(VXDrawCore PUBLIC Source)
target_link_libraries(VXDrawCore PUBLIC
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

function(vxdraw_configure_common target_name)
    target_sources(${target_name} PRIVATE
        Source/PluginProcessor.cpp
        $<TARGET_OBJECTS:VXDrawCore>
    )
    target_include_directories(${target_name} PRIVATE Source)
    juce_generate_juce_header(${target_name})
    target_link_libraries(${target_name} PRIVATE
        VXDrawCore
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
    )
endfunction()

# 1. Bản FX (non-ARA): Track FX / pass-through trên REAPER
juce_add_plugin(VXDrawFX
    COMPANY_NAME "MinhNhatAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    IS_ARA_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE MnhA
    PLUGIN_CODE Vxfx
    FORMATS VST3
    PRODUCT_NAME "VXDraw FX"
)
vxdraw_configure_common(VXDrawFX)
target_compile_definitions(VXDrawFX PRIVATE JucePlugin_Enable_ARA=0)

# 2. Bản ARA: dùng third_party/ARA_SDK cục bộ
if(VXDRAW_HAS_LOCAL_ARA_SDK)
    juce_add_plugin(VXDrawARA
        COMPANY_NAME "MinhNhatAudio"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        IS_ARA_EFFECT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE MnhA
        PLUGIN_CODE Vxar
        FORMATS VST3
        PRODUCT_NAME "VXDraw ARA"
    )
    vxdraw_configure_common(VXDrawARA)

    target_include_directories(VXDrawARA PRIVATE
        "${VXDRAW_ARA_SDK_DIR}"
        "${VXDRAW_ARA_SDK_DIR}/ARA_API"
        "${VXDRAW_ARA_SDK_DIR}/ARA_Library"
    )
    target_compile_definitions(VXDrawARA PRIVATE
        JucePlugin_Enable_ARA=1
        JUCE_ARA=1
    )

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/ARA/VXDrawARADocumentController.cpp")
        target_sources(VXDrawARA PRIVATE Source/ARA/VXDrawARADocumentController.cpp)
    endif()
endif()