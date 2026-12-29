if(APPLE)
    set(tests_for_this_system AccentKeysMacTest.mm)
elseif(WIN32)
    set(tests_for_this_system ALONE TouchOnWindowsTest.cpp) # Its window is in front of all others.
endif()
iconsequence_app_test(shell SOURCES
    AccentKeysTest.cpp
    ColourPickerTest.cpp
    ComputerKeysOnPageTest.cpp
    ControlRowsTest.cpp
    DoubleClickTimeTest.cpp
    DrawerTest.cpp
    EmptyCellsTest.cpp
    EscapeDuringDragTest.cpp
    HalfDoneOnPageTest.cpp
    HalfSpeedOnPageTest.cpp
    HeldAtSwitchTest.cpp
    HotkeysOnPageTest.cpp
    KeyGuideTest.cpp
    LargePanelTest.cpp
    LaunchOptionsTest.cpp
    LeftShelfOnPageTest.cpp
    MainWindowTest.cpp
    MetronomeOnPageTest.cpp
    NoteChangesOnPageTest.cpp
    OverviewOnPageTest.cpp
    PageLayoutTest.cpp
    PagePictureTest.cpp
    ReverseOnPageTest.cpp
    KeptSoundOnPageTest.cpp
    SongSwitchOnPageTest.cpp
    WheelByOneTest.cpp
    WindowSizeTest.cpp
    ${tests_for_this_system})
