if(NOT APPLE)
    return()
endif()

iconsequence_app_test(mac SOURCES MacDropoutsTest.cpp SoundCheckResultTest.cpp)

# Run by hand, because it needs a real sound device and plays for minutes. See SoundCheck.cpp.
add_executable(mac_sound_check SoundCheck.cpp)
target_link_libraries(mac_sound_check PRIVATE iconsequence_ui)
iconsequence_compiler_settings(mac_sound_check)
