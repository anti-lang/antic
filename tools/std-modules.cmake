# std/ of the runtime archive holds the library files of the standard library
# and nothing else. The configure step removes the files of a deleted module
# with the function below, which the test std_stale_files checks.

# Removes every file below std, std/ of the runtime archive, that is not the
# library file of one of the modules after it, each by its path under
# std/anti/, and every directory that belongs to none of them.
#
# DESIGN: the configure step calls it. A module leaves the build through a
# list that a CMake file holds, which makes a build configure again before
# it compiles.
# Nothing of that build then imports the deleted module. The build alone
# writes below std/ and writes nothing but library files there, so whatever
# else stands there is a leftover.
function(antic_std_remove_stale std)
    if(NOT std MATCHES "/std$" OR ARGC EQUAL 1)
        message(FATAL_ERROR "`${std}` is no std/ of a runtime archive, or no "
                            "module is given")
    endif()
    file(GLOB_RECURSE files LIST_DIRECTORIES true RELATIVE "${std}" "${std}/*")
    set(kept "")
    foreach(module IN LISTS ARGN)
        set(path "anti/${module}.antl")
        while(path)
            list(APPEND kept "${path}")
            get_filename_component(path "${path}" DIRECTORY)
        endwhile()
    endforeach()
    foreach(file IN LISTS files)
        if(NOT file IN_LIST kept)
            file(REMOVE_RECURSE "${std}/${file}")
        endif()
    endforeach()
endfunction()
