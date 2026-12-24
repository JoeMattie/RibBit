# The JUCE app. JUCE is a pinned submodule in external/JUCE.

cmake_minimum_required(VERSION 3.24)

# Lets the app build on its own until the root project arrives.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the app runs on")
    project(iConsequence VERSION 0.1.0 LANGUAGES C CXX)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(juce_source "${CMAKE_CURRENT_SOURCE_DIR}/../external/JUCE")
if(NOT EXISTS "${juce_source}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE is missing. Run: git submodule update --init --depth 1")
endif()

enable_language(C) # Some of the code inside JUCE is plain C.
add_subdirectory("${juce_source}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# JUCE compiled once, apart from our code. It changes only when the submodule or
# these settings do, so builds and the hosted cache can reuse it.
add_library(iconsequence_juce STATIC)
target_link_libraries(iconsequence_juce PRIVATE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics)
target_compile_features(iconsequence_juce PUBLIC cxx_std_20)
target_compile_definitions(iconsequence_juce
    PUBLIC
        # ASIO's bundled files are GPLv3 or Steinberg's own licence, so it stays off.
        JUCE_ASIO=0
        JUCE_DIRECTSOUND=0
        JUCE_WASAPI=1
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
    INTERFACE
        $<TARGET_PROPERTY:iconsequence_juce,COMPILE_DEFINITIONS>)
target_include_directories(iconsequence_juce SYSTEM INTERFACE
    $<TARGET_PROPERTY:iconsequence_juce,INCLUDE_DIRECTORIES>)

# The app module. JUCE finds its files from app.h, exactly as the Projucer would,
# so nothing here changes when an area gains a file.
juce_add_module("${CMAKE_CURRENT_SOURCE_DIR}")
get_target_property(app_module_sources app INTERFACE_JUCE_MODULE_SOURCES)

add_library(iconsequence_ui STATIC ${app_module_sources})
target_include_directories(iconsequence_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(iconsequence_ui PUBLIC iconsequence_juce)

add_library(iconsequence_app_warnings INTERFACE)
if(MSVC)
    target_compile_options(iconsequence_app_warnings INTERFACE /W4 /WX /permissive- /utf-8)
else()
    target_compile_options(iconsequence_app_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wold-style-cast -Woverloaded-virtual -Wnon-virtual-dtor -Werror)
endif()
target_link_libraries(iconsequence_ui PRIVATE iconsequence_app_warnings)

juce_add_gui_app(iConsequence
    PRODUCT_NAME "iConsequence"
    COMPANY_NAME "iConsequence"
    BUNDLE_ID "org.iconsequence.app"
    VERSION "${PROJECT_VERSION}")
target_sources(iConsequence PRIVATE standalone/Main.cpp)
target_link_libraries(iConsequence PRIVATE iconsequence_ui iconsequence_app_warnings)
target_compile_definitions(iConsequence PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:iConsequence,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:iConsequence,JUCE_VERSION>")

# Tests for the screens. Each area adds app/tests/<area>/CMakeLists.txt and is found by itself.
if(ICONSEQUENCE_BUILD_TESTS AND TARGET doctest::doctest)
    # iconsequence_app_test(grid SOURCES GridAreaTest.cpp ...)
    # Makes the program app_grid_tests, run by "ctest -L app". JUCE is ready before the tests start.
    function(iconsequence_app_test area)
        cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES")
        set(target app_${area}_tests)
        add_executable(${target} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/TestMain.cpp" ${arg_SOURCES})
        target_link_libraries(${target} PRIVATE iconsequence_ui iconsequence_app_warnings doctest::doctest)
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES LABELS app TIMEOUT 60)
    endfunction()

    file(GLOB area_test_lists CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*/CMakeLists.txt")
    foreach(area_test_list IN LISTS area_test_lists)
        cmake_path(GET area_test_list PARENT_PATH area_test_folder)
        add_subdirectory("${area_test_folder}")
    endforeach()
endif()
