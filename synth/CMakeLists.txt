iconsequence_library(synth
    FOLDERS instruments voices mix engine
    DEPENDS_ON iconsequence::core
    SLOW_TESTS HalfSpeedTest.cpp PreviewTest.cpp TrackLockEditsTest.cpp)

# On a slow machine at GitHub, these tests need more than 90 seconds, and the limit there is 120. A release must not
# turn red for that. They get their usual limit back when they are split.
if(ICONSEQUENCE_BUILD_TESTS)
    set_tests_properties(synth_tests PROPERTIES TIMEOUT 300)
endif()
