# The JUCE app.

include(juce.cmake)
include(ProductName)

# The licences that travel with the app, both beside it and inside it. The third-party notices are
# made from the JUCE that is checked out, and the build stops here if any of them cannot be found.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(notices_script "${CMAKE_CURRENT_SOURCE_DIR}/about/third_party_notices.py")
set(licence_folder "${CMAKE_CURRENT_BINARY_DIR}/licences")
FetchContent_GetProperties(yyjson SOURCE_DIR yyjson_source)
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${notices_script}"
        --app "${ICONSEQUENCE_PRODUCT_NAME}"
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
juce_add_binary_data(iconsequence_logo NAMESPACE LogoData HEADER_NAME LogoData.h SOURCES
    logo/ribbit-frog.svg logo/ribbit-logo-slots-on-dark.svg logo/ribbit-logo-slots-on-light.svg)
juce_add_binary_data(iconsequence_glass NAMESPACE GlassData HEADER_NAME GlassData.h SOURCES
    patterns/glass/bend.png patterns/glass/form.png patterns/glass/hill.png patterns/glass/light.png)
file(GLOB pedal_files CONFIGURE_DEPENDS mixer/pedals/*.jpg mixer/pedals/*.png mixer/pedals/*.svg)
juce_add_binary_data(iconsequence_pedals NAMESPACE PedalData HEADER_NAME PedalData.h SOURCES ${pedal_files})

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
    PRIVATE iconsequence_licences iconsequence_logo iconsequence_glass iconsequence_pedals)
target_include_directories(iconsequence_ui PRIVATE "${build_info_folder}")
add_dependencies(iconsequence_ui iconsequence_build_info)
iconsequence_compiler_settings(iconsequence_ui)

# Nearly every file of the app and its tests reads app.h, and that takes about 40 percent of the time to compile a test. In a
# Debug build on a Mac, the compiler reads it once beforehand and keeps the result. An include that a file forgets does not
# show there, so the checks at night and before a merge compile without it. To do the same in a build of your own:
#   cmake --preset app -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON
set(prepares_app_h OFF)
if(APPLE AND CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT ICONSEQUENCE_SANITIZER)
    set(prepares_app_h ON)
    target_precompile_headers(iconsequence_ui PRIVATE app.h)
    # It fits only files with the same language and options. app_patterns.cpp has an option of its own, see below.
    set(without_prepared_header ${app_module_sources})
    list(FILTER without_prepared_header INCLUDE REGEX "([.]mm|/app_patterns[.]cpp)$")
    set_source_files_properties(${without_prepared_header} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

if(NOT MSVC)
    # The tests work out tens of thousands of pattern chips. Without -O2 each takes up to 16 ms in a Debug build, and
    # app_songs_tests runs into its time limit.
    set_source_files_properties(app_patterns.cpp PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()
if(WIN32)
    target_link_libraries(iconsequence_ui PRIVATE wtsapi32) # Tells whose Windows session this is.
elseif(APPLE)
    target_link_libraries(iconsequence_ui PRIVATE "-framework Carbon") # Tells which keyboard is in use.
endif()

if(APPLE)
    # What JUCE adds to the Info.plist of the app. With JUCE's own DOCUMENT_EXTENSIONS, the app would become the main
    # one for every file with these endings, and other programs use them too.
    set(file_kinds "${PROJECT_SOURCE_DIR}/songfile/format/FileKind.h")
    foreach(kind song sound)
        file(STRINGS "${file_kinds}" ending REGEX "FileKind ${kind}File{\"[.][a-z]+\"")
        string(REGEX REPLACE ".*{\"[.]([a-z]+)\".*" "\\1" ending "${ending}")
        if(NOT ending MATCHES "^[a-z]+$")
            message(FATAL_ERROR "Could not find the ending of a ${kind} file in ${file_kinds}")
        endif()
        set(${kind}_ending ${ending})
    endforeach()
    file(READ standalone/Info.plist.in own_plist)
    string(CONFIGURE "${own_plist}" own_plist @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS standalone/Info.plist.in "${file_kinds}")
    set(mac_settings PLIST_TO_MERGE "${own_plist}")
endif()
# JUCE makes icon files by scaling one or two pictures, which blurs the small sizes. So JUCE gets no picture, and the
# app brings its own files. logo/make_icons.py draws them.
juce_add_gui_app(iConsequence
    PRODUCT_NAME "${ICONSEQUENCE_PRODUCT_NAME}"
    COMPANY_NAME "${ICONSEQUENCE_PRODUCT_NAME}"
    BUNDLE_ID "org.iconsequence.app"
    VERSION "${PROJECT_VERSION}"
    ${mac_settings})
target_sources(iConsequence PRIVATE standalone/Main.cpp)
if(APPLE)
    # A Mac app is passed on as one file, so the licences go inside it too.
    set(mac_resources ${licence_files} logo/AppIcon.icns)
    target_sources(iConsequence PRIVATE ${mac_resources})
    set_source_files_properties(${mac_resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
elseif(WIN32)
    # On its own, because Microsoft's resource compiler does not know the settings for C++.
    add_library(iconsequence_icon OBJECT logo/icon.rc)
    set_source_files_properties(logo/icon.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/logo/RibBit.ico")
    target_link_libraries(iConsequence PRIVATE iconsequence_icon)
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
    # Seconds for one run. The limit is there to stop a test that hangs, not to find slow ones. A run that comes near 60
    # should be split, with SLOW below.
    set(test_time_limit 120)

    # All test programs share one prepared header. CMake needs a target that makes it, with a file to compile.
    if(prepares_app_h)
        file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/HeaderForTests.cpp" CONTENT "// Empty, for the prepared header.\n")
        add_library(iconsequence_header_for_tests OBJECT "${CMAKE_CURRENT_BINARY_DIR}/HeaderForTests.cpp")
        target_link_libraries(iconsequence_header_for_tests PRIVATE iconsequence_ui doctest::doctest)
        iconsequence_compiler_settings(iconsequence_header_for_tests)
        target_precompile_headers(iconsequence_header_for_tests PRIVATE <doctest/doctest.h> app.h)
    endif()

    # iconsequence_app_test(grid SOURCES GridAreaTest.cpp ... SLOW RedrawTest.cpp ...)
    # Makes the program app_grid_tests, run by "ctest -L app". JUCE is ready before the tests start.
    # Each file under SLOW gets a run of its own, such as app_grid_tests_RedrawTest, so that no run takes
    # long on a busy computer. The run app_grid_tests has all the others.
    # A file under ALONE measures time. It gets a run of its own too, and on Windows ctest starts nothing beside it.
    function(iconsequence_app_test area)
        cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;SLOW;ALONE")
        set(target app_${area}_tests)
        set(own_runs ${arg_SLOW} ${arg_ALONE})
        add_executable(${target} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/TestMain.cpp"
            "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/TimeGoesBy.cpp" ${arg_SOURCES} ${own_runs})
        target_link_libraries(${target} PRIVATE iconsequence_ui doctest::doctest)
        iconsequence_compiler_settings(${target})
        if(prepares_app_h)
            target_precompile_headers(${target} REUSE_FROM iconsequence_header_for_tests)
            # TestMain.cpp makes doctest itself, which needs doctest.h in another way.
            set(without_prepared_header ${arg_SOURCES} ${own_runs})
            list(FILTER without_prepared_header INCLUDE REGEX "[.]mm$")
            set_source_files_properties("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/TestMain.cpp" ${without_prepared_header}
                PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
        endif()

        set(all_others "")
        if(own_runs)
            # With the folder, and ? for the separator of either system. Else FocusTest.cpp means KeptFocusTest.cpp too.
            list(TRANSFORM own_runs PREPEND "*${area}?" OUTPUT_VARIABLE own_files)
            list(JOIN own_files "," own_files)
            set(all_others "--source-file-exclude=${own_files}")
        endif()
        add_test(NAME ${target} COMMAND ${target} ${all_others})
        set(runs ${target})
        foreach(file IN LISTS own_runs)
            cmake_path(GET file STEM name)
            add_test(NAME ${target}_${name} COMMAND ${target} "--source-file=*${area}?${file}")
            list(APPEND runs ${target}_${name})
        endforeach()
        set_tests_properties(${runs} PROPERTIES LABELS app TIMEOUT ${test_time_limit})
        if(WIN32 AND arg_ALONE)
            list(TRANSFORM arg_ALONE REPLACE "^(.*)\\.cpp$" "${target}_\\1" OUTPUT_VARIABLE runs_alone)
            set_tests_properties(${runs_alone} PROPERTIES RUN_SERIAL ON)
        endif()
    endfunction()

    # Makes the folder that people download and checks that nothing is missing from it.
    add_test(NAME app_package COMMAND "${CMAKE_COMMAND}"
        -D "build=${CMAKE_BINARY_DIR}" -D "configuration=$<CONFIG>" -D "python=${Python3_EXECUTABLE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/PackageTest.cmake")
    set_tests_properties(app_package PROPERTIES LABELS app TIMEOUT ${test_time_limit})

    foreach(check IN ITEMS check_app check_package check_zip sign_app)
        add_test(NAME app_${check} COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/${check}_test.py")
        set_tests_properties(app_${check} PROPERTIES LABELS app TIMEOUT ${test_time_limit})
    endforeach()

    if(GIT_FOUND)
        add_test(NAME app_build_info COMMAND "${CMAKE_COMMAND}"
            -D "git=${GIT_EXECUTABLE}" -D "folder=${CMAKE_BINARY_DIR}/build-info-test"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/BuildInfoTest.cmake")
        set_tests_properties(app_build_info PROPERTIES LABELS app TIMEOUT ${test_time_limit})
    endif()

    file(GLOB area_test_lists CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*/CMakeLists.txt")
    foreach(area_test_list IN LISTS area_test_lists)
        cmake_path(GET area_test_list PARENT_PATH area_test_folder)
        add_subdirectory("${area_test_folder}")
    endforeach()
endif()
