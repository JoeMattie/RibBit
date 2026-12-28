iconsequence_library(synth
    FOLDERS instruments voices mix engine
    DEPENDS_ON iconsequence::core
    SLOW_TESTS HalfSpeedTest.cpp PreviewTest.cpp TrackLockEditsTest.cpp)
