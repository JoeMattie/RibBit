iconsequence_library(synth
    FOLDERS instruments voices mix engine
    DEPENDS_ON iconsequence::core
    SLOW_TESTS AutomationGlideTest.cpp AutomationOfEffectsTest.cpp AutomationTest.cpp HalfSpeedTest.cpp PreviewTest.cpp
               SettingsTest.cpp TailsTest.cpp TrackLockEditsTest.cpp)

# The two about automation, and the others together, can need more than the 120 seconds that a slow machine at GitHub
# gives a test. In a Debug build, they need several minutes on a Mac with other work.
if(ICONSEQUENCE_BUILD_TESTS)
    set_tests_properties(synth_tests synth_tests_AutomationOfEffectsTest synth_tests_AutomationTest
        PROPERTIES TIMEOUT 900)
endif()
