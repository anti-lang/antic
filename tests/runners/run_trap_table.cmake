# An object whose table is zero traps with the name of its class, which has
# the path of its module. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/table.anti
#   WORK      a directory for the files
#
# delete is a call into the runtime, which checks in every mode, and so does
# the teardown of a class value held inline. A dispatch and `as?` check in
# dev mode, and release mode keeps the raw load.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

function(traps build case class)
    program_expect("table ${build} ${case}"
                   COMMAND "${WORK}/table_${build}" ${case} ABORTS
                   ERR "anti: table not set: the object is no table.${class}\n")
endfunction()

# The check that antic writes before a dispatch and `as?`, at its place.
function(checks case place)
    program_expect("table dev ${case}"
                   COMMAND "${WORK}/table_dev" ${case} ABORTS ERR_MATCH
                   "^trap: table not set: the object is no table.Shape at table.anti:${place}\nmodule 0 ")
endfunction()

file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/table_release" "${SOURCE}")
antic_program("${WORK}/table_dev" "${SOURCE}" --dev)
traps(release delete Square)
traps(dev delete Square)
checks(call 73:10)
checks(as? 75:11)
traps(release inline Part)
traps(dev inline Part)

antic_build(--runtime "${RUNTIME}" -S -o "${WORK}/release.s" "${SOURCE}")
# The function run holds the dispatch and `as?`, and release mode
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
