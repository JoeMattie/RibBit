iconsequence_app_test(sound SOURCES EngineSourceTest.cpp ListeningVolumeTest.cpp OverloadTest.cpp
    SoundAheadThreadTest.cpp SoundOutputTest.cpp SoundSettingsTest.cpp
    "${PROJECT_SOURCE_DIR}/tests/support/AllocationCount.cpp"
    ALONE DeviceChangeTest.cpp)
