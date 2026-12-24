# Runs the script that notes the commit in a small repository of its own, as a build would.
set(repository "${folder}/repository")
set(output "${folder}/BuildInfo.h")
set(ENV{GIT_CEILING_DIRECTORIES} "${folder}") # Never finds the repository that this test is in.
file(REMOVE_RECURSE "${folder}")
file(MAKE_DIRECTORY "${repository}")

function(run_git)
    execute_process(
        COMMAND "${git}" -C "${repository}" -c user.name=Test -c user.email=test@example.org -c commit.gpgsign=false
            ${ARGV}
        OUTPUT_VARIABLE answer OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    set(answer "${answer}" PARENT_SCOPE)
endfunction()

function(expect_commit expected changes)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -D "git=${git}" -D "source=${repository}" -D version=1.2.3 -D "output=${output}"
            -P "${CMAKE_CURRENT_LIST_DIR}/../about/write_build_info.cmake"
        COMMAND_ERROR_IS_FATAL ANY)
    file(READ "${output}" header)
    foreach(line IN ITEMS "version = \"1.2.3\";" "commit = \"${expected}\";" "hasChanges = ${changes};")
        string(FIND "${header}" "${line}" place)
        if(place EQUAL -1)
            message(SEND_ERROR "Expected ${line} in:\n${header}")
        endif()
    endforeach()
endfunction()

function(commit_file text)
    file(WRITE "${repository}/song.txt" "${text}")
    run_git(add song.txt)
    run_git(commit --quiet --no-verify -m "${text}")
endfunction()

expect_commit("unknown" false)
run_git(init --quiet)
expect_commit("unknown" false) # Nothing is committed yet.

foreach(text IN ITEMS first second)
    commit_file("${text}")
    run_git(rev-parse HEAD)
    expect_commit("${answer}" false)
endforeach()

file(TIMESTAMP "${output}" before "%s")
execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
expect_commit("${answer}" false)
file(TIMESTAMP "${output}" after "%s")
if(NOT before STREQUAL after)
    message(SEND_ERROR "The header was written again although nothing changed, which builds the app again")
endif()

file(WRITE "${repository}/notes.txt" "not part of the app")
expect_commit("${answer}" false)
file(WRITE "${repository}/song.txt" "third")
expect_commit("${answer}" true)
file(REMOVE_RECURSE "${folder}")
