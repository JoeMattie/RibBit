# Builds a target from folders that each keep their own file list.
#
# Each folder holds a sources.cmake that sets:
#   sources    its .cpp files, relative to the folder
#   tests      its own small tests, relative to the folder (optional)
#   libraries  system libraries it needs (optional)
#
# Two people working in different folders never edit the same CMake file.

function(iconsequence_read_folder folder)
    set(sources "")
    set(tests "")
    set(libraries "")
    include("${CMAKE_CURRENT_SOURCE_DIR}/${folder}/sources.cmake")
    list(TRANSFORM sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/")
    list(TRANSFORM tests PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/")
    set(folder_sources "${sources}" PARENT_SCOPE)
    set(folder_tests "${tests}" PARENT_SCOPE)
    set(folder_libraries "${libraries}" PARENT_SCOPE)
endfunction()

# iconsequence_library(core FOLDERS model edit DEPENDS_ON ...)
# Makes the library iconsequence::core and the test program core_tests.
function(iconsequence_library name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "FOLDERS;DEPENDS_ON")
    set(target iconsequence_${name})
    add_library(${target} STATIC)
    add_library(iconsequence::${name} ALIAS ${target})
    target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}")
    target_link_libraries(${target} PUBLIC ${arg_DEPENDS_ON})
    iconsequence_compiler_settings(${target})

    set(all_tests "")
    foreach(folder IN LISTS arg_FOLDERS)
        iconsequence_read_folder(${folder})
        target_sources(${target} PRIVATE ${folder_sources})
        target_link_libraries(${target} PRIVATE ${folder_libraries})
        list(APPEND all_tests ${folder_tests})
    endforeach()

    if(ICONSEQUENCE_BUILD_TESTS AND all_tests)
        iconsequence_test_program(${name} SOURCES ${all_tests} DEPENDS_ON iconsequence::${name})
    endif()
endfunction()

# iconsequence_test_program(core SOURCES ... DEPENDS_ON ...)
# Makes the program core_tests, run by "ctest -L core".
function(iconsequence_test_program name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;DEPENDS_ON")
    set(target ${name}_tests)
    set(support "${PROJECT_SOURCE_DIR}/tests/support")
    add_executable(${target} "${support}/TestMain.cpp" "${support}/AllocationCount.cpp" ${arg_SOURCES})
    target_link_libraries(${target} PRIVATE ${arg_DEPENDS_ON} doctest::doctest)
    iconsequence_compiler_settings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS "${name}")
endfunction()

# iconsequence_test_folder(endtoend DEPENDS_ON ...)
# Makes a test program from a folder whose sources.cmake lists its files under "tests".
function(iconsequence_test_folder name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "DEPENDS_ON")
    iconsequence_read_folder(${name})
    iconsequence_test_program(${name} SOURCES ${folder_tests} DEPENDS_ON ${arg_DEPENDS_ON})
endfunction()
