# Writes which version and commit the app is made from. It runs in every build, because a new commit
# changes no file that the build watches. The header stays untouched while it says the same.
set(archive "${source}/app/about/archive-commit.txt")
if(NOT EXISTS "${source}/.git" AND EXISTS "${archive}")
    file(STRINGS "${archive}" commit LIMIT_COUNT 1)
endif()
set(has_changes false)
string(LENGTH "${commit}" length)
if(NOT length EQUAL 40 OR NOT commit MATCHES "^[0-9a-f]+$")
    execute_process(
        COMMAND "${git}" -C "${source}" rev-parse HEAD
        OUTPUT_VARIABLE commit RESULT_VARIABLE result
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)

    if(result EQUAL 0)
        execute_process(
            COMMAND "${git}" --no-optional-locks -C "${source}"
                status --porcelain --untracked-files=no --ignore-submodules=untracked
            OUTPUT_VARIABLE changes RESULT_VARIABLE result)
        if(changes OR NOT result EQUAL 0) # When git cannot tell, nobody may take the build for a clean one.
            set(has_changes true)
        endif()
    else()
        set(commit "unknown") # The source is not a git checkout, or there is no git.
    endif()
endif()

file(WRITE "${output}.new" "#pragma once

// Made by app/about/write_build_info.cmake.
namespace iconsequence::buildinfo {
inline constexpr const char* version = \"${version}\";
inline constexpr const char* commit = \"${commit}\";
inline constexpr bool hasChanges = ${has_changes}; // Beside those in the commit.
} // namespace iconsequence::buildinfo
")
file(COPY_FILE "${output}.new" "${output}" ONLY_IF_DIFFERENT)
