# The record of the lock orders of a dev build, src/rt/lock.c, through the
# cases of tests/unit/test_lock.c. Each case is compared with the whole text
# it reports: a pair of locks taken in opposite orders once, with the four
# sites, and nothing for a ring of three locks, for a lock that its owner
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

# The report of a conflict: the lock taken at <taken> while the one of
# <held> is held, after the one of <held_before> was held and the other
# taken at <taken_before>.
function(conflict out taken held taken_before held_before)
    string(CONCAT line
        "anti: two locks are taken in opposite orders and can deadlock: "
        "${taken} takes one while holding the one of ${held}, and "
        "${taken_before} takes that one while holding the one of "
        "${held_before}\n")
    set(${out} "${line}" PARENT_SCOPE)
endfunction()

conflict(threads backward:2 backward:1 forward:2 forward:1)
program_expect("rt_lock_two_threads" COMMAND "${PROGRAM}" two_threads
               ERR "${threads}")
conflict(first once:4 once:3 once:2 once:1)
conflict(second once:12 once:11 once:10 once:9)
program_expect("rt_lock_once" COMMAND "${PROGRAM}" once
               ERR "${first}${second}")
conflict(grown back:0 back:1 grow:1 grow:0)
program_expect("rt_lock_grows" COMMAND "${PROGRAM}" grows ERR "${grown}")
foreach(case excludes ring destroyed given_out_of_order deep)
    program_expect("rt_lock_${case}" COMMAND "${PROGRAM}" ${case})
endforeach()
program_expect("rt_lock_same_twice" COMMAND "${PROGRAM}" same_twice ${ends}
    ERR "anti: twice:3 takes a Mutex that its thread holds since twice:1\n")
program_expect("rt_lock_no_memory" COMMAND "${PROGRAM}" no_memory ${ends}
               ERR "anti: out of memory for the order of the locks\n")
