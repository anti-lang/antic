# A program ends, and ends with its line, wherever the signal comes whose
# handler traps or calls `fatal`. The seam of src/rt/fault.h sends the signal
# from inside each allocation of the runtime in turn, some of which stand under
# a lock of the runtime. [B-2] [E-6] Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime with the seam of src/rt/fault.h
#   CASE      trap    the handler traps while a trace is captured
#             exit    the handler ends the program while handles open
#             damage  no signal: the program damages its heap and traps
#   SOURCE    tests/traps/trap_signal.anti
#   OBJECTS   the dev objects of the standard library, separated by commas
#   WORK      a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

string(REPLACE "," ";" objects "${OBJECTS}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})

set(trap "trap: index out of bounds: index 28, length 2 at trap_signal\\.anti:[0-9]+:[0-9]+\n")
string(CONCAT frames "module 0 [^\n]*\n(module [^\n]*\n)*"
                     "(0x[0-9a-f]+ [^\n]*\n)+")

if(CASE STREQUAL "damage")
    foreach(run RANGE 1 20)
        program_expect(damage COMMAND "${WORK}/dev" damage ABORTS TIMEOUT 10
                       ERR_MATCH "^${trap}${frames}$")
    endforeach()
    return()
endif()

# The start of the program allocates before the handler is there, and the
# signal does nothing then. The program makes fewer than 24 allocations.
set(ENV{ANTI_FAULT_RUN} "kill -WINCH $PPID")
set(ended 0)
foreach(n RANGE 1 24)
    set(ENV{ANTI_FAULT} "alloc:${n}:RUN")
    execute_process(COMMAND "${WORK}/dev" ${CASE} RESULT_VARIABLE code
                    OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 10)
    if(code STREQUAL "0" AND err STREQUAL "")
        continue()
    endif()
    if(CASE STREQUAL "trap" AND code STREQUAL "Subprocess aborted" AND
       err MATCHES "^${trap}${frames}$")
        math(EXPR ended "${ended} + 1")
    elseif(CASE STREQUAL "exit" AND code STREQUAL "28" AND
           err STREQUAL "error 28: a signal came\n")
        math(EXPR ended "${ended} + 1")
    else()
        message(FATAL_ERROR "a signal in allocation ${n} gave `${code}`\n"
                            "standard error:\n${err}")
    endif()
endforeach()
if(ended LESS 2)
    message(FATAL_ERROR "the handler ended the program in ${ended} runs")
endif()
