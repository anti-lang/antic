# The record of the lock orders of a dev build, src/rt/lock.c, through the
# cases of tests/unit/test_lock.c. Each case is compared with the whole text
# it reports: a pair of locks taken in opposite orders once, with both
# places, and nothing for a ring of three locks, for a lock that its owner
# ended or for the locks past the 32nd. A thread that takes a lock it holds
# aborts, and so does one whose record has no memory. Run with cmake -P and
# these values:
#   PROGRAM  rt_lock_tests, built from tests/unit/test_lock.c
#   WORK     a directory this run writes into
#
# DESIGN: abort() of the C runtime that the programs of the tests link on
# Windows ends the process with the status 3, where the runtime of an Anti
# program fails fast. A case there expects that status and the message.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(ends ABORTS)
if(CMAKE_HOST_WIN32)
    set(ends STATUS 3)
endif()

# The report of a conflict: the lock name taken after another at <taken>, and
# before it at <before>.
function(conflict out name after taken before)
    set(${out} "anti: the lock of `${name}` taken after `${after}` at ${taken}, and before it at ${before}\n"
        PARENT_SCOPE)
endfunction()

conflict(threads red blue backward:2 forward:2)
program_expect("rt_lock_two_threads" COMMAND "${PROGRAM}" two_threads
               ERR "${threads}")
conflict(first red blue once:4 once:2)
conflict(second red green once:12 once:10)
program_expect("rt_lock_once" COMMAND "${PROGRAM}" once
               ERR "${first}${second}")
conflict(grown many many back:0 grow:1)
program_expect("rt_lock_grows" COMMAND "${PROGRAM}" grows ERR "${grown}")
foreach(case excludes ring destroyed given_out_of_order deep
        without_a_place)
    program_expect("rt_lock_${case}" COMMAND "${PROGRAM}" ${case})
endforeach()
program_expect("rt_lock_same_twice" COMMAND "${PROGRAM}" same_twice ${ends}
    ERR "trap: the lock is held by this thread at twice:3:7\n")
program_expect("rt_lock_no_memory" COMMAND "${PROGRAM}" no_memory ${ends}
               ERR "anti: out of memory for the order of the locks\n")
