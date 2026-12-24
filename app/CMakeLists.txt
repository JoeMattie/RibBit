# The JUCE app. JUCE is a pinned submodule in external/JUCE.

set(juce_source "${CMAKE_CURRENT_SOURCE_DIR}/../external/JUCE")
if(NOT EXISTS "${juce_source}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE is missing. Run: git submodule update --init --depth 1")
endif()

enable_language(C) # Some of the code inside JUCE is plain C.
add_subdirectory("${juce_source}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# JUCE compiled once, apart from our code. It changes only when the submodule or
# these settings do, so builds and the hosted cache can reuse it.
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
    INTERFACE
        $<TARGET_PROPERTY:iconsequence_juce,COMPILE_DEFINITIONS>)
target_include_directories(iconsequence_juce SYSTEM INTERFACE
    $<TARGET_PROPERTY:iconsequence_juce,INCLUDE_DIRECTORIES>)

# The licences that travel with the app, both beside it and inside it. The third-party notices are
# made from the JUCE that is checked out, and the build stops here if any of them cannot be found.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(notices_script "${CMAKE_CURRENT_SOURCE_DIR}/about/third_party_notices.py")
set(licence_folder "${CMAKE_CURRENT_BINARY_DIR}/licences")
FetchContent_GetProperties(yyjson SOURCE_DIR yyjson_source)
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${notices_script}"
        --juce "${juce_source}"
        --modules ${juce_modules}
        --left-out Oboe "ASIO SDK" # Oboe is for Android only, and ASIO is switched off above.
        --library "yyjson 0.13.0" MIT https://github.com/ibireme/yyjson "${yyjson_source}"
        --output "${licence_folder}/THIRD-PARTY-NOTICES.txt"
    COMMAND_ERROR_IS_FATAL ANY)
configure_file("${PROJECT_SOURCE_DIR}/LICENSE" "${licence_folder}/LICENSE.txt" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/NOTICE" "${licence_folder}/NOTICE.txt" COPYONLY)
set(licence_files
    "${licence_folder}/LICENSE.txt"
    "${licence_folder}/NOTICE.txt"
    "${licence_folder}/THIRD-PARTY-NOTICES.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${notices_script}" "${juce_source}/JUCE.spdx.json")
juce_add_binary_data(iconsequence_licences NAMESPACE LicenceData HEADER_NAME LicenceData.h SOURCES ${licence_files})

# The version and commit that About shows, and that scripts read with --build-info.
set(ICONSEQUENCE_BUILD_VERSION "" CACHE STRING "What a build for testers calls itself, such as 0.1.0-test.2")
set(build_version "${PROJECT_VERSION}")
if(ICONSEQUENCE_BUILD_VERSION)
    set(build_version "${ICONSEQUENCE_BUILD_VERSION}")
endif()
if(NOT build_version MATCHES "^[0-9A-Za-z.-]+$")
    message(FATAL_ERROR "ICONSEQUENCE_BUILD_VERSION may only hold letters, digits, dots and hyphens")
endif()
find_package(Git)
set(build_info_folder "${CMAKE_CURRENT_BINARY_DIR}/build-info")
set(build_info_command "${CMAKE_COMMAND}"
    -D "git=${GIT_EXECUTABLE}" -D "source=${PROJECT_SOURCE_DIR}" -D "version=${build_version}"
    -D "output=${build_info_folder}/BuildInfo.h" -P "${CMAKE_CURRENT_SOURCE_DIR}/about/write_build_info.cmake")
add_custom_target(iconsequence_build_info
    COMMAND ${build_info_command}
    BYPRODUCTS "${build_info_folder}/BuildInfo.h"
    COMMENT "Noting the commit"
    VERBATIM)

# The app module. JUCE finds its files from app.h, exactly as the Projucer would,
# so nothing here changes when an area gains a file.
juce_add_module("${CMAKE_CURRENT_SOURCE_DIR}")
get_target_property(app_module_sources app INTERFACE_JUCE_MODULE_SOURCES)

add_library(iconsequence_ui STATIC ${app_module_sources})
target_include_directories(iconsequence_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(iconsequence_ui PUBLIC
    iconsequence_juce
    iconsequence::core
    iconsequence::synth
    iconsequence::songfile
    iconsequence::export
    PRIVATE iconsequence_licences)
target_include_directories(iconsequence_ui PRIVATE "${build_info_folder}")
add_dependencies(iconsequence_ui iconsequence_build_info)
iconsequence_compiler_settings(iconsequence_ui)

if(APPLE)
    set(mac_settings ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/mac/icon.svg")
endif()
juce_add_gui_app(iConsequence
    PRODUCT_NAME "iConsequence"
    COMPANY_NAME "iConsequence"
    BUNDLE_ID "org.iconsequence.app"
    DOCUMENT_EXTENSIONS iconseq # A Mac opens these files with the app. The ending is in songfile/format/FileKind.h.
    VERSION "${PROJECT_VERSION}"
    ${mac_settings})
target_sources(iConsequence PRIVATE standalone/Main.cpp)
if(APPLE)
    # A Mac app is passed on as one file, so the licences go inside it too.
    target_sources(iConsequence PRIVATE ${licence_files})
    set_source_files_properties(${licence_files} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()
target_link_libraries(iConsequence PRIVATE iconsequence_ui)
iconsequence_compiler_settings(iConsequence)
target_compile_definitions(iConsequence PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:iConsequence,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:iConsequence,JUCE_VERSION>")

# What a person downloads: cmake --install <build folder> --component app --prefix <new folder>
install(TARGETS iConsequence
    BUNDLE DESTINATION . COMPONENT app
    RUNTIME DESTINATION . COMPONENT app)
install(FILES ${licence_files} DESTINATION . COMPONENT app)

# Tests for the screens. Each area adds app/tests/<area>/CMakeLists.txt and is found by itself.
if(ICONSEQUENCE_BUILD_TESTS)
    # iconsequence_app_test(grid SOURCES GridAreaTest.cpp ...)
    # Makes the program app_grid_tests, run by "ctest -L app". JUCE is ready before the tests start.
    function(iconsequence_app_test area)
        cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES")
        set(target app_${area}_tests)
        add_executable(${target} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/TestMain.cpp" ${arg_SOURCES})
        target_link_libraries(${target} PRIVATE iconsequence_ui doctest::doctest)
        iconsequence_compiler_settings(${target})
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES LABELS app TIMEOUT 60)
    endfunction()

    # Makes the folder that people download and checks that nothing is missing from it.
    add_test(NAME app_package COMMAND "${CMAKE_COMMAND}"
        -D "build=${CMAKE_BINARY_DIR}" -D "configuration=$<CONFIG>" -D "python=${Python3_EXECUTABLE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/PackageTest.cmake")
    set_tests_properties(app_package PROPERTIES LABELS app TIMEOUT 60)

    add_test(NAME app_check_app COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_app_test.py")
    set_tests_properties(app_check_app PROPERTIES LABELS app TIMEOUT 60)

    if(GIT_FOUND)
        add_test(NAME app_build_info COMMAND "${CMAKE_COMMAND}"
            -D "git=${GIT_EXECUTABLE}" -D "folder=${CMAKE_BINARY_DIR}/build-info-test"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/BuildInfoTest.cmake")
        set_tests_properties(app_build_info PROPERTIES LABELS app TIMEOUT 60)
    endif()

    file(GLOB area_test_lists CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*/CMakeLists.txt")
    foreach(area_test_list IN LISTS area_test_lists)
        cmake_path(GET area_test_list PARENT_PATH area_test_folder)
        add_subdirectory("${area_test_folder}")
    endforeach()
endif()
