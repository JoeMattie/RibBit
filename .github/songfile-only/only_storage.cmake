# Leaves out what the storage tests do not need, once all targets are there, and adds what names the line of a crash.
option(ADDRESS_CHECK "Build in the address check of the compiler" OFF)

function(iconsequence_only_storage)
    if(STORAGE_ONLY) # The other tests of songfile/ also edit and play songs.
        get_target_property(core iconsequence_core SOURCES)
        list(FILTER core EXCLUDE REGEX "/core/(edit|playback)/")
        set_property(TARGET iconsequence_core PROPERTY SOURCES ${core})
    endif()

    # Helpers stay, whichever folder they are in.
    get_target_property(tests songfile_tests SOURCES)
    foreach(file IN LISTS tests)
        if(STORAGE_ONLY AND file MATCHES "Test\\.cpp$" AND NOT file MATCHES "/songfile/${STORAGE_ONLY}/")
            list(REMOVE_ITEM tests "${file}")
        endif()
    endforeach()
    if(ADDRESS_CHECK)
        # It counts allocations with an operator new of its own, which no storage test asks for. The address check
        # brings one too.
        list(FILTER tests EXCLUDE REGEX "/AllocationCount\\.cpp$")
    endif()
    set_property(TARGET songfile_tests PROPERTY SOURCES ${tests})

    foreach(target iconsequence_core iconsequence_songfile yyjson songfile_tests)
        if(MSVC)
            # Neither changes the machine code: the line information, and what /DEBUG would otherwise turn off.
            target_compile_options(${target} PRIVATE /Z7 $<$<BOOL:${ADDRESS_CHECK}>:/fsanitize=address>)
        elseif(ADDRESS_CHECK)
            target_compile_options(${target} PRIVATE -g -fsanitize=address)
        endif()
    endforeach()
    if(MSVC)
        target_link_options(songfile_tests PRIVATE /DEBUG /INCREMENTAL:NO /OPT:REF /OPT:ICF)
    elseif(ADDRESS_CHECK)
        target_link_options(songfile_tests PRIVATE -fsanitize=address)
    endif()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL iconsequence_only_storage)
