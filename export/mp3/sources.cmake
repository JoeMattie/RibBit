set(sources
    Id3Tag.cpp
    Mp3Export.cpp)
set(tests
    tests/Mp3ExportTest.cpp)
if(WIN32)
    list(APPEND sources WindowsMp3Encoder.cpp)
    list(APPEND tests tests/WindowsMp3Test.cpp)
    set(libraries mfuuid ole32)
else()
    list(APPEND sources NoMp3Encoder.cpp)
endif()
