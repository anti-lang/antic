# lib/ of the runtime archive holds the files the build makes and nothing
# else. Each rule that writes a file there names it with
# antic_runtime_lib_file, and the configure step removes every other file
# with antic_lib_remove_stale, which the test runtime_lib_files checks.
# tools/std-modules.cmake does the same for std/ of the archive.

# Removes every file below directory that is not one of the paths after it,
# each relative to directory, and every directory that holds none of them.
function(antic_remove_unmade directory)
    file(GLOB_RECURSE files LIST_DIRECTORIES true RELATIVE "${directory}"
         "${directory}/*")
    set(kept "")
    foreach(path IN LISTS ARGN)
        while(path)
            list(APPEND kept "${path}")
            get_filename_component(path "${path}" DIRECTORY)
        endwhile()
    endforeach()
    foreach(file IN LISTS files)
        if(NOT file IN_LIST kept)
            file(REMOVE_RECURSE "${directory}/${file}")
        endif()
    endforeach()
endfunction()

# Notes that the build writes each file after it into lib/ of
# ANTIC_RUNTIME_DIR.
function(antic_runtime_lib_file)
    set_property(GLOBAL APPEND PROPERTY ANTIC_RUNTIME_LIB_FILES ${ARGN})
endfunction()

# Removes every file below lib that is not one of the files after it.
#
# DESIGN: the packer copies lib/<target> of the archive whole, and a rule
# that leaves the build deletes nothing it wrote before. The list comes
# from the rules themselves, so a rule that goes takes its file with it.
function(antic_lib_remove_stale lib)
    if(NOT lib MATCHES "/lib$" OR ARGC EQUAL 1)
        message(FATAL_ERROR "`${lib}` is no lib/ of a runtime archive, or no "
                            "file is given")
    endif()
    set(made "")
    foreach(file IN LISTS ARGN)
        file(RELATIVE_PATH path "${lib}" "${file}")
        if(path MATCHES "^\\.\\./")
            message(FATAL_ERROR "`${file}` stands outside ${lib}")
        endif()
        list(APPEND made "${path}")
    endforeach()
    antic_remove_unmade("${lib}" ${made})
endfunction()

# Clears lib/ of runtime of what no rule noted, and writes the noted files
# to list, one path below lib/ per line. The configure step calls it after
# the last rule. A build without clang has no such rule and is left alone.
function(antic_runtime_lib_finish runtime list)
    get_property(files GLOBAL PROPERTY ANTIC_RUNTIME_LIB_FILES)
    if(files STREQUAL "")
        return()
    endif()
    antic_lib_remove_stale("${runtime}/lib" ${files})
    set(text "")
    foreach(file IN LISTS files)
        file(RELATIVE_PATH path "${runtime}/lib" "${file}")
        string(APPEND text "${path}\n")
    endforeach()
    file(WRITE "${list}" "${text}")
endfunction()
