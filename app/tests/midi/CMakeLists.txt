iconsequence_app_test(midi
    SOURCES
        ../files/DeskRig.cpp
        ../files/FakeKeeper.cpp
        ../files/PageRig.cpp
        KeyboardFieldTest.cpp
        MidiChordTest.cpp
        MidiKeyboardsTest.cpp
        MidiKeysTest.cpp
        MidiOnPageTest.cpp
        MixOnPageTest.cpp
        TurnOnPageTest.cpp
    SLOW
        SystemMidiTest.cpp) # Not slow, but this way everybody sees when it was left out.
set_tests_properties(app_midi_tests_SystemMidiTest PROPERTIES SKIP_REGULAR_EXPRESSION "Left out:")
