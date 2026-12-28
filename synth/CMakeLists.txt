iconsequence_library(synth
    FOLDERS instruments voices mix engine
    DEPENDS_ON iconsequence::core
    SLOW_TESTS AutomationGlideTest.cpp AutomationTest.cpp HalfSpeedTest.cpp PreviewTest.cpp SettingsTest.cpp TailsTest.cpp
               TrackLockEditsTest.cpp)

# The others together need more than the 120 seconds that a slow machine at GitHub gives a test, and in a Debug build
# several minutes on a Mac with other work.
if(ICONSEQUENCE_BUILD_TESTS)
    set_tests_properties(synth_tests PROPERTIES TIMEOUT 900)
endif()
