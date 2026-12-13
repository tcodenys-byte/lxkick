# lxkick by byte - the LXR-02 kick voice and one sequencer lane as a VST3
# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.15)

project(lxkick VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_subdirectory(dpf)

set(LXKICK_ENGINE_SOURCES
  engine/kick_engine.c
  engine/lxr/1PoleLp.c
  engine/lxr/Decay.c
  engine/lxr/DrumVoice.c
  engine/lxr/Oscillator.c
  engine/lxr/ResonantFilter.c
  engine/lxr/SlopeEg2.c
  engine/lxr/distortion.c
  engine/lxr/lfo.c
  engine/lxr/snapEg.c
  engine/lxr/transientGenerator.c
  engine/lxr/transientTables.c
  engine/lxr/wavetable.c)

# a standalone build (no audio needed) is only used to look at the UI
option(LXKICK_STANDALONE "Also build a standalone app (development only)" OFF)
set(LXKICK_TARGETS vst3)
if(LXKICK_STANDALONE)
  list(APPEND LXKICK_TARGETS jack)
endif()

dpf_add_plugin(lxkick
  TARGETS ${LXKICK_TARGETS}
  USE_FILE_BROWSER
  FILES_COMMON
    engine/kick_params.c
    engine/kick_presets.c
    engine/kick_seq.c
  FILES_DSP
    plugin/LxKickPlugin.cpp
    ${LXKICK_ENGINE_SOURCES}
  FILES_UI
    plugin/LxKickUI.cpp)

target_include_directories(lxkick PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/plugin"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/lxr")

if(MINGW)
  # one self-contained .vst3: no libgcc/libstdc++/winpthread DLLs next to it
  target_link_options(lxkick-vst3 PRIVATE -static -static-libgcc -static-libstdc++ -s)
endif()

# offline engine test (not part of the plugin)
option(LXKICK_BUILD_TESTS "Build the offline render test" OFF)
if(LXKICK_BUILD_TESTS)
  add_executable(lxkick_render_test
    tests/render_test.c
    engine/kick_params.c
    engine/kick_presets.c
    engine/kick_seq.c
    ${LXKICK_ENGINE_SOURCES})
  target_include_directories(lxkick_render_test PRIVATE engine engine/lxr)
  if(NOT MSVC)
    target_link_libraries(lxkick_render_test PRIVATE m)
  endif()
endif()
