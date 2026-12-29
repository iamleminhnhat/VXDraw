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

set(VXDRAW_ARA_SDK_DIR "" CACHE PATH "Path to Celemony ARA SDK")
file(TO_CMAKE_PATH "${VXDRAW_ARA_SDK_DIR}" VXDRAW_ARA_SDK_DIR_NORM)

if(VXDRAW_ENABLE_ARA
   AND VXDRAW_ARA_SDK_DIR_NORM
   AND EXISTS "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_API"
   AND EXISTS "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_Library")
    juce_set_ara_sdk_path("${VXDRAW_ARA_SDK_DIR_NORM}")
    set(VXDRAW_BUILD_ARA ON)
else()
    set(VXDRAW_BUILD_ARA OFF)
    if(VXDRAW_ENABLE_ARA)
        message(WARNING "VXDraw ARA SDK folders not found under: ${VXDRAW_ARA_SDK_DIR_NORM}")
    endif()
endif()

message(STATUS "VXDraw ARA SDK dir: ${VXDRAW_ARA_SDK_DIR_NORM}")
message(STATUS "VXDRAW_BUILD_ARA=${VXDRAW_BUILD_ARA}")

juce_add_plugin(VXDraw
    COMPANY_NAME "MinhNhatAudio"
    IS_ARA_EFFECT TRUE
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Mnat
    PLUGIN_CODE Vxdr
    FORMATS VST3 AU
    PRODUCT_NAME "VXDraw"
)

target_sources(VXDraw PRIVATE
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/ARA/VXDrawARADocumentController.h
    Source/ARA/VXDrawARADocumentController.cpp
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

if(VXDRAW_BUILD_ARA)
    target_include_directories(VXDraw PRIVATE
        "${VXDRAW_ARA_SDK_DIR_NORM}"
        "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_API"
        "${VXDRAW_ARA_SDK_DIR_NORM}/ARA_Library"
    )
endif()

target_compile_definitions(VXDraw PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JucePlugin_Enable_ARA=$<BOOL:${VXDRAW_BUILD_ARA}>
)

if(VXDRAW_BUILD_ARA)
    target_compile_definitions(VXDraw PUBLIC
        JUCE_ARA=1
    )
endif()

target_link_libraries(VXDraw
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)