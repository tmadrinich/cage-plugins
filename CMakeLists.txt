cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(TheCagePlugins VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# AU only exists on macOS; VST3 everywhere.
if(APPLE)
    set(CAGE_FORMATS AU VST3)
else()
    set(CAGE_FORMATS VST3)
endif()

option(CAGE_COPY_AFTER_BUILD "Install plugins into the user plugin folders after building" OFF)

# Code shared by every plugin (meters, analyser, look and feel).
add_library(cage_shared INTERFACE)
target_include_directories(cage_shared INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/shared)

# ---- Plugins -------------------------------------------------------------
add_subdirectory(plugins/Reference)

# ---- Tests (cmake -DCAGE_BUILD_TESTS=ON) ---------------------------------
option(CAGE_BUILD_TESTS "Build meter tests" OFF)
if(CAGE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
