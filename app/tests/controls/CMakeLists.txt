iconsequence_app_test(controls SOURCES
    ArmingTest.cpp
    ArpNoteTest.cpp
    CarrySelectionTest.cpp
    CloneBesideTest.cpp
    CloneToTheRightTest.cpp
    ComputerKeysTest.cpp
    ControlsAreaTest.cpp
    DragOntoTest.cpp
    EraseToTheLeftTest.cpp
    HalfDoneCasesTest.cpp
    HalfDoneTest.cpp
    HeardControlsTest.cpp
    HeldLettersTest.cpp
    HeldNotesTest.cpp
    KeyboardTest.cpp
    LeftShelfTest.cpp
    LiveRecordingTest.cpp
    MessagesTest.cpp
    OptionsAreaTest.cpp
    OverviewTest.cpp
    PatternSideTest.cpp
    PlaceGroupTest.cpp
    PlacesTest.cpp
    RootAndScaleTest.cpp
    SelectedNoteTest.cpp
    SelectionAfterChordTest.cpp
    ShelfHotkeysTest.cpp
    ShortMessageTest.cpp
    SilentNotesTest.cpp
    TimeGoesByTest.cpp
    TogglesTest.cpp
    TooltipsTest.cpp
    TrackLockTest.cpp
    TwoRowKeyboardTest.cpp
    TwoSongsTest.cpp
    VelocityAtCursorTest.cpp
    WorkspaceTest.cpp
    WritingWhilePlayingTest.cpp
    SLOW ChordTest.cpp ChosenSoundTest.cpp DeliberatePressTest.cpp FingersTest.cpp MelodyTest.cpp MovedPlaceTest.cpp
    RowWithoutPatternTest.cpp TransportModelTest.cpp WorkspacePlayingTest.cpp WritingChordsTest.cpp)

# More than the others have: a slow machine at GitHub needed 87 seconds.
set_tests_properties(app_controls_tests PROPERTIES TIMEOUT 300)
