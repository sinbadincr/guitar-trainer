cmake_minimum_required(VERSION 3.28)
project(guitar_trainer_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(GT_BUILD_TESTS "Build host tests and the gt_eval tool" OFF)
option(GT_ENABLE_RECORDING "Compile the debug-only raw audio recorder" OFF)

# Warnings are errors for project code only, never for vendored code.
function(gt_enable_warnings target)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
endfunction()

# Header-only primitives shared by the DSP and the engine.
add_library(gt_common INTERFACE)
target_include_directories(gt_common INTERFACE common/include)
target_compile_features(gt_common INTERFACE cxx_std_20)

# Pure DSP: no Android dependencies, builds and tests on the host.
add_library(pffft STATIC third_party/pffft/pffft.c)
target_include_directories(pffft PUBLIC third_party/pffft)
set_target_properties(pffft PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(UNIX)
  target_link_libraries(pffft PUBLIC m)
endif()

add_library(gt_dsp STATIC
  dsp/src/mpm_pitch.cpp
  dsp/src/note_mapper.cpp
  dsp/src/open_strings.cpp
  dsp/src/spectral_frame.cpp
  dsp/src/stabilizer.cpp
  dsp/src/string_detector.cpp
  dsp/src/tuner_pipeline.cpp
  dsp/src/version.cpp
)
target_include_directories(gt_dsp PUBLIC dsp/include)
target_link_libraries(gt_dsp PUBLIC gt_common PRIVATE pffft)
set_target_properties(gt_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
gt_enable_warnings(gt_dsp)

# Audio engine and JNI bridge: Android only.
if(ANDROID)
  find_package(oboe REQUIRED CONFIG)
  add_library(gt_engine OBJECT
    engine/analysis_worker.cpp
    engine/audio_engine.cpp
    engine/audio_input.cpp
    engine/jni_bridge.cpp
  )
  set_target_properties(gt_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_include_directories(gt_engine PUBLIC engine)
  target_link_libraries(gt_engine PUBLIC gt_dsp oboe::oboe log)
  target_compile_definitions(gt_engine PUBLIC
    $<$<BOOL:${GT_ENABLE_RECORDING}>:GT_ENABLE_RECORDING=1>)
  if(GT_ENABLE_RECORDING)
    target_sources(gt_engine PRIVATE engine/recorder.cpp)
  endif()
  gt_enable_warnings(gt_engine)
endif()

if(GT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
