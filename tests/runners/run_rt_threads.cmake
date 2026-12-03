# The worker pool of the runtime, src/rt/threads.c, through the cases of
# tests/unit/test_threads.c. Each case runs on the sizes of pool that its
# call of `runs` names, from one thread to those of the machine, and prints
# nothing when it ends well. The case ends_with_a_job leaves a job running,
# which the end of the program does not wait for. A case with a fault runs
# on four threads with the variable ANTI_FAULT of src/rt/fault.h, which
# refuses the memory of the results, of a thread or of a job, or the start
# of a thread. Run with cmake -P and these values:
#   PROGRAM  rt_threads_tests, built from tests/unit/test_threads.c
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

# The case on a pool of threads, or on that of the machine for `machine`.
function(runs case)
    foreach(threads IN LISTS ARGN)
        set(option "--anti.threads=${threads}")
        if(threads STREQUAL "machine")
            set(option "")
        endif()
        program_expect("rt_threads_${case}_${threads}"
                       COMMAND "${PROGRAM}" ${case} ${option}
                       TIMEOUT ${limit})
    endforeach()
endfunction()

runs(chunks 1 2 4 machine)
runs(chunks_of_the_option 3)
runs(chunks_of_the_machine machine)
runs(chunks_in_a_chunk 1 2 4)
runs(chunks_at_once 2 4)
runs(jobs 1 2 4 machine)
runs(job_of_nothing 1 4)
runs(jobs_in_a_job 1 2 4)
runs(jobs_at_once 4)
runs(jobs_of_chunks 1 2 4)
runs(joiner_beside_a_caller 6)
runs(several_callers 1 2 4)
runs(ends_with_a_job 2)
program_expect("rt_threads_too_large" COMMAND "${PROGRAM}" too_large ${ends}
    ERR "anti: the results of 4 chunks of 2305843009213693951 bytes each do not fit in memory\n")

# The case on a pool of four threads without what fault names. It aborts with
# the line after `anti: `, or ends well without a line. The program takes the
# first monitor for itself.
function(refused case fault)
    set(ENV{ANTI_FAULT} "${fault}")
    string(REGEX REPLACE ":[A-Z]+$" "" name "${fault}")
    set(expect "")
    if(ARGC GREATER 2)
        set(expect ${ends} ERR "anti: ${ARGV2}\n")
    endif()
    program_expect("rt_threads_${case}_refused_${name}"
                   COMMAND "${PROGRAM}" ${case} --anti.threads=4 ${expect}
                   TIMEOUT ${limit})
    unset(ENV{ANTI_FAULT})
endfunction()

refused(chunks alloc:2:ENOMEM "out of memory for the results of 4 chunks")
refused(chunks alloc:3:ENOMEM "out of memory for the start of a thread")
refused(chunks thread:1:EAGAIN)
refused(chunks thread:2:EAGAIN)
refused(jobs alloc:2:ENOMEM "out of memory for a job")
refused(jobs alloc:3:ENOMEM "out of memory for the arguments of a job")
refused(jobs alloc:4:ENOMEM "out of memory for the result of a job")
refused(jobs thread:1:EAGAIN)
