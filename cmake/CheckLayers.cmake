# Fails when a library includes something it must not depend on, or when the app uses what is not ready for it.
# Run by "ctest -L layers".
cmake_minimum_required(VERSION 3.25)

set(core_may_use core)
set(synth_may_use core synth)
set(songfile_may_use core songfile)
set(export_may_use core synth export)

set(problems "")
foreach(library core synth songfile export)
    file(GLOB_RECURSE files RELATIVE "${ROOT}" "${ROOT}/${library}/*.h" "${ROOT}/${library}/*.cpp")
    foreach(file IN LISTS files)
        file(STRINGS "${ROOT}/${file}" includes REGEX "^[ \t]*#[ \t]*include")
        foreach(line IN LISTS includes)
            if(line MATCHES "[Jj][Uu][Cc][Ee]")
                string(APPEND problems "${file} includes JUCE: ${line}\n")
            elseif(line MATCHES "\"([a-z]+)/")
                set(used "${CMAKE_MATCH_1}")
                set(is_test FALSE)
                if(file MATCHES "/tests/" AND used STREQUAL "tests")
                    set(is_test TRUE)
                endif()
                if(NOT is_test AND NOT used IN_LIST ${library}_may_use)
                    string(APPEND problems "${file} may not use ${used}/: ${line}\n")
                endif()
            endif()
        endforeach()
    endforeach()
endforeach()

# The song file does not store Song::trackLock yet. Save would leave it out and still clear the dot for unsaved changes.
# So nothing in app/ may switch it on. Take this part out in the pull request that puts the mode into the song file.
file(GLOB_RECURSE files RELATIVE "${ROOT}" "${ROOT}/app/*.h" "${ROOT}/app/*.cpp" "${ROOT}/app/*.mm")
foreach(file IN LISTS files)
    file(STRINGS "${ROOT}/${file}" uses REGEX "TrackLockCommands|switchTrackLock|trackLock[ \t]*=[^=]")
    foreach(line IN LISTS uses)
        string(APPEND problems "${file} may not switch Track Lock on before the song file stores it: ${line}\n")
    endforeach()
endforeach()

if(problems)
    message(FATAL_ERROR "${problems}")
endif()
