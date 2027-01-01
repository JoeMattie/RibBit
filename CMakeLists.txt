cmake_minimum_required(VERSION 3.25)

set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "Oldest macOS the build runs on")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS cmake/VERSION)
file(STRINGS cmake/VERSION project_version LIMIT_COUNT 1)
project(iConsequence VERSION "${project_version}" LANGUAGES CXX)

# Links the Windows runtime into the program, so nobody has to install it. Every library must match.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(ICONSEQUENCE_BUILD_TESTS "Build the tests" ON)
set(ICONSEQUENCE_SANITIZER "" CACHE STRING "Run-time checks to build in, such as address,undefined or thread")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerSettings)
include(Libraries)

if(ICONSEQUENCE_BUILD_TESTS)
    enable_testing()
    include(Doctest)
endif()

add_subdirectory(core)
add_subdirectory(synth)
add_subdirectory(songfile)
add_subdirectory(export)

if(ICONSEQUENCE_BUILD_TESTS)
    add_subdirectory(tests)
    include(StructureChecks)
endif()

option(ICONSEQUENCE_BUILD_APP "Build the JUCE app" ON)
if(ICONSEQUENCE_BUILD_APP AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app/CMakeLists.txt")
    add_subdirectory(app)
endif()
