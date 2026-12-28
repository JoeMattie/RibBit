include(ProductName)
include(Yyjson.cmake)

iconsequence_library(songfile
    FOLDERS format storage
    DEPENDS_ON iconsequence::core
    SLOW_TESTS RealFilesTest.cpp SpareCopiesTest.cpp)
target_compile_definitions(iconsequence_songfile
    PUBLIC ICONSEQUENCE_PRODUCT_NAME="${ICONSEQUENCE_PRODUCT_NAME}"
    PRIVATE ICONSEQUENCE_VERSION="${PROJECT_VERSION}")

if(TARGET songfile_tests)
    # Only for the file that reads the examples. See app/tests/files/CMakeLists.txt.
    set_source_files_properties(format/tests/TestSongs.cpp
        PROPERTIES COMPILE_DEFINITIONS SONGFILE_FORMAT_TESTS="${CMAKE_CURRENT_SOURCE_DIR}/format/tests")

    # These kill real processes, which takes long. In a run of their own, no run comes near its time limit.
    add_test(NAME songfile_tests_crash COMMAND songfile_tests --no-skip "--test-case=crash:*")
    set_tests_properties(songfile_tests_crash PROPERTIES LABELS songfile
        FAIL_REGULAR_EXPRESSION "test cases: +0 ") # So that nobody loses them by giving them another name.

    # The slow ones have the mark "slow" and ten runs of their own beside the others. Each is in exactly one of them.
    set(slow "--no-skip" "--test-suite=slow")
    set(random "spare copies: random work*")
    set(more "spare copies: more random work*")
    add_test(NAME songfile_tests_slow_copies COMMAND songfile_tests ${slow} "--test-case=${random}")
    add_test(NAME songfile_tests_slow_more_copies COMMAND songfile_tests ${slow} "--test-case=${more}")
    add_test(NAME songfile_tests_slow_failing_copies
        COMMAND songfile_tests ${slow} "--test-case=spare copies:*" "--test-case-exclude=${random},${more}")
    add_test(NAME songfile_tests_slow_bringing COMMAND songfile_tests ${slow} "--test-case=bringing over:*")
    add_test(NAME songfile_tests_slow_start COMMAND songfile_tests ${slow} "--test-case=at the start:*"
        "--test-case-exclude=at the start: whatever *,at the start: more *,at the start: trouble *")
    add_test(NAME songfile_tests_slow_trouble
        COMMAND songfile_tests ${slow} "--test-case=at the start: trouble while *")
    add_test(NAME songfile_tests_slow_more_trouble
        COMMAND songfile_tests ${slow} "--test-case=at the start: trouble after *")
    add_test(NAME songfile_tests_slow_people COMMAND songfile_tests ${slow} "--test-case=at the start: whatever *")
    add_test(NAME songfile_tests_slow_more_people COMMAND songfile_tests ${slow} "--test-case=at the start: more *")
    add_test(NAME songfile_tests_slow_songs
        COMMAND songfile_tests ${slow} "--test-case-exclude=spare copies:*,bringing over:*,at the start:*")
    set_tests_properties(songfile_tests_slow_copies songfile_tests_slow_more_copies songfile_tests_slow_failing_copies
        songfile_tests_slow_bringing songfile_tests_slow_start songfile_tests_slow_people
        songfile_tests_slow_more_people songfile_tests_slow_trouble songfile_tests_slow_more_trouble
        songfile_tests_slow_songs
        PROPERTIES LABELS songfile FAIL_REGULAR_EXPRESSION "test cases: +0 ")
endif()
