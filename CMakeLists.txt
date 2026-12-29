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

# Tu dong xac dinh thu muc nguon (Source hoac src)
set(VXDRAW_SRC_ROOT "")
foreach(candidate IN ITEMS "Source" "src")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${candidate}")
        set(VXDRAW_SRC_ROOT "${candidate}")
        break()
    endif()
endforeach()

set(VXDRAW_CANDIDATE_SOURCES
    PluginProcessor.h
    PluginProcessor.cpp
    PluginEditor.h
    PluginEditor.cpp
    RegionStore.h
    RegionStore.cpp
    VocalBuffer.h
    VocalBuffer.cpp
    WaveformCanvas.h
    WaveformCanvas.cpp
    DSP/PhoneEffect.h
    DSP/PhoneEffect.cpp
    DSP/StutterEffect.h
    DSP/StutterEffect.cpp
    DSP/ReverseEffect.h
    DSP/ReverseEffect.cpp
    DSP/ThrowEffect.h
    DSP/ThrowEffect.cpp
    DSP/TapeEffect.h
    DSP/TapeEffect.cpp
    DSP/DemonEffect.h
    DSP/DemonEffect.cpp
    DSP/DoublerEffect.h
    DSP/DoublerEffect.cpp
)

set(VXDRAW_SOURCES "")
set(VXDRAW_INCLUDE_DIRS "")

if(VXDRAW_SRC_ROOT)
    list(APPEND VXDRAW_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/${VXDRAW_SRC_ROOT}"
        "${CMAKE_CURRENT_SOURCE_DIR}/${VXDRAW_SRC_ROOT}/DSP"
    )

    foreach(rel_path IN LISTS VXDRAW_CANDIDATE_SOURCES)
        set(full_path "${CMAKE_CURRENT_SOURCE_DIR}/${VXDRAW_SRC_ROOT}/${rel_path}")
        if(EXISTS "${full_path}")
            list(APPEND VXDRAW_SOURCES "${full_path}")
        endif()
    endforeach()

    file(GLOB_RECURSE VXDRAW_GLOB_SOURCES
        CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${VXDRAW_SRC_ROOT}/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/${VXDRAW_SRC_ROOT}/*.h"
    )
    list(APPEND VXDRAW_SOURCES ${VXDRAW_GLOB_SOURCES})
    list(REMOVE_DUPLICATES VXDRAW_SOURCES)
endif()

# Fallback neu cac file nam o thu muc con khac (vi du DSP/ hoac root)
foreach(extra_dir IN ITEMS "DSP" "dsp" ".")
    set(abs_dir "${CMAKE_CURRENT_SOURCE_DIR}/${extra_dir}")
    if(EXISTS "${abs_dir}")
        list(APPEND VXDRAW_INCLUDE_DIRS "${abs_dir}")
    endif()
endforeach()
list(REMOVE_DUPLICATES VXDRAW_INCLUDE_DIRS)

if(VXDRAW_SOURCES)
    target_sources(VXDraw PRIVATE ${VXDRAW_SOURCES})
else()
    message(FATAL_ERROR "VXDraw: khong tim thay file .cpp/.h nao trong Source/ hoac src/.")
endif()

target_include_directories(VXDraw PRIVATE ${VXDRAW_INCLUDE_DIRS})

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