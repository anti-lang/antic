# The checks of anti.thread that a program meets while it runs, in a dev
# build, a release build and a build of --memory-checks. The source is
# tests/traps/thread.anti, whose argument names the case. A dev build stops a
# chunk of no element, a lock that its thread holds and a `send` on a closed
# channel, and reports two locks taken in opposite orders and a job that
# nothing joined. A release build takes a size below 1 as 1 and records no
# lock. A stale job ends the program in both. [B-1] Run with cmake -P and
# these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   ROOT      the directory tests
#   STD_OBJECTS  the dev objects of the standard library, separated by commas
#   MEMORY    ON where the target has the memory checks
#   WORK      a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
string(REPLACE "," ";" objects "${STD_OBJECTS}")
set(source "${ROOT}/traps/thread.anti")
set(library "${ROOT}/traps/thread_lib.anti")
set(program "${source}" -I "${WORK}")
file(MAKE_DIRECTORY "${WORK}/traps")
antic_build(-c --runtime "${RUNTIME}" -I "${ROOT}"
            -o "${WORK}/traps/thread_lib.antl" "${library}")
antic_build(--dev --runtime "${RUNTIME}" -I "${ROOT}"
            -o "${WORK}/thread_lib" "${library}")
antic_program("${WORK}/release" ${program})
list(APPEND objects "${WORK}/thread_lib.o")
antic_program("${WORK}/dev" ${program} --dev ${objects})
set(builds release dev)
set(checked dev)
if(MEMORY)
    antic_program("${WORK}/memory" ${program} --dev --memory-checks ${objects})
    list(APPEND builds memory)
    list(APPEND checked memory)
endif()

# The frames of a trap, each an address and its place in a module.
string(CONCAT frames "module 0 [^\n]*\n(module [^\n]*\n)*"
                     "(0x[0-9a-f]+ [^\n]*\n)+")

# A case that stops at a check of a dev build with the line.
function(stops case out line)
    foreach(build IN LISTS checked)
        program_expect("${build} ${case}" COMMAND "${WORK}/${build}" ${case}
                       ABORTS OUT "${case}\n${out}" ERR_MATCH "^${line}$")
    endforeach()
endfunction()

# A case that ends a release build with the line.
function(ends case out line)
    program_expect("release ${case}" COMMAND "${WORK}/release" ${case}
                   ABORTS OUT "${case}\n${out}" ERR "anti: ${line}\n")
endfunction()

# [K-4].
stops(size "" "trap: a chunk of `parallel` holds 1 element or more: value 0 at [^\n]*thread.anti:54:14\n${frames}")
program_expect("release size" COMMAND "${WORK}/release" size STATUS 3
               OUT "size\n3 1\nend\n")

# [K-7].
stops(held ""
      "trap: the lock is held by this thread at [^\n]*thread.anti:71:4\n${frames}")

# [K-4], [K-7] and [K-11] in the copies of generics that a library file
# holds. The checks stand in the library, whose lines the texts name.
stops(size_in_a_library "" "trap: a chunk of `parallel` holds 1 element or more: value 0 at [^\n]*thread_lib.anti:10:14\n${frames}")
stops(held_in_a_library ""
      "trap: the lock is held by this thread at [^\n]*thread_lib.anti:20:3\n${frames}")
foreach(build IN LISTS checked)
    program_expect("${build} orders_in_a_library"
                   COMMAND "${WORK}/${build}" orders_in_a_library
                   STATUS 3 OUT "orders_in_a_library\nend\n"
                   ERR_MATCH "^anti: the lock of `inner` taken after `outer` at [^\n]*thread_lib.anti:28, and before it at [^\n]*thread_lib.anti:28\n$")
endforeach()

# [K-8].
stops(closed "" "trap: `send` on a closed channel\n${frames}")
ends(closed "" "`send` on a closed channel")

# [K-5] [LIB-2]. A second join, the handle of a job of another result and the empty
# handle.
foreach(case joined_twice other_result empty)
    set(out "")
    if(case STREQUAL "joined_twice")
        set(out "3\n")
    endif()
    stops(${case} "${out}" "trap: stale handle in `Job.join`\n${frames}")
    ends(${case} "${out}" "stale handle in `Job.join`")
endforeach()

# [K-11]. The report comes once, with both places, and the program goes on. A
# release build has none.
foreach(build IN LISTS checked)
    program_expect("${build} orders" COMMAND "${WORK}/${build}" orders
                   STATUS 3 OUT "orders\nend\n"
                   ERR_MATCH "^anti: the lock of `queue` taken after `stats` at [^\n]*thread.anti:80, and before it at [^\n]*thread.anti:33\n$")
endforeach()
program_expect("release orders" COMMAND "${WORK}/release" orders STATUS 3
               OUT "orders\nend\n")

# [K-10] [LIB-3]. The program ends while a worker waits for good, and a dev
# build reports the job.
program_expect("release never_joined" COMMAND "${WORK}/release" never_joined
               STATUS 3 OUT "never_joined\n")
foreach(build IN LISTS checked)
    program_expect("${build} never_joined" COMMAND "${WORK}/${build}"
                   never_joined STATUS 3 OUT "never_joined\n"
                   ERR "anti: a `Job` was never joined\n")
endforeach()
