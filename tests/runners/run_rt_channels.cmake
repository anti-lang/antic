# The channels of the runtime, src/rt/sync.c, through the cases of
# tests/unit/test_channels.c. A case that ends well prints nothing. A send on
# a closed channel aborts, a waiting one included, and so do a channel
# without room and an operation on none. A case with a fault runs with the
# variable ANTI_FAULT of src/rt/fault.h, which refuses the memory of the ring
# or of the monitor, or a part of the monitor. Run with cmake -P and these
# values:
#   PROGRAM  rt_channels_tests, built from tests/unit/test_channels.c
#   WORK     a directory this run writes into
#
# DESIGN: abort() of the C runtime that the programs of the tests link on
# Windows ends the process with the status 3, where the runtime of an Anti
# program fails fast. A case there expects that status and the message. No
# part of a monitor can be refused there, so the cases of the kind lock
# run elsewhere alone.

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

foreach(case order copies full empty close_keeps_the_values
        close_wakes_the_receivers several)
    program_expect("rt_channels_${case}" COMMAND "${PROGRAM}" ${case}
                   TIMEOUT ${limit})
endforeach()

# A case that aborts with the line.
function(stops case line)
    program_expect("rt_channels_${case}" COMMAND "${PROGRAM}" ${case} ${ends}
                   ERR "${line}\n" TIMEOUT ${limit})
endfunction()

stops(close_ends_a_waiting_sender "trap: `send` on a closed channel")
stops(send_after_close "trap: `send` on a closed channel")
stops(no_room "anti: a channel holds one value or more, and this one was made for 0")
stops(room_below_zero
      "anti: a channel holds one value or more, and this one was made for -3")
stops(too_large
      "anti: out of memory for a channel of 1152921504606846975 values")
stops(send_without_a_queue "anti: `send` on a channel that holds no queue")
stops(recv_without_a_queue "anti: `recv` on a channel that holds no queue")
stops(close_without_a_queue "anti: `close` on a channel that holds no queue")

# The case order without the memory or the lock that fault names. The
# program takes the first monitor for itself.
function(refused fault line)
    set(ENV{ANTI_FAULT} "${fault}")
    string(REGEX REPLACE ":[A-Z]+$" "" name "${fault}")
    program_expect("rt_channels_refused_${name}" COMMAND "${PROGRAM}" order
                   ${ends} ERR "anti: ${line}\n" TIMEOUT ${limit})
    unset(ENV{ANTI_FAULT})
endfunction()

refused(alloc:2:ENOMEM "out of memory for a channel of 3 values")
refused(alloc:3:ENOMEM "out of memory for a lock")
if(NOT CMAKE_HOST_WIN32)
    foreach(part 4 5 6)
        refused(lock:${part}:EAGAIN "no mutex for a channel")
    endforeach()
endif()
