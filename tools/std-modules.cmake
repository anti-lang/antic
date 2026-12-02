# The collection modules of the standard library. CMakeLists.txt builds every
# .anti file under src/std/anti/collection/ with no list of its own, and the
# test std_collection_modules checks the order this file gives. The file also
# keeps the runtime archive free of the files of a deleted module, which the
# test std_stale_files checks.
#
# DESIGN: antic resolves an import from a library file alone, so a module
# compiles after every module it imports. The order comes from the lines
# `import anti.collection.<module>` of each file, and a file that imports
# a module after it waits for that one. Modules that import each other have
# no order, and the build stops and names them.

# The directory under src/std/anti/ that holds the collection modules, and
# the path segment of their library files under std/anti/.
set(ANTIC_STD_COLLECTION_DIR collection)

# Sets out to the modules under dir, each as collection/<path> without
# .anti, ordered so that a module follows every module of the tree it
# imports.
function(antic_std_collection_modules dir out)
    file(GLOB_RECURSE files RELATIVE "${dir}" "${dir}/*.anti")
    list(SORT files)
    set(pending "")
    foreach(file IN LISTS files)
        string(REGEX REPLACE "\\.anti$" "" module "${file}")
        list(APPEND pending "${module}")
        file(STRINGS "${dir}/${file}" lines
            REGEX "^[ \t]*import[ \t]+anti\\.${ANTIC_STD_COLLECTION_DIR}\\.[a-z]")
        set(needs "")
        foreach(line IN LISTS lines)
            string(REGEX MATCH
                "anti\\.${ANTIC_STD_COLLECTION_DIR}\\.([a-z0-9_.]*[a-z0-9_])"
                found "${line}")
            string(REPLACE "." "/" path "${CMAKE_MATCH_1}")
            list(APPEND needs "${path}")
        endforeach()
        set("needs_${module}" "${needs}")
    endforeach()

    set(ordered "")
    list(LENGTH pending left)
    while(left GREATER 0)
        set(next "")
        foreach(module IN LISTS pending)
            set(ready 1)
            foreach(need IN LISTS "needs_${module}")
                list(FIND pending "${need}" waiting)
                if(NOT waiting LESS 0 AND NOT need STREQUAL module)
                    set(ready 0)
                endif()
            endforeach()
            if(ready)
                list(APPEND next "${module}")
            endif()
        endforeach()
        if(next STREQUAL "")
            list(JOIN pending ", " names)
            message(FATAL_ERROR "the collection modules ${names} import "
                "each other, and none of them can compile first")
        endif()
        foreach(module IN LISTS next)
            list(REMOVE_ITEM pending "${module}")
            list(APPEND ordered "${ANTIC_STD_COLLECTION_DIR}/${module}")
        endforeach()
        list(LENGTH pending left)
    endwhile()
    set("${out}" "${ordered}" PARENT_SCOPE)
endfunction()

# Removes every file below std, std/ of the runtime archive, that is not the
# library file of one of the modules after it, each by its path under
# std/anti/, and every directory that belongs to none of them.
#
# DESIGN: the configure step calls it. A module leaves the build through a
# list that a CMake file holds or through the glob of the collection
# modules, and either makes a build configure again before it compiles.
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
