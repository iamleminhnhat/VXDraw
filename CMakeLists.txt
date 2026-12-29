cmake_minimum_required(VERSION 3.22)
project(VXDraw VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VXDRAW_ENABLE_ARA "Enable ARA support for VXDrawARA" ON)
set(VXDRAW_ARA_SDK_DIR "" CACHE PATH "Path to ARA SDK")

# 1. Nạp JUCE trước mọi target/macro của JUCE
# Nếu dùng FetchContent (khuyên dùng cho CI khi cache build/_deps):
include(FetchContent)
if(NOT TARGET juce::juce_audio_utils)
    if(EXISTS "${CMAKE_BINARY_DIR}/_deps/juce-src/CMakeLists.txt")
        add_subdirectory("${CMAKE_BINARY_DIR}/_deps/juce-src" "${CMAKE_BINARY_DIR}/_deps/juce-build")
    else()
        FetchContent_Declare(
            juce
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(juce)
    endif()
endif()

# Nếu runner đã cài sẵn JUCE CONFIG thì dùng find_package thay cho khối FetchContent ở trên:
# find_package(JUCE CONFIG REQUIRED)

set(VXDRAW_ARA_SDK_PATH "${VXDRAW_ARA_SDK_DIR}")
if(VXDRAW_ARA_SDK_PATH STREQUAL "" AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/ARA_SDK")
    set(VXDRAW_ARA_SDK_PATH "${CMAKE_SOURCE_DIR}/third_party/ARA_SDK")
endif()

if(VXDRAW_ENABLE_ARA AND EXISTS "${VXDRAW_ARA_SDK_PATH}/ARA_API")
    juce_set_ara_sdk_path("${VXDRAW_ARA_SDK_PATH}")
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

# 2. Bản FX (non-ARA): dùng cho REAPER Track FX / bypass / pass-through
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

# 3. Bản ARA: chỉ bật khi VXDRAW_ENABLE_ARA ON và có ARA SDK hợp lệ
if(VXDRAW_ENABLE_ARA AND EXISTS "${VXDRAW_ARA_SDK_PATH}/ARA_API")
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
    target_compile_definitions(VXDrawARA PRIVATE
        JucePlugin_Enable_ARA=1
        JUCE_ARA=1
    )

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/ARA/VXDrawARADocumentController.cpp")
        target_sources(VXDrawARA PRIVATE Source/ARA/VXDrawARADocumentController.cpp)
    endif()
endif()