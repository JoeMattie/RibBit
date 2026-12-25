include(ProductName)
include(Yyjson.cmake)

iconsequence_library(songfile
    FOLDERS format storage
    DEPENDS_ON iconsequence::core)
target_compile_definitions(iconsequence_songfile
    PUBLIC ICONSEQUENCE_PRODUCT_NAME="${ICONSEQUENCE_PRODUCT_NAME}"
    PRIVATE ICONSEQUENCE_VERSION="${PROJECT_VERSION}")

if(TARGET songfile_tests)
    target_compile_definitions(songfile_tests PRIVATE
        SONGFILE_FORMAT_TESTS="${CMAKE_CURRENT_SOURCE_DIR}/format/tests")

    # These kill real processes, which takes long. In a run of their own, no run comes near its time limit.
    add_test(NAME songfile_tests_crash COMMAND songfile_tests --no-skip "--test-case=crash:*")
    set_tests_properties(songfile_tests_crash PROPERTIES LABELS songfile
        FAIL_REGULAR_EXPRESSION "test cases: +0 ") # So that nobody loses them by giving them another name.
endif()
