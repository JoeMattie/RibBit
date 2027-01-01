# Two of these use the real Recycle Bin, and one of them switches recycling off.
set(windows_only "")
if(WIN32)
    set(windows_only HomeFolderStartTest.cpp RecycleBinTest.cpp RecycleBinOffTest.cpp TopOfShareTest.cpp)
endif()

iconsequence_app_test(files SOURCES
    DeskRig.cpp FakeKeeper.cpp PageRig.cpp
    AAndBOnPageTest.cpp BothSongsTest.cpp ClosingTest.cpp DeleteAsAskedTest.cpp DeletingTest.cpp FilesLeftTest.cpp
    HeldSoundsTest.cpp
    HomeFolderTest.cpp MoveSongTest.cpp MovingSoundsTest.cpp NewerSoundsTest.cpp OpeningTest.cpp
    OtherSongsFileTest.cpp RememberedPlacesTest.cpp SavingTest.cpp SmallPartsTest.cpp SongPictureBoxTest.cpp
    SongOnItsWayTest.cpp SongsAAndBTest.cpp SoundFoldersTest.cpp SoundListPlacesTest.cpp TypedPathTest.cpp
    ALONE ExportWavTest.cpp SharedSettingsTest.cpp SongBrowserTest.cpp SongGalleryTest.cpp SongListTest.cpp
    SpareSongsTest.cpp StartTimeTest.cpp
    SLOW OwnSoundsTest.cpp SaveOverTest.cpp SoundInSongFileTest.cpp RealDiskTest.cpp ExportWhilePlayingTest.cpp ExportChoicesTest.cpp
    ExportMp3Test.cpp ExportMidiTest.cpp EffectsInFilesTest.cpp
    FilesPageTest.cpp QuickClicksTest.cpp ComingBackTest.cpp ComingBackToSoundsTest.cpp DeleteCopiesTest.cpp
    SaveDuringSaveAsTest.cpp OldChordsTest.cpp BothSongsOnDiskTest.cpp OtherSongOnDiskTest.cpp
    PressedForOtherSongTest.cpp AnswersBehindTest.cpp EscapeTest.cpp FocusTest.cpp KeptFocusTest.cpp RecoveredPlaceTest.cpp SongListClicksTest.cpp
    TakenNamesTest.cpp SavedElsewhereTest.cpp DeletedElsewhereTest.cpp
    BringingOverTest.cpp SaveKeepsOthersTest.cpp PicturesTest.cpp
    RenamedAgainTest.cpp RenameSongTest.cpp SaveNewTest.cpp SaveThatWaitsTest.cpp RecoveryTest.cpp SongPreviewTest.cpp
    SelectedPictureTest.cpp SavePictureTest.cpp SettingsPageTest.cpp SongCoverTest.cpp
    TrackLockTest.cpp DragSongTest.cpp ChosenFolderTest.cpp ChosenSongFolderTest.cpp ChosenSoundFolderTest.cpp
    ChosenPresetFolderTest.cpp
    SeveralSongsTest.cpp VersionModeTest.cpp SongWindowWithBothTest.cpp ChangedSkinTest.cpp OwnSkinsTest.cpp OwnEffectPresetsTest.cpp
    PresetsInFilesTest.cpp
    SkinPageTest.cpp SkinSettingsTest.cpp
    SkinWithFileTest.cpp SkinsInDocumentsTest.cpp SongTemplateTest.cpp UnsafeDriveTest.cpp
    ${windows_only})
# Where the example files are, only for those who read them. A full path is different in each folder of the project, so
# a compiler cache could not share what it compiles for the others.
set_source_files_properties(NewerSoundsTest.cpp OldChordsTest.cpp RealDiskTest.cpp RecoveredPlaceTest.cpp
    SelectedPictureTest.cpp SongPreviewTest.cpp
    PROPERTIES COMPILE_DEFINITIONS SONGFILE_FORMAT_TESTS="${PROJECT_SOURCE_DIR}/songfile/format/tests")

# More than the others have: a slow machine at GitHub needed 76 seconds.
set_tests_properties(app_files_tests PROPERTIES TIMEOUT 300)

if(WIN32)
    set_tests_properties(app_files_tests_RecycleBinTest app_files_tests_RecycleBinOffTest
        PROPERTIES RESOURCE_LOCK recycle_bin)
endif()
