# --memory-checks finds the bad free of a text that is no heap text under an
# `own` place, by M-10, in a release build and in a dev build. Run with cmake
# -P and these values:
#   ANTIC        the antic executable
#   RUNTIME      the runtime archive
#   SOURCE       tests/traps/memory_checks_own_text.anti
#   KIND         the text, which is the second argument of the program
#   STD_OBJECTS  the dev objects of the standard library, separated by commas
#   WORK         a directory this run writes into
#   HOST         the host target
#
# The program deletes the text in each place: an `own` field, a list under
# `own` and a `delete` of its own. A run ends with status 1, and its report
# names a free of memory that malloc did not give. With KIND `heap` each run
# ends with 0 and reports nothing. windows-arm64 has no runtime of
# AddressSanitizer, so the test reports itself skipped there.

cmake_minimum_required(VERSION 3.21)

if(HOST STREQUAL "windows-arm64")
    message("SKIP: windows-arm64 has no runtime of AddressSanitizer")
    return()
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" objects "${STD_OBJECTS}")
antic_program("${WORK}/release" "${SOURCE}" --memory-checks)
antic_program("${WORK}/dev" "${SOURCE}" --dev --memory-checks ${objects})

foreach(build release dev)
    foreach(place in_a_field in_a_list by_hand)
        set(case "${build} ${place} ${KIND}")
        if(KIND STREQUAL "heap")
            program_expect("${case}" COMMAND "${WORK}/${build}" ${place}
                           ${KIND})
            continue()
        endif()
        program_expect("${case}" COMMAND "${WORK}/${build}" ${place} ${KIND}
                       STATUS 1 ANY_ERR)
        if(NOT program_stderr MATCHES "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed")
            message(FATAL_ERROR "${case} reported no bad free:\n"
                                "${program_stderr}")
        endif()
    endforeach()
endforeach()
