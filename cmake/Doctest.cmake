# doctest 2.5.3, MIT licence, pinned to the exact commit of that release.
include(FetchContent)
set(DOCTEST_NO_INSTALL ON CACHE INTERNAL "")
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG 2d0a9359a60c51affe2a9bebb1be1dca47868151
    SYSTEM)
FetchContent_MakeAvailable(doctest)
# Without <ostream>, the Microsoft compiler cannot print a std::string_view in a failed check.
target_compile_definitions(doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)
