iconsequence_app_test(about SOURCES AboutPanelTest.cpp LogoTest.cpp)
target_include_directories(app_about_tests PRIVATE "${build_info_folder}")
target_compile_definitions(app_about_tests PRIVATE CONFIGURED_VERSION="${build_version}")
