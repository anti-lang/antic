# --memory-checks finds memory errors while the program runs. Run with
# cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/memory_checks.anti
#   WORK      a directory for the files
#   HOST      the host target
#
# A build without the option carries no check, and a build with it
# carries the checks, for the host or, on a windows-arm64 host, for
# windows-x86_64. windows-arm64 refuses the option with its message, and
# a windows-arm64 host reports the test skipped after that check, since
# it has no runtime of AddressSanitizer. The module that links gets the
# options hook and the function that marks the blocks of the runtime as
# kept, except on Windows, whose runtime has no leak check. On every
# other host a build with the option reports a read after free, a read and
# a write after delete, a double free, a write past the end of a heap block
# and a free of memory that `alloc` did not give, in the heap, in an object and
# outside the heap, each ending the program with status 1, and on macOS and Linux a leak and the node that `=` into an
# `own` field loses. The clean case compiles a
# pattern literal, and runs to its end with the leak check on and no
# report. On macOS each report names the function
# of the program that made the error.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(MAKE_DIRECTORY "${WORK}")

set(checked "${HOST}")
if(HOST STREQUAL "windows-arm64")
    set(checked windows-x86_64)
endif()
antic_build(--target ${checked} --runtime "${RUNTIME}" -S -o
            "${WORK}/memory_checks_off.s" "${SOURCE}")
file(READ "${WORK}/memory_checks_off.s" assembly)
if(assembly MATCHES "__asan_|anti_rt_leaks_start")
    message(FATAL_ERROR "a build without --memory-checks carries a check")
endif()
antic_build(--memory-checks --target ${checked} --runtime "${RUNTIME}" -S -o
            "${WORK}/memory_checks_on.s" "${SOURCE}")
file(READ "${WORK}/memory_checks_on.s" assembly)
if(NOT assembly MATCHES "__asan_loadN" OR
   NOT assembly MATCHES "__asan_storeN")
    message(FATAL_ERROR "a build with --memory-checks carries no check")
endif()

# The hook of the options and the marking of the runtime's blocks, which
# the linking module of each target carries or lacks.
foreach(target linux-x86_64 macos-arm64 windows-x86_64)
    antic_build(--memory-checks --target ${target} --runtime "${RUNTIME}" -S -o
                "${WORK}/memory_checks_${target}.s" "${SOURCE}")
    file(READ "${WORK}/memory_checks_${target}.s" assembly)
    set(found OFF)
    if(assembly MATCHES "__asan_default_options" AND
       assembly MATCHES "anti_rt_memory_kept" AND
       assembly MATCHES "__lsan_ignore_object" AND
       assembly MATCHES "anti_rt_leaks_start")
        set(found ON)
    endif()
    if(target MATCHES "^windows" AND
       (assembly MATCHES "__asan_default_options" OR
        assembly MATCHES "anti_rt_memory_kept" OR
        assembly MATCHES "anti_rt_leaks_start"))
        message(FATAL_ERROR "${target} asks for a leak check its runtime "
                            "does not have")
    elseif(NOT target MATCHES "^windows" AND NOT found)
        message(FATAL_ERROR "${target} carries no options hook or no "
                            "marking of the kept blocks or no leak check")
    endif()
    # A report walks the Anti frames by their frame pointers, so the
    # options ask for the fast unwinder. llc writes them as one `.asciz`
    # line after their label.
    if(NOT target MATCHES "^windows")
        set(options "")
        if(assembly MATCHES
           "memory_check_options:[^\n]*\n[ \t]*\\.asciz[ \t]+\"([^\"]*)\"")
            set(options "${CMAKE_MATCH_1}")
        endif()
        if(NOT options MATCHES "(^|:)fast_unwind_on_fatal=1(:|$)")
            message(FATAL_ERROR "${target} does not ask for the fast "
                                "unwinder of a report: `${options}`")
        endif()
    endif()
endforeach()

antic_run(status ignored_out err COMMAND --memory-checks --target windows-arm64
          --runtime "${RUNTIME}" -S -o "${WORK}/memory_checks_arm.s"
          "${SOURCE}")
if(status EQUAL 0 OR NOT err STREQUAL
   "antic: `--memory-checks` is not available for windows-arm64\n")
    message(FATAL_ERROR "windows-arm64 exited with ${status} and printed "
                        "`${err}`")
endif()

if(HOST STREQUAL "windows-arm64")
    message("SKIP: windows-arm64 has no runtime of AddressSanitizer")
    return()
endif()

set(program "${WORK}/memory_checks_run")
antic_build(--memory-checks --runtime "${RUNTIME}" -o
            "${program}" "${SOURCE}")

# The names of the frames come from the symbolizer of the runtime, which
# has one on macOS alone. `anti run` puts the report through Anti's
# symbolizer on the other hosts, which run_anti_memory_checks.cmake checks.
# Release mode may inline a case into main, so the frame names the case or
# main, under the name anti.rt.main that shares its address. See the entry
# on inlined frames in docs/decisions.md.
foreach(case read_after_free read_after_delete write_after_delete free_twice
        write_past_end free_inside free_part free_text free_bytes free_cell free_marked
        free_field free_interface kept lost_by_assign)
    set(in_${case} "(in anti\\.rt\\.main|in memory_checks\\.${case})")
endforeach()
function(reports case)
    program_expect("memory checks ${case}" COMMAND "${program}" ${case}
                   STATUS 1 ANY_ERR)
    set(err "${program_stderr}")
    foreach(pattern IN LISTS ARGN)
        if(NOT HOST MATCHES "^macos" AND
           pattern MATCHES "in (memory_checks|anti\\\\.rt)")
            continue()
        endif()
        if(NOT err MATCHES "${pattern}")
            message(FATAL_ERROR "${case} printed no "
                                "`${pattern}`:\n${err}")
        endif()
    endforeach()
endfunction()

reports(use_after_free
    "ERROR: AddressSanitizer: heap-use-after-free"
    "READ of size 8"
    "#0 0x[0-9a-f]+ ${in_read_after_free}")
reports(use_after_delete
    "ERROR: AddressSanitizer: heap-use-after-free"
    "READ of size 8"
    "#0 0x[0-9a-f]+ ${in_read_after_delete}")
reports(write_after_delete
    "ERROR: AddressSanitizer: heap-use-after-free"
    "WRITE of size 8"
    "#0 0x[0-9a-f]+ ${in_write_after_delete}")
reports(double_free
    "ERROR: AddressSanitizer: attempting double-free"
    "${in_free_twice}")
reports(overflow
    "ERROR: AddressSanitizer: heap-buffer-overflow"
    "WRITE of size 8"
    "#0 0x[0-9a-f]+ ${in_write_past_end}")
# [B-7] names a free of memory that `alloc` did not give.
reports(foreign
    "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed"
    "${in_free_inside}")
reports(part
    "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed"
    "${in_free_part}")
# A literal and a module variable lie outside the heap, where the check before
# the `free` reports them. The byte before `marked` reads as the state of a
# block, so its report is the one of the check itself.
foreach(case_function "literal,free_text" "literal_part,free_bytes"
        "variable,free_cell")
    string(REPLACE "," ";" case_function "${case_function}")
    list(GET case_function 0 case)
    list(GET case_function 1 function)
    reports(${case}
        "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed"
        " #1 0x[0-9a-f]+ ${in_${function}}"
        "SUMMARY: AddressSanitizer: bad-free")
endforeach()
reports(marked
    "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed"
    "${in_free_marked}"
    "SUMMARY: AddressSanitizer: bad-free")
# A class value inside an object, which the runtime deletes and reports before
# its teardown. The field before it reads as the state of a block as well.
foreach(case field interface)
    reports(${case}
        "ERROR: AddressSanitizer: attempting free on address which was not malloc\\(\\)-ed"
        "${in_free_${case}}"
        "is located 24 bytes inside of 40-byte region"
        "SUMMARY: AddressSanitizer: bad-free")
endforeach()
if(NOT HOST MATCHES "^windows")
    reports(leak
        "ERROR: LeakSanitizer: detected memory leaks"
        "Direct leak of 8 byte\\(s\\) in 1 object\\(s\\) allocated from:"
        "allocated from:\n[^\n]*malloc[^\n]*\n[^\n]*${in_kept}"
        "SUMMARY: AddressSanitizer: 8 byte\\(s\\) leaked in 1 allocation\\(s\\)")
    # [M-9]: `=` into an `own` field frees nothing, so the node it held is
    # lost.
    reports(lost_by_assign
        "ERROR: LeakSanitizer: detected memory leaks"
        "Direct leak of 16 byte\\(s\\) in 1 object\\(s\\) allocated from:"
        "allocated from:\n[^\n]*malloc[^\n]*\n[^\n]*${in_lost_by_assign}"
        "SUMMARY: AddressSanitizer: 16 byte\\(s\\) leaked in 1 allocation\\(s\\)")
endif()

# The leak check is on: the runtime marks the arguments, the environment
# and the pattern literal as kept until exit.
program_expect("memory checks clean" COMMAND "${program}" clean)
