# One way a program of --memory-checks ends. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/memory_checks_status.anti
#   WAY       main, exit or c_exit: the return of `main`, anti.io.exit or
#             the exit of C
#   GIVEN     the status the program gives
#   BLOCK     lost, reading, large, freed or at_exit: the fate of its one
#             heap block. reading loses it while a thread holds the lock of a
#             stream of C, and large after 5000 lines of 21 bytes each
#   WORK      a directory for the files
#   HOST      the host target
#
# A program that loses its block reports it once and ends with 1. The other
# two end with GIVEN and write nothing on the standard error. The program
# ends with a text without a line break in the buffer of its standard
# output, which is a file here, and the whole text comes out in every case.

cmake_minimum_required(VERSION 3.21)

if(HOST MATCHES "^windows")
    message("SKIP: the runtime of AddressSanitizer of ${HOST} has no leak check")
    return()
endif()
file(MAKE_DIRECTORY "${WORK}")

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

set(program "${WORK}/memory_checks_status")
antic_build(--memory-checks --runtime "${RUNTIME}" -o "${program}" "${SOURCE}")

if(NOT BLOCK MATCHES "^(lost|reading|large)$")
    program_expect("the program" COMMAND "${program}" ${WAY} ${GIVEN} ${BLOCK}
                   STATUS ${GIVEN} OUT "printed before the end")
    return()
endif()
set(printed "printed before the end")
if(BLOCK STREQUAL "large")
    string(REPEAT "a line of the output\n" 5000 lines)
    string(PREPEND printed "${lines}")
endif()
program_expect("the program" COMMAND "${program}" ${WAY} ${GIVEN} ${BLOCK}
               STATUS 1 OUT "${printed}" ANY_ERR TIMEOUT 30)
string(REGEX MATCHALL "ERROR: LeakSanitizer: detected memory leaks\n" reports
       "${program_stderr}")
list(LENGTH reports count)
if(NOT count EQUAL 1 OR NOT program_stderr MATCHES
   "SUMMARY: AddressSanitizer: 8 byte\\(s\\) leaked in 1 allocation\\(s\\)\\.\n")
    message(FATAL_ERROR "the program wrote ${count} reports, and the test "
                        "expects one of one block:\n${program_stderr}")
endif()
