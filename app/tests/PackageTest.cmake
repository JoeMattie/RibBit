# Packs the app as for a person to download, and checks the result. Then it takes one file away at a
# time, to prove that the check would notice.
set(package "${build}/package-test")
set(check "${python}" "${CMAKE_CURRENT_LIST_DIR}/../standalone/check_package.py" "${package}")

file(REMOVE_RECURSE "${package}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${build}" --config "${configuration}" --component app --prefix "${package}"
    OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${check} COMMAND_ERROR_IS_FATAL ANY)

foreach(file IN ITEMS LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt)
    file(RENAME "${package}/${file}" "${package}/taken-away")
    execute_process(COMMAND ${check} RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
    if(result EQUAL 0)
        message(FATAL_ERROR "The check did not notice that ${file} is missing")
    endif()
    file(RENAME "${package}/taken-away" "${package}/${file}")
endforeach()
file(REMOVE_RECURSE "${package}")
