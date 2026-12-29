iconsequence_app_test(songs SOURCES
    AutomationChipTest.cpp
    BoxButtonsTest.cpp
    BoxCopyTest.cpp
    BoxMoveTest.cpp
    BoxTest.cpp
    ButtonsTest.cpp
    ChipMetalTest.cpp
    DoubleClickTest.cpp
    DragKeysTest.cpp
    NumberDragTest.cpp
    NumberWheelTest.cpp
    PatternNumberDragTest.cpp
    PlacesTest.cpp
    RepeatDragTest.cpp
    SongPictureLayoutTest.cpp
    SongRig.cpp
    SLOW MouseTest.cpp PlayingTest.cpp ScrollingTest.cpp SongOnPageTest.cpp
    ALONE ChipTimeTest.cpp PictureTest.cpp SongPictureTest.cpp StripTest.cpp)

# More than the others have: a slow machine at GitHub needed 101 seconds.
set_tests_properties(app_songs_tests_MouseTest PROPERTIES TIMEOUT 240)
