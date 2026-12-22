# Link the programs of anti.graphics and anti.audio for TARGET with antic
# and no option beyond the target and the runtime archive, as the first
# program of docs/notes/graphics.md and the Pythagoras tree of its sketch.
# The import of anti.raylib in the two modules takes libraylib, libminiaudio
# and the system libraries of raylib into the link. The programs call every
# public function of the two modules, so each of them links for the target.
# No program runs, since one opens a window. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   SOURCES   the programs, separated by commas
#   MODULES   the two modules in src/std/anti/, separated by commas
#   TARGET    the target name
#   WORK      a directory for the executables

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" sources "${SOURCES}")
set(texts "")
foreach(source IN LISTS sources)
    file(READ "${source}" text)
    string(APPEND texts "${text}")
    get_filename_component(name "${source}" NAME_WE)
    set(exe "${WORK}/${name}-${TARGET}")
    if("${TARGET}" MATCHES "^windows-")
        string(APPEND exe ".exe")
    endif()
    antic_build(--target "${TARGET}" --runtime "${RUNTIME}" -o "${exe}"
                "${source}")
    if(NOT EXISTS "${exe}")
        message(FATAL_ERROR "antic wrote no executable of ${name} for ${TARGET}")
    endif()
endforeach()

string(REPLACE "," ";" modules "${MODULES}")
set(uncalled "")
foreach(module IN LISTS modules)
    get_filename_component(name "${module}" NAME_WE)
    file(READ "${module}" text)
    string(REGEX MATCHALL "\npub fn [a-z_0-9]+|\n\tpub fn [a-z_0-9]+" functions
           "${text}")
    if(NOT functions)
        message(FATAL_ERROR "${module} holds no public function")
    endif()
    foreach(function IN LISTS functions)
        string(REGEX REPLACE ".* " "" function "${function}")
        # The sink of a private class, which `text` of a canvas writes to.
        if(function STREQUAL "write")
            continue()
        endif()
        if(NOT texts MATCHES "[^a-z_0-9]${function}\\(")
            string(APPEND uncalled "\n  ${function} of anti.${name}")
        endif()
    endforeach()
endforeach()
if(uncalled)
    message(FATAL_ERROR "no program that links calls:${uncalled}")
endif()
