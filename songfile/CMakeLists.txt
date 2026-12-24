include(ProductName)
include(Yyjson.cmake)

iconsequence_library(songfile
    FOLDERS format storage
    DEPENDS_ON iconsequence::core)
target_compile_definitions(iconsequence_songfile
    PUBLIC ICONSEQUENCE_PRODUCT_NAME="${ICONSEQUENCE_PRODUCT_NAME}"
    PRIVATE ICONSEQUENCE_VERSION="${PROJECT_VERSION}")

if(TARGET songfile_tests)
    target_compile_definitions(songfile_tests PRIVATE
        SONGFILE_FORMAT_TESTS="${CMAKE_CURRENT_SOURCE_DIR}/format/tests")
endif()
