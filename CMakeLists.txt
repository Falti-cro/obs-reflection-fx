cmake_minimum_required(VERSION 3.20)
project(obs-reflection-filter LANGUAGES CXX)

set(PLUGIN_BUILD_VERSION "0.0.1-dev" CACHE STRING "Unique plugin build version")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT DEFINED OBS_SDK_ROOT)
  message(FATAL_ERROR "OBS_SDK_ROOT must point to the OBS Studio 28.1.2 source checkout.")
endif()

set(OBS_SOURCE_INCLUDE_DIR "${OBS_SDK_ROOT}/libobs")
set(OBS_GENERATED_INCLUDE_DIR "${OBS_SDK_ROOT}/build64/config")

if(NOT EXISTS "${OBS_SOURCE_INCLUDE_DIR}/obs-module.h")
  message(FATAL_ERROR "OBS headers not found at ${OBS_SOURCE_INCLUDE_DIR}")
endif()
if(NOT EXISTS "${OBS_GENERATED_INCLUDE_DIR}/obsconfig.h")
  message(FATAL_ERROR "Generated OBS headers not found at ${OBS_GENERATED_INCLUDE_DIR}")
endif()

find_library(OBS_LIBOBS_LIBRARY NAMES obs libobs
  HINTS
    "${OBS_SDK_ROOT}/build64/install/bin/64bit"
    "${OBS_SDK_ROOT}/build64/libobs/Release")
if(NOT OBS_LIBOBS_LIBRARY)
  message(FATAL_ERROR "Could not locate OBS 28 obs.lib under ${OBS_SDK_ROOT}/build64")
endif()

add_library(obs-reflection-filter MODULE
  src/plugin-main.cpp
  src/reflection-filter.cpp)

target_include_directories(obs-reflection-filter PRIVATE
  "${OBS_SOURCE_INCLUDE_DIR}"
  "${OBS_GENERATED_INCLUDE_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(obs-reflection-filter PRIVATE "${OBS_LIBOBS_LIBRARY}")

target_compile_definitions(obs-reflection-filter PRIVATE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  PLUGIN_BUILD_VERSION="${PLUGIN_BUILD_VERSION}")

set_target_properties(obs-reflection-filter PROPERTIES
  PREFIX ""
  OUTPUT_NAME "obs-reflection-filter"
  SUFFIX ".dll")

install(TARGETS obs-reflection-filter
  RUNTIME DESTINATION "obs-plugins/64bit"
  LIBRARY DESTINATION "obs-plugins/64bit")

install(DIRECTORY data/
  DESTINATION "data/obs-plugins/obs-reflection-filter")
