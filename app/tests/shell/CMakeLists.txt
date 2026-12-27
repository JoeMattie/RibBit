if(APPLE)
    set(tests_for_this_system AccentKeysMacTest.mm)
endif()
iconsequence_app_test(shell SOURCES
    AccentKeysTest.cpp
    ButtonGridOnPageTest.cpp
    ComputerKeysOnPageTest.cpp
    DoubleClickTimeTest.cpp
    DrawerTest.cpp
    HalfDoneOnPageTest.cpp
    LargePanelTest.cpp
    LaunchOptionsTest.cpp
    MainWindowTest.cpp
    OverviewOnPageTest.cpp
    PageLayoutTest.cpp
    PagePictureTest.cpp
    WindowSizeTest.cpp
    ${tests_for_this_system})
