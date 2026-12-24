# Checks on the shape of the code, not on what it does.

add_test(NAME layers COMMAND ${CMAKE_COMMAND} "-DROOT=${PROJECT_SOURCE_DIR}" -P "${PROJECT_SOURCE_DIR}/cmake/CheckLayers.cmake")
set_tests_properties(layers PROPERTIES LABELS layers)

# The app compiles our headers with stricter warnings than our own files use. This finds a problem
# here instead of there.
set(all_headers "")
foreach(library core synth songfile export)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/${library}/*.h")
    list(FILTER headers EXCLUDE REGEX "/tests/")
    foreach(header IN LISTS headers)
        string(APPEND all_headers "#include \"${header}\"\n")
    endforeach()
endforeach()
file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/AllHeaders.cpp" CONTENT "${all_headers}" @ONLY)

add_library(iconsequence_header_check OBJECT "${PROJECT_BINARY_DIR}/AllHeaders.cpp")
target_link_libraries(iconsequence_header_check PRIVATE iconsequence::songfile iconsequence::export)
iconsequence_compiler_settings(iconsequence_header_check)
if(NOT MSVC)
    target_compile_options(iconsequence_header_check PRIVATE
        -Wsign-conversion -Wold-style-cast -Woverloaded-virtual -Wnon-virtual-dtor)
endif()
