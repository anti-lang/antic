# A trap of a dev build takes no memory of the heap, so it writes its line and
# its frames whichever allocation fails. Each allocation of the program fails in
# a run of its own. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime with the seam of src/rt/fault.h
#   SOURCE    tests/traps/trap_form.anti, whose argument names a case
#   OBJECTS   the dev objects of the standard library, separated by commas
#   WORK      a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

string(REPLACE "," ";" objects "${OBJECTS}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})

set(line "trap: index out of bounds: index 4, length 2 at trap_form.anti:21:11\n")

string(CONCAT frames "module 0 [^\n]*\n(module [^\n]*\n)*"
                     "(0x[0-9a-f]+ [^\n]*\n)+")

# The allocations of the start fail with a line of their own, and those after
# them leave the trap whole.
set(start 0)
foreach(n RANGE 1 12)
    set(ENV{ANTI_FAULT} "alloc:${n}:ENOMEM")
    execute_process(COMMAND "${WORK}/dev" index RESULT_VARIABLE code
                    OUTPUT_FILE "${WORK}/out" ERROR_FILE "${WORK}/err")
    file(READ "${WORK}/out" out)
    file(READ "${WORK}/err" err)
    if(err STREQUAL "anti: out of memory at program start\n")
        math(EXPR start "${start} + 1")
        continue()
    endif()
    string(FIND "${err}" "${line}" at)
    string(LENGTH "${line}" length)
    if(NOT at EQUAL 0 OR NOT code STREQUAL "Subprocess aborted" OR
       NOT out STREQUAL "")
        message(FATAL_ERROR "without allocation ${n} the program gave "
                            "`${code}`\nstandard error:\n${err}")
    endif()
    string(SUBSTRING "${err}" ${length} -1 rest)
    if(NOT rest MATCHES "^${frames}$")
        message(FATAL_ERROR "without allocation ${n} the trap lacks its "
                            "frames:\n${err}")
    endif()
endforeach()
unset(ENV{ANTI_FAULT})
if(start EQUAL 0 OR start EQUAL 12)
    message(FATAL_ERROR "${start} of 12 runs failed at the start")
endif()
