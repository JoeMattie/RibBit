# JUCE and how it is compiled. It is a pinned submodule in external/JUCE.
#
# Hosted builds store the compiled JUCE under a name made from this file, CMakeLists.txt and CMakePresets.json.
# So a setting that changes how JUCE is compiled belongs in one of these three.
# .github/actions/windows-build-folder makes that name.

set(juce_source "${CMAKE_CURRENT_SOURCE_DIR}/../external/JUCE")
if(NOT EXISTS "${juce_source}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE is missing. Run: git submodule update --init --depth 1")
endif()

enable_language(C) # Some of the code inside JUCE is plain C.
add_subdirectory("${juce_source}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# JUCE compiled once, apart from our code, so that builds can reuse it.
set(juce_modules
    juce_audio_basics
    juce_audio_devices
    juce_audio_formats
    juce_core
    juce_data_structures
    juce_events
    juce_graphics
    juce_gui_basics)
add_library(iconsequence_juce STATIC)
list(TRANSFORM juce_modules PREPEND juce:: OUTPUT_VARIABLE juce_module_targets)
target_link_libraries(iconsequence_juce PRIVATE ${juce_module_targets})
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
        # A Mac draws one rectangle around everything that has changed, and copies the rest of the page for each picture.
        # With this, JUCE keeps the page itself and draws each changed place alone.
        $<$<PLATFORM_ID:Darwin>:JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1>
    INTERFACE
        $<TARGET_PROPERTY:iconsequence_juce,COMPILE_DEFINITIONS>)
target_include_directories(iconsequence_juce SYSTEM INTERFACE
    $<TARGET_PROPERTY:iconsequence_juce,INCLUDE_DIRECTORIES>)
