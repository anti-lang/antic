# The memory checks of `anti run`, `anti test` and `anti build`, on and
# off. Run with cmake -P and these values:
#   ANTI      the anti executable
#   CASE      the case to run, one of the list below
#   RUNTIME   the runtime archive
#   SHELF     tests/traps/memory_checks_shelf.anti
#   HOST      the target name of this host
#   EXE       the suffix of a program of this host
#   WORK      a directory this run writes into
#
# The cases, by [B-7], [TOOL-3], [TOOL-4] and [TOOL-6] of docs/v2-spec.md:
#   run                    `run` reports the blocks the program loses
#   run_status             and ends with 1 when the program returns 5
#   run_memory_checks      so does `run --memory-checks`
#   run_no_memory_checks   `run --no-memory-checks` reports nothing
#   run_release            `run --release` reports nothing
#   run_release_no_memory_checks
#                          and neither does it with the option beside it
#   run_then_build         `build` after `run` writes a program without the
#                          checks, although the one that stands has them
#   build                  the program of `build` has no checks
#   build_memory_checks    the program of `build --memory-checks` has them
#   test                   `test` reports the block a test loses
#   test_memory_checks     so does `test --memory-checks`
#   test_no_memory_checks  `test --no-memory-checks` reports nothing
#   test_release           `test --release` reports nothing
#   test_release_no_memory_checks
#                          and neither does it with the option beside it
#   test_files             `test -I` over one file reports as well
#   test_files_no_memory_checks
#                          and not with the option
#
# The project holds SHELF as a library module and a program that calls it.
# Both functions of SHELF lose a block and give a right value.
#
# DESIGN: every case compares the whole standard output, which the program
# or the tests write with the checks and without them. A run that reports
# nothing must also end with 0 and write nothing on the standard error. A
# tool that crashes, or that runs no program, fails every case.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

foreach(value ANTI CASE RUNTIME SHELF HOST WORK)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "${value} is not set")
    endif()
endforeach()
if(HOST MATCHES "^windows")
    message("SKIP: the runtime of AddressSanitizer of ${HOST} has no leak check")
    return()
endif()

file(REMOVE_RECURSE "${WORK}")
set(project "${WORK}/project")
write_bytes("${project}/anti.toml"
            "[package]\nname = \"memcheck.demo\"\nversion = \"0.1.0\"\n")
file(MAKE_DIRECTORY "${project}/src/memcheck")
file(COPY_FILE "${SHELF}" "${project}/src/memcheck/shelf.anti")
write_bytes("${project}/src/memcheck/demo.anti"
            "//! A program that calls both functions of the shelf.\n\nimport anti.io;\nimport memcheck.shelf;\n\nfn main() -> int\n{\n\tif shelf.lost() != 7 || shelf.lost_of<int>(8) != 8 {\n\t\treturn 3;\n\t}\n\tio.println(\"the values are right\");\n\treturn 0;\n}\n")
set(program_lines "7 8\n")
set(test_line "ok memcheck.shelf.loses_a_block\n")

# Fail unless the last run ended with 1, printed <wanted> and reported
# <blocks> lost blocks, made at the lines of SHELF after it.
function(reports wanted blocks)
    if(NOT status STREQUAL "1")
        message(FATAL_ERROR "the run ended with `${status}`, and the test "
                            "expects 1\n${out}${err}")
    endif()
    expect_same_text("the standard output" "${wanted}" "${out}")
    if(NOT err MATCHES "ERROR: LeakSanitizer: detected memory leaks\n" OR
       NOT err MATCHES " leaked in ${blocks} allocation\\(s\\)\\.\n")
        message(FATAL_ERROR "the run reported no ${blocks} lost blocks:\n"
                            "${err}")
    endif()
    foreach(line IN LISTS ARGN)
        if(NOT err MATCHES
           " in memcheck\\.shelf\\.[^\n]*[ /]shelf\\.anti:${line}\n")
            message(FATAL_ERROR "the report names no block of "
                                "shelf.anti:${line}:\n${err}")
        endif()
    endforeach()
endfunction()

# Fail unless the last run ended with 0, printed <wanted> and reported
# nothing.
function(reports_nothing wanted)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "the run ended with `${status}`, and the test "
                            "expects 0\n${out}${err}")
    endif()
    expect_same_text("the standard output" "${wanted}" "${out}")
    expect_same_text("the standard error" "" "${err}")
endfunction()

# Fail unless the last run ended with 0 and printed nothing, as a build
# does.
function(builds)
    reports_nothing("")
endfunction()

# The program that a build wrote into dist/.
set(program "${project}/dist/${HOST}/dev/demo${EXE}")

set(printed "the values are right\n")
set(passed "ok memcheck.shelf.loses_a_block\nanti test: 1 tests in 1 modules, 0 modules failed\n")
set(failed "ok memcheck.shelf.loses_a_block\nanti test: 1 tests in 1 modules, 1 module failed\n")
set(tools --runtime "${RUNTIME}")
set(file_alone -I "${project}/src" --work "${WORK}/tests" ${tools}
               "${project}/src/memcheck/shelf.anti")

if(CASE STREQUAL "run")
    anti_run(status out err "${project}" run ${tools})
    reports("${printed}" 2 17 24)
elseif(CASE STREQUAL "run_status")
    file(READ "${project}/src/memcheck/demo.anti" text)
    string(REPLACE "return 0" "return 5" text "${text}")
    write_bytes("${project}/src/memcheck/demo.anti" "${text}")
    anti_run(status out err "${project}" run ${tools})
    reports("${printed}" 2 17 24)
elseif(CASE STREQUAL "run_memory_checks")
    anti_run(status out err "${project}" run --memory-checks ${tools})
    reports("${printed}" 2 17 24)
elseif(CASE STREQUAL "run_no_memory_checks")
    anti_run(status out err "${project}" run --no-memory-checks ${tools})
    reports_nothing("${printed}")
elseif(CASE STREQUAL "run_release")
    anti_run(status out err "${project}" run --release ${tools})
    reports_nothing("${printed}")
elseif(CASE STREQUAL "run_release_no_memory_checks")
    anti_run(status out err "${project}" run --release --no-memory-checks
             ${tools})
    reports_nothing("${printed}")
elseif(CASE STREQUAL "run_then_build")
    anti_run(status out err "${project}" run ${tools})
    reports("${printed}" 2)
    anti_run(status out err "${project}" build ${tools})
    builds()
    program_expect("the program" COMMAND "${program}" OUT "${printed}")
elseif(CASE STREQUAL "build")
    anti_run(status out err "${project}" build ${tools})
    builds()
    program_expect("the program" COMMAND "${program}" OUT "${printed}")
elseif(CASE STREQUAL "build_memory_checks")
    anti_run(status out err "${project}" build --memory-checks ${tools})
    builds()
    program_expect("the program" COMMAND "${program}" STATUS 1
                   OUT "${printed}"
                   ERR_MATCH " leaked in 2 allocation\\(s\\)\\.\n")
elseif(CASE STREQUAL "test")
    anti_run(status out err "${project}" test ${tools})
    reports("${failed}" 1 17)
elseif(CASE STREQUAL "test_memory_checks")
    anti_run(status out err "${project}" test --memory-checks ${tools})
    reports("${failed}" 1 17)
elseif(CASE STREQUAL "test_no_memory_checks")
    anti_run(status out err "${project}" test --no-memory-checks ${tools})
    reports_nothing("${passed}")
elseif(CASE STREQUAL "test_release")
    anti_run(status out err "${project}" test --release ${tools})
    reports_nothing("${passed}")
elseif(CASE STREQUAL "test_release_no_memory_checks")
    anti_run(status out err "${project}" test --release --no-memory-checks
             ${tools})
    reports_nothing("${passed}")
elseif(CASE STREQUAL "test_files")
    anti_run(status out err "${project}" test ${file_alone})
    reports("${failed}" 1 17)
elseif(CASE STREQUAL "test_files_no_memory_checks")
    anti_run(status out err "${project}" test --no-memory-checks
             ${file_alone})
    reports_nothing("${passed}")
else()
    message(FATAL_ERROR "`${CASE}` is no case of this runner")
endif()
