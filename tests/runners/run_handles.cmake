# The handles of [LIB-2] and [LIB-3] in a dev build, a release build and a build
# of --memory-checks. tests/traps/handles.anti opens three types of the
# module tests/matrix/types_handles_lib.anti and runs the case its argument
# names. A stale handle ends the program at the operation, in a dev build with
# the word of a trap and the frames [B-1]. A dev build reports the reel and the task
# that are open at exit, and the lamp closes there without a report. Run with
# cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   ROOT      the directory tests, the search root of the module
#   OBJECT    the suffix antic gives an object of the host
#   STD_OBJECTS  the dev objects of the standard library, separated by commas
#   MEMORY    ON where the target has the memory checks
#   WORK      a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/matrix")
string(REPLACE "," ";" objects "${STD_OBJECTS}")
set(library "matrix/types_handles_lib")
set(source "${ROOT}/traps/handles.anti")
antic_build(COMMAND -c -I "${ROOT}" --runtime "${RUNTIME}"
            -o "${WORK}/${library}.antl" "${ROOT}/${library}.anti")
antic_build(COMMAND --dev -I "${ROOT}" --runtime "${RUNTIME}"
            -o "${WORK}/${library}" "${ROOT}/${library}.anti")
antic_program("${WORK}/release" "${source}" -I "${WORK}")
antic_program("${WORK}/dev" "${source}" --dev -I "${WORK}"
              "${WORK}/${library}${OBJECT}" ${objects})
set(builds release dev)
if(MEMORY)
    # The checks of this build look for a leak after every handle closed.
    antic_program("${WORK}/memory" "${source}" --dev --memory-checks
                  -I "${WORK}" "${WORK}/${library}${OBJECT}" ${objects})
    list(APPEND builds memory)
endif()

# A case that ends at the operation with a stale handle in each build named
# after it. Each frame of the text is an address and its place in a module.
function(stale case operation)
    foreach(build ${ARGN})
        set(line "trap: stale handle in `${operation}`\n")
        string(APPEND line "module 0 [^\n]*\n(module [^\n]*\n)*"
                           "(0x[0-9a-f]+ [^\n]*\n)+")
        if(build STREQUAL "release")
            set(line "anti: stale handle in `${operation}`\n")
        endif()
        program_expect("${build} ${case}" COMMAND "${WORK}/${build}" ${case}
                       ABORTS OUT_MATCH "^${case}\n(close hall\n)?$"
                       ERR_MATCH "^${line}$")
    endforeach()
endfunction()

set(both release dev)
stale(closed "Lamp.turn" ${builds})
stale(closed_twice "Lamp.unload" ${both})
stale(reopened "Reel.length" ${both})
stale(empty "Reel.length" ${both})
stale(other_type "Reel.length" ${both})
stale(joined_twice "Task.join" ${both})

foreach(build IN LISTS builds)
    set(report "")
    if(NOT build STREQUAL "release")
        set(report "anti: a `Task` was never joined\n"
                   "anti: a `Reel` was never closed\n")
        string(CONCAT report ${report})
        set(report ERR "${report}")
    endif()
    program_expect("${build} open_at_exit" COMMAND "${WORK}/${build}" open
                   STATUS 3 OUT "open\nend\nclose hall\n" ${report})
    program_expect("${build} closed_all" COMMAND "${WORK}/${build}" closed_all
                   STATUS 3 OUT "closed_all\nclose hall\nend\n")
    # The thread that the program starts itself is neither the one of main nor
    # a worker of the pool. It ends the program with a handle open, and it uses
    # a handle that the exit of main closes. The memory checks report no block
    # of it.
    program_expect("${build} exit_on_a_thread" COMMAND "${WORK}/${build}"
                   exit_on_a_thread STATUS 3
                   OUT "exit_on_a_thread\nclose hall\n")
    program_expect("${build} used_on_a_thread" COMMAND "${WORK}/${build}"
                   used_on_a_thread STATUS 3
                   OUT "used_on_a_thread\nclose desk\nclose hall\n")
endforeach()
