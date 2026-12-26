# Two of these use the real Recycle Bin, and one of them switches recycling off.
set(windows_only "")
if(WIN32)
    set(windows_only HomeFolderStartTest.cpp RecycleBinTest.cpp RecycleBinOffTest.cpp)
endif()

iconsequence_app_test(files SOURCES
    DeskRig.cpp FakeKeeper.cpp PageRig.cpp
    BringingOverTest.cpp ClosingTest.cpp DeleteAsAskedTest.cpp DeletingTest.cpp FilesLeftTest.cpp FindingSongsTest.cpp
    FoldersInListTest.cpp HeldSoundsTest.cpp HomeFolderTest.cpp NewerSoundsTest.cpp OpeningTest.cpp PicturesTest.cpp
    RecoveryTest.cpp RememberedPlacesTest.cpp RenamedAgainTest.cpp SavedElsewhereTest.cpp SavingTest.cpp
    SharedSettingsTest.cpp SmallPartsTest.cpp SongFoldersTest.cpp SongsOfUsedFoldersTest.cpp SpareSongsTest.cpp
    TakenNamesTest.cpp
    SLOW OwnSoundsTest.cpp RealDiskTest.cpp ExportWavTest.cpp ExportChoicesTest.cpp ExportMp3Test.cpp
    FilesPageTest.cpp QuickClicksTest.cpp ComingBackTest.cpp ComingBackToSoundsTest.cpp DeleteCopiesTest.cpp
    AnswersBehindTest.cpp FocusTest.cpp KeptFocusTest.cpp RecoveredPlaceTest.cpp SongListClicksTest.cpp
    StartTimeTest.cpp
    ${windows_only})
target_compile_definitions(app_files_tests PRIVATE
    SONGFILE_FORMAT_TESTS="${PROJECT_SOURCE_DIR}/songfile/format/tests") # The example files.

if(WIN32)
    set_tests_properties(app_files_tests_RecycleBinTest app_files_tests_RecycleBinOffTest
        PROPERTIES RESOURCE_LOCK recycle_bin)
endif()
