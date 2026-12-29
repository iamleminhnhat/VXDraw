cmake_minimum_required(VERSION 3.22)

project(VXDraw VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Chi bat sccache khi khong dung MSBuild/Visual Studio generator (tranh xung dot launcher)
find_program(SCCACHE_PROGRAM sccache)
if(SCCACHE_PROGRAM AND NOT CMAKE_GENERATOR MATCHES "^Visual Studio")
    set(CMAKE_C_COMPILER_LAUNCHER "${SCCACHE_PROGRAM}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${SCCACHE_PROGRAM}" CACHE STRING "" FORCE)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(juce)

juce_add_plugin(VXDraw
    COMPANY_NAME "VXDraw"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE VxDr
    PLUGIN_CODE VxDw
    FORMATS VST3
    PRODUCT_NAME "VXDraw"
)

juce_generate_juce_header(VXDraw)

target_sources(VXDraw PRIVATE
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/RegionStore.h
    Source/RegionStore.cpp
    Source/DSP/PhoneEffect.cpp
    Source/DSP/StutterEffect.cpp
    Source/DSP/ReverseEffect.cpp
    Source/DSP/ThrowEffect.cpp
    Source/DSP/TapeEffect.h
    Source/DSP/TapeEffect.cpp
    Source/DSP/DemonEffect.h
    Source/DSP/DemonEffect.cpp
    Source/DSP/DoublerEffect.h
    Source/DSP/DoublerEffect.cpp
)

target_include_directories(VXDraw PRIVATE
    Source
    Source/DSP
)

target_compile_definitions(VXDraw PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VXDraw PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)