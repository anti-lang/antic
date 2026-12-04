# An object whose table is zero traps with the name of its class. Run with
# cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/table.anti, or tests/traps/table_copy.anti
#   COPY      ON for tests/traps/table_copy.anti, the copy of a holder
#   WORK      a directory for the files
#
# delete is a call into the runtime, which checks in every mode, and so do
# the teardown and the copy of a class value held inline. A dispatch, `is`
# and `as` check in dev mode, and release mode keeps the raw load.
#
# The copy stands in a program of its own, since release mode inlines it
# into main, which the check below reads. It runs as a test of its own,
# trap_table_copy, so the two halves run side by side: macOS checks every
# new executable on its first run, and the four of one test took it past
# 10 s.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

function(traps build case class)
    program_expect("table ${build} ${case}"
                   COMMAND "${WORK}/table_${build}" ${case} ABORTS
                   ERR "table not set: the object is no ${class}\n")
endfunction()

file(MAKE_DIRECTORY "${WORK}")
if(COPY)
    antic_program("${WORK}/table_copy_release" "${SOURCE}")
    antic_program("${WORK}/table_copy_dev" "${SOURCE}" --dev)
    foreach(build release dev)
        program_expect("table copy ${build}"
                       COMMAND "${WORK}/table_copy_${build}" ABORTS
                       ERR "table not set: the object is no Part\n")
    endforeach()
    return()
endif()
antic_program("${WORK}/table_release" "${SOURCE}")
antic_program("${WORK}/table_dev" "${SOURCE}" --dev)
traps(release delete Square)
traps(dev delete Square)
foreach(case call is as)
    traps(dev ${case} Shape)
endforeach()
traps(release inline Part)
traps(dev inline Part)

antic_build(--runtime "${RUNTIME}" -S -o "${WORK}/release.s" "${SOURCE}")
# The function run holds the dispatch, `is` and `as`, and release mode
# inlines it into main. The teardown of Holder, a function of its own,
# checks in every mode. The body of main runs from
# its label to the comment llc writes after every function.
#
# Each host spells the label its own way: `table.main:` on ELF,
# `_table.main:` on Mach-O and `_A5table_main:` on COFF, which writes the
# last segment of a dotted name after an `_`. The character class takes
# the dot and the underscore, so one pattern reads every host.
file(READ "${WORK}/release.s" release)
string(REGEX MATCH "table[._]main:.*" main "${release}")
string(FIND "${main}" "-- End function" end)
if(NOT end EQUAL -1)
    string(SUBSTRING "${main}" 0 ${end} main)
endif()
if(main STREQUAL "" OR end EQUAL -1 OR
   main MATCHES "anti_rt_table_unset")
    message(FATAL_ERROR "release mode checks a table in a dispatch")
endif()
