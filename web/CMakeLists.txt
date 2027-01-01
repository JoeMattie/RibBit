cmake_minimum_required(VERSION 3.25)
project(RibBitBrowser LANGUAGES CXX)
get_filename_component(PROJECT_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(ICONSEQUENCE_BUILD_TESTS OFF)
include("${PROJECT_SOURCE_DIR}/cmake/CompilerSettings.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/Libraries.cmake")
iconsequence_library(core FOLDERS ../core/support ../core/model ../core/playback)
add_subdirectory("${PROJECT_SOURCE_DIR}/synth" synth)

add_executable(engine bridge.cpp)
iconsequence_compiler_settings(engine)
target_link_libraries(engine PRIVATE iconsequence::synth)
# WASI lacks the throwing ABI. Import only these failures so the worker can report them.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/imports" "__cxa_allocate_exception\n__cxa_free_exception\n__cxa_throw\n")
target_link_options(engine PRIVATE -mexec-model=reactor -Wl,-z,stack-size=1048576
    "-Wl,--allow-undefined-file=${CMAKE_CURRENT_BINARY_DIR}/imports")
set_target_properties(engine PROPERTIES SUFFIX .wasm)
target_compile_options(iconsequence_synth PUBLIC -Wno-error=missing-designated-field-initializers)
