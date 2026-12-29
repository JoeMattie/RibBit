# Checks written by people who did not write the code. Every folder here with a sources.cmake becomes
# a test program of the same name. To start one, copy the endtoend folder. Nothing here needs editing.
file(GLOB folders CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/*/sources.cmake")
foreach(folder IN LISTS folders)
    get_filename_component(name "${folder}" DIRECTORY)
    iconsequence_test_folder(${name} DEPENDS_ON iconsequence::songfile iconsequence::export)
    set_tests_properties(${name}_tests PROPERTIES TIMEOUT 600) # A search that never ends must fail, not hang.
endforeach()

# More than the others have: a slow machine at GitHub needed 497 seconds.
set_tests_properties(clicks_tests PROPERTIES TIMEOUT 1200)
