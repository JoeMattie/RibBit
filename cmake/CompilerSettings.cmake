# C++20 with warnings as errors, for our own targets only.
function(iconsequence_compiler_settings target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        # C4458 objects to a parameter that shares its name with a member function. C4459 objects to a name in a
        # template that shares its name with something global where the template is used. -Wshadow on the Mac finds
        # the real cases.
        # /bigobj: a file such as app_files.cpp holds a whole area of the app, more than an object file has room for without it.
        target_compile_options(${target} PRIVATE /W4 /WX /wd4458 /wd4459 /permissive- /utf-8 /bigobj)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -Werror)
    endif()
    # A thread on Windows has 1 MB of stack and one on a Mac has 8, so a test with too many large objects at once would
    # crash only there. If this warns, split the test function or put its rigs on the heap. The number is an upper
    # limit: without optimisation, as in the tests in a Debug build, it counts every object that the function ever makes, and
    # Windows often needs less. A sanitizer needs more stack, so its builds have no limit.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC AND NOT ICONSEQUENCE_SANITIZER)
        target_compile_options(${target} PRIVATE -Wframe-larger-than=900000)
    endif()
    if(ICONSEQUENCE_SANITIZER)
        target_compile_options(${target} PUBLIC
            -fsanitize=${ICONSEQUENCE_SANITIZER} -fno-sanitize-recover=all -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=${ICONSEQUENCE_SANITIZER})
    endif()
endfunction()

# A test executable can compile production files too. Only sources inside a tests folder get the exception.
function(iconsequence_test_settings target)
    iconsequence_compiler_settings(${target})
    if(MSVC)
        set(nonfatal /WX-)
    else()
        set(nonfatal -Wno-error)
    endif()
    get_target_property(sources ${target} SOURCES)
    foreach(source IN LISTS sources)
        cmake_path(ABSOLUTE_PATH source NORMALIZE OUTPUT_VARIABLE path)
        cmake_path(RELATIVE_PATH path BASE_DIRECTORY "${PROJECT_SOURCE_DIR}")
        if(path MATCHES "(^|/)tests/" AND NOT path MATCHES "^[.][.]/")
            # Several programs in the same directory share the test runner and fixtures.
            get_source_file_property(options "${source}" COMPILE_OPTIONS)
            if(NOT nonfatal IN_LIST options)
                set_property(SOURCE "${source}" APPEND PROPERTY COMPILE_OPTIONS ${nonfatal})
            endif()
        endif()
    endforeach()
endfunction()
