cmake_minimum_required(VERSION 3.22)
project(EmptyMountainSingingBowl VERSION 0.2.0 LANGUAGES C CXX)

set(JUCE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "JUCE source directory")
if(NOT EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "Place JUCE in JUCE/ or set -DJUCE_SOURCE_DIR=/path/to/JUCE")
endif()
add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
add_subdirectory(generator_plugins/EmptyMountain)
