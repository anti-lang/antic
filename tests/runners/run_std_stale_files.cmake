# The runtime archive of a build tree holds the library files of the modules
# the build makes and nothing else below std/.
#
#   cmake -DROOT=<repository> -DRUNTIME=<runtime dir> -DWORK=<dir>
#         -P tests/runners/run_std_stale_files.cmake
#
# The test puts files into a std/ of its own and calls antic_std_remove_stale
# of tools/std-modules.cmake, as the configure step does. The library file of
# a present module stays, with its bytes. The library file of a deleted module
# goes, and so does every other file beside the modules, a dev object and its
# debug companion among them. A directory that belongs to no module goes as
# well. Last it reads std/ of the runtime archive of this tree: every file is
# the library file of a source in src/std/, or of anti.raylib, which the build
# writes from the headers of raylib.

cmake_minimum_required(VERSION 3.21)

include("${ROOT}/tools/std-modules.cmake")

set(std "${WORK}/std")
file(REMOVE_RECURSE "${WORK}")
set(present anti/lang.antl anti/collection/list.antl)
set(stale anti/gone.antl anti/gone.o anti/lang.o anti/lang.o.dwo
    anti/collection/gone.antl anti/family/one.antl anti/family/sub/two.antl)
foreach(file IN LISTS present stale)
    file(WRITE "${std}/${file}" "${file}\n")
endforeach()
antic_std_remove_stale("${std}" lang collection/list collection/unbuilt)

foreach(file IN LISTS present)
    if(NOT EXISTS "${std}/${file}")
        message(FATAL_ERROR "`${file}` of a present module is gone")
    endif()
    file(READ "${std}/${file}" text)
    if(NOT text STREQUAL "${file}\n")
        message(FATAL_ERROR "`${file}` of a present module changed: ${text}")
    endif()
endforeach()
foreach(file IN LISTS stale)
    if(EXISTS "${std}/${file}")
        message(FATAL_ERROR "`${file}`, which no module makes, stays")
    endif()
endforeach()
if(EXISTS "${std}/anti/family")
    message(FATAL_ERROR "a directory of no module stays")
endif()

# A tree that is configured for the first time has no std/ yet.
antic_std_remove_stale("${WORK}/none/std" lang)
if(EXISTS "${WORK}/none")
    message(FATAL_ERROR "a missing directory was made")
endif()

# The runtime archive of this tree.
file(GLOB_RECURSE files RELATIVE "${RUNTIME}/std" "${RUNTIME}/std/*")
if(files STREQUAL "")
    message(FATAL_ERROR "no library file in ${RUNTIME}/std")
endif()
foreach(file IN LISTS files)
    string(REGEX REPLACE "\\.antl$" ".anti" source "${file}")
    if(source STREQUAL file OR NOT (source STREQUAL "anti/raylib.anti" OR
                                    EXISTS "${ROOT}/src/std/${source}"))
        message(FATAL_ERROR "std/${file} of the runtime archive is the "
            "library file of no module")
    endif()
endforeach()
