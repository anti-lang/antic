# Threads that trap at one time write whole lines: a trap stands on a line of
# its own, and no other thread writes within it. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/trap_threads.anti, whose four threads trap
#   OBJECTS   the dev objects of the standard library, separated by commas
#   WORK      a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

string(REPLACE "," ";" objects "${OBJECTS}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/dev" "${SOURCE}" --dev ${objects})

set(trap "trap: index out of bounds: index [4-7], length 2 at trap_threads\\.anti:11:17")
set(module "module [0-9]+ [^ ]+ 0x[0-9a-f]+ [^\n]+")
set(frame "0x[0-9a-f]+ [0-9]+\\+0x[0-9a-f]+")

# One run in thirteen mixed two traps while a trap took three writes, so 200
# runs meet the mix.
foreach(run RANGE 1 200)
    program_expect(threads COMMAND "${WORK}/dev" ABORTS TIMEOUT 60 ERR_MATCH
        "^${trap}\n((${trap}|${module}|${frame}( [^\n]+)?)\n)*$")
endforeach()
