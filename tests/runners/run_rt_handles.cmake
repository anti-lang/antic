# The table of the handles, src/rt/handle.c, through the cases of
# tests/unit/test_handle.c. A case that ends well prints what it closed at
# exit, and a stale handle aborts with the line of the trap. A case with a
# fault runs with the variable ANTI_FAULT of src/rt/fault.h, which refuses
# the place of the exit function, the first room of the table or its growth.
# Run with cmake -P and these values:
#   PROGRAM  rt_handles_tests, built from tests/unit/test_handle.c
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
# The time a case may take. One that waits for good stops there.
set(limit 60)

foreach(case values no_room_taken grows threads)
    program_expect("rt_handles_${case}" COMMAND "${PROGRAM}" ${case}
                   TIMEOUT ${limit})
endforeach()

program_expect("rt_handles_close_at_exit" COMMAND "${PROGRAM}" close_at_exit
               OUT "close four\nclose three\nclose one\n"
               ERR "anti: a `Reel` was never closed\n" TIMEOUT ${limit})
program_expect("rt_handles_close_opens" COMMAND "${PROGRAM}" close_opens
               OUT "close two\nclose the one of a close\nclose one\n"
               TIMEOUT ${limit})
program_expect("rt_handles_open_at_exit" COMMAND "${PROGRAM}" open_at_exit
               OUT "close one\nlate\nclose two\n" TIMEOUT ${limit})

# Two other threads use the handle that the exit closes. The program ends
# with the status it gave.
program_expect("rt_handles_used_at_exit" COMMAND "${PROGRAM}" used_at_exit
               STATUS 3 OUT "close one\n" TIMEOUT ${limit})

# A case that ends at the operation with a stale handle.
function(stale case operation)
    program_expect("rt_handles_stale_${case}" COMMAND "${PROGRAM}"
                   stale_${case} ${ends}
                   ERR "trap: stale handle in `${operation}`\n"
                   TIMEOUT ${limit})
endfunction()

foreach(case closed reopened empty empty_without_a_table kind below
        below_without_a_table past_the_end not_open_yet)
    stale(${case} "Lamp.on")
endforeach()
stale(closed_twice "Lamp.unload")
program_expect("rt_handles_stale_in_a_close" COMMAND "${PROGRAM}"
               stale_in_a_close ${ends} OUT "close one\n"
               ERR "trap: stale handle in `Lamp.on`\n" TIMEOUT ${limit})

# A case whose memory the fault refuses.
function(refused case fault text)
    set(ENV{ANTI_FAULT} "${fault}")
    program_expect("rt_handles_refused_${text}" COMMAND "${PROGRAM}" ${case}
                   ${ends} ERR "anti: out of memory for the ${text}\n"
                   TIMEOUT ${limit})
    unset(ENV{ANTI_FAULT})
endfunction()

refused(values alloc:1:ENOMEM "close of the handles")
refused(values alloc:2:ENOMEM "table of the handles")
refused(grows alloc:3:ENOMEM "table of the handles")
# Entries that open and close in turn ask for no memory after the first.
set(ENV{ANTI_FAULT} "alloc:3:ENOMEM")
program_expect("rt_handles_no_more_room" COMMAND "${PROGRAM}" no_room_taken
               TIMEOUT ${limit})
unset(ENV{ANTI_FAULT})
