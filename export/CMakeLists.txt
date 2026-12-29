iconsequence_library(export
    FOLDERS render wav mp3 midi
    DEPENDS_ON iconsequence::core iconsequence::synth)

# These need the MP3 encoder of Windows. On a computer without it they must count as skipped, not as passed.
if(WIN32 AND ICONSEQUENCE_BUILD_TESTS)
    add_test(NAME windows_mp3 COMMAND export_tests --no-skip --test-suite=windows-mp3)
    # Without a match for the suite, the program runs nothing and is content.
    set_tests_properties(windows_mp3 PROPERTIES LABELS export SKIP_REGULAR_EXPRESSION "This Windows has no MP3 encoder"
        FAIL_REGULAR_EXPRESSION "test cases: +0 ")
    # More than the 120 seconds that GitHub gives a test: a slow machine there needed 107.
    set_tests_properties(export_tests PROPERTIES TIMEOUT 300)
endif()
