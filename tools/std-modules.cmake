# std/ of the runtime archive holds the library file of each module of the
# standard library and its dev objects, one per target, and nothing else. The
# functions below write the dev objects and remove the files of a deleted
# module, which the test std_stale_files checks.

include("${CMAKE_CURRENT_LIST_DIR}/runtime-lib.cmake")

# Sets out to the paths of the dev objects of module, its path under
# std/anti/, one per target of ANTIC_TARGETS and each relative to std/.
#
# DESIGN: a dev object stands beside the library file, as
# anti/<module>.<target>.o, or .obj for Windows. antic builds the same path
# in driver_std_objects of src/antic/driver_link.c, and the tests dev_objects_*
# hold the two together.
function(antic_std_dev_objects out module)
    set(objects "")
    foreach(target IN LISTS ANTIC_TARGETS)
        set(suffix ".o")
        if(target MATCHES "^windows-")
            set(suffix ".obj")
        endif()
        list(APPEND objects "anti/${module}.${target}${suffix}")
    endforeach()
    set(${out} "${objects}" PARENT_SCOPE)
endfunction()

# Adds the target anti_std_objects, which writes the dev objects of the
# modules after std, std/ of the runtime archive, with the target antic, whose
# LLVM tools the target llvm_tools has put into bin/ of the archive.
#
# DESIGN: the package carries them for all six targets, by Eddie's decision of
# 2026-12-24, so `antic --dev` links a program that imports the library. They
# are compiled with -g, so the lines of a trace name the library, and at the
# default level of the target. An object holds no path of this machine, since
# antic writes the source of a module of the library as anti/<module>.anti.
function(antic_std_add_dev_objects std)
    set(files "")
    foreach(module IN LISTS ARGN)
        list(APPEND files "${std}/anti/${module}.antl")
    endforeach()
    set(made "")
    foreach(module IN LISTS ARGN)
        antic_std_dev_objects(objects "${module}")
        foreach(target object IN ZIP_LISTS ANTIC_TARGETS objects)
            string(REGEX REPLACE "\\.o(bj)?$" "" base "${object}")
            add_custom_command(OUTPUT "${std}/${object}"
                COMMAND antic --dev -g --target "${target}"
                    --runtime "${std}/.." -o "${std}/${base}"
                    "${std}/anti/${module}.antl"
                DEPENDS antic ${files}
                VERBATIM)
            list(APPEND made "${std}/${object}")
        endforeach()
    endforeach()
    add_custom_target(anti_std_objects ALL DEPENDS ${made})
endfunction()

# Removes every file below std, std/ of the runtime archive, that is not the
# library file or a dev object of one of the modules after it, each by its path
# under std/anti/, and every directory that belongs to none of them.
#
# DESIGN: the configure step calls it. A module leaves the build through a
# list that a CMake file holds, which makes a build configure again before
# it compiles.
# Nothing of that build then imports the deleted module. The build alone
# writes below std/, so whatever it did not make there is a leftover. Until
# 2026-12-24 that was everything but library files. Eddie decided that day that
# the package carries the dev objects of the library, since `antic --dev` links
# no program that imports it without them. The packer copies std/ whole, so an
# object of a deleted module would ship.
function(antic_std_remove_stale std)
    if(NOT std MATCHES "/std$" OR ARGC EQUAL 1)
        message(FATAL_ERROR "`${std}` is no std/ of a runtime archive, or no "
                            "module is given")
    endif()
    set(made "")
    foreach(module IN LISTS ARGN)
        antic_std_dev_objects(objects "${module}")
        list(APPEND made "anti/${module}.antl" ${objects})
    endforeach()
    antic_remove_unmade("${std}" ${made})
endfunction()
