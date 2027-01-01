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
commit_file("third")

# JUCE is a submodule. Only an edit to a file that belongs to it counts.
set(library "${folder}/library")
file(MAKE_DIRECTORY "${library}")
execute_process(COMMAND "${git}" init --quiet "${library}" COMMAND_ERROR_IS_FATAL ANY)
file(WRITE "${library}/code.txt" "as its makers wrote it")
execute_process(COMMAND "${git}" -C "${library}" add code.txt COMMAND_ERROR_IS_FATAL ANY)
execute_process(
    COMMAND "${git}" -C "${library}" -c user.name=Test -c user.email=test@example.org -c commit.gpgsign=false
        commit --quiet --no-verify -m library
    COMMAND_ERROR_IS_FATAL ANY)
run_git(-c protocol.file.allow=always submodule --quiet add "${library}" library)
run_git(commit --quiet --no-verify -m "Add the library")
run_git(rev-parse HEAD)
expect_commit("${answer}" false)
file(WRITE "${repository}/library/built.txt" "left behind by a build")
expect_commit("${answer}" false)
file(WRITE "${repository}/library/code.txt" "edited here")
expect_commit("${answer}" true)
file(WRITE "${repository}/library/code.txt" "as its makers wrote it")
expect_commit("${answer}" false)

function(check_archive)
    file(COPY "${CMAKE_CURRENT_LIST_DIR}/../../.gitattributes" DESTINATION "${repository}")
    file(WRITE "${repository}/app/about/archive-commit.txt" "$Format:%H$\n")
    run_git(add .gitattributes app/about)
    run_git(commit --quiet --no-verify -m "Add build metadata")
    run_git(rev-parse HEAD)
    set(archived "${answer}")
    commit_file("later")
    run_git(archive "${archived}" --output=${folder}/source.tar app)
    file(ARCHIVE_EXTRACT INPUT "${folder}/source.tar" DESTINATION "${folder}/source")
    set(repository "${folder}/source")
    set(git "${folder}/no-git")
    expect_commit("${archived}" false)
endfunction()
check_archive()

# With a broken index git still knows the commit, but not whether anything changed.
run_git(rev-parse HEAD)
file(WRITE "${repository}/.git/index" "broken")
expect_commit("${answer}" true)
file(REMOVE_RECURSE "${folder}")
