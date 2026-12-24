iconsequence_app_test(files SOURCES
    DeskRig.cpp FakeKeeper.cpp PageRig.cpp
    ClosingTest.cpp DeletingTest.cpp FilesLeftTest.cpp FilesPageTest.cpp HeldSoundsTest.cpp NewerSoundsTest.cpp OpeningTest.cpp
    PicturesTest.cpp RecoveryTest.cpp SavingTest.cpp SmallPartsTest.cpp TakenNamesTest.cpp
    SLOW OwnSoundsTest.cpp RealDiskTest.cpp)
target_compile_definitions(app_files_tests PRIVATE
    SONGFILE_FORMAT_TESTS="${PROJECT_SOURCE_DIR}/songfile/format/tests") # The example files.
