add_test(NAME app_icons COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/icons_test.py")
set_tests_properties(app_icons PROPERTIES LABELS app TIMEOUT ${test_time_limit})
