# A trap of a dev build with no memory left for its frames writes its line and
# aborts, and leaves the frames out. Each allocation of the program fails in a
# run of its own. Run with cmake -P and these values:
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

# The allocations of the start fail with a line of their own. Those after them
# belong to the frames, and a run that fails none writes the frames.
set(without 0)
set(whole FALSE)
foreach(n RANGE 1 60)
    set(ENV{ANTI_FAULT} "alloc:${n}:ENOMEM")
    execute_process(COMMAND "${WORK}/dev" index RESULT_VARIABLE code
                    OUTPUT_FILE "${WORK}/out" ERROR_FILE "${WORK}/err")
    file(READ "${WORK}/out" out)
    file(READ "${WORK}/err" err)
    if(err STREQUAL "anti: out of memory at program start\n" AND
       without EQUAL 0)
        continue()
    endif()
    string(FIND "${err}" "${line}" at)
    if(NOT at EQUAL 0 OR NOT code STREQUAL "Subprocess aborted" OR
       NOT out STREQUAL "")
        message(FATAL_ERROR "without allocation ${n} the program gave "
                            "`${code}`\nstandard error:\n${err}")
    endif()
    if(NOT err STREQUAL line)
        set(whole TRUE)
        break()
    endif()
    math(EXPR without "${without} + 1")
endforeach()
unset(ENV{ANTI_FAULT})
if(without EQUAL 0 OR NOT whole)
    message(FATAL_ERROR "${without} runs left the frames out, and a run with "
                        "every frame: ${whole}")
endif()
string(LENGTH "${line}" length)
string(SUBSTRING "${err}" ${length} -1 frames)
if(NOT frames MATCHES "^module 0 [^\n]*\n(module [^\n]*\n)*(0x[0-9a-f]+ [^\n]*\n)+$")
    message(FATAL_ERROR "no frames follow the trap:\n${err}")
endif()
