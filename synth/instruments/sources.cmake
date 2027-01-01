set(sources
    Chords.cpp
    ControlTable.cpp
    Factory.cpp
    LfoWave.cpp
    OldChords.cpp
    Presets.cpp
    Waveforms.cpp
    WaveTable.cpp)
set(tests
    tests/ControlTableTest.cpp
    tests/DrawnWaveTest.cpp
    tests/FactoryTest.cpp
    tests/WaveTableTest.cpp)

foreach(family IN ITEMS Kick Snare Hat Bass Lead Pad)
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/Factory${family}.cpp")
        if(NOT CMAKE_SCRIPT_MODE_FILE)
            set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/Factory.cpp" APPEND PROPERTY
                OBJECT_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/Factory${family}.cpp")
        endif()
        list(APPEND sources Factory${family}.cpp)
    endif()
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/tests/Factory${family}Test.cpp")
        list(APPEND tests tests/Factory${family}Test.cpp)
    endif()
endforeach()
