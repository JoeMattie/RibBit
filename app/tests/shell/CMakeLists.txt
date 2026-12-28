if(APPLE)
    set(tests_for_this_system AccentKeysMacTest.mm)
endif()
iconsequence_app_test(shell SOURCES
    AccentKeysTest.cpp
    ColourPickerTest.cpp
    ComputerKeysOnPageTest.cpp
    ControlRowsTest.cpp
    DoubleClickTimeTest.cpp
    DrawerTest.cpp
    EscapeDuringDragTest.cpp
    HalfDoneOnPageTest.cpp
    HalfSpeedOnPageTest.cpp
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
    WheelByOneTest.cpp
    WindowSizeTest.cpp
    ${tests_for_this_system})
