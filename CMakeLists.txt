cmake_minimum_required(VERSION 3.16)

project(forgotten-lib VERSION 1.177 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Detect whether this repo is the top-level project or consumed via add_subdirectory.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(FORGOTTEN_LIB_IS_TOP_LEVEL ON)
else()
    set(FORGOTTEN_LIB_IS_TOP_LEVEL OFF)
endif()

option(FORGOTTEN_LIB_BUILD_TOOLS "Build forgotten-lib companion tools" ${FORGOTTEN_LIB_IS_TOP_LEVEL})
option(FORGOTTEN_LIB_BUILD_TESTS "Build forgotten-lib tests" ${FORGOTTEN_LIB_IS_TOP_LEVEL})
option(FORGOTTEN_LIB_ENABLE_GTEST "Build modern GoogleTest suite when GTest is available" ON)
option(FORGOTTEN_LIB_FETCH_GTEST "Allow downloading GoogleTest via FetchContent when not found" OFF)

# Keep output dirs local to this project only when built standalone.
if(FORGOTTEN_LIB_IS_TOP_LEVEL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/lib")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/lib")
endif()

# Optional zlib; linked on the INTERFACE target so consumers opt in cleanly.
find_package(ZLIB QUIET)

add_subdirectory(fakengine)

if(FORGOTTEN_LIB_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(FORGOTTEN_LIB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
