# Change the inputs of a run of anti while it runs, and hold what it and
# the next run give. Run with cmake -P and these values:
#   ANTI      the anti executable
#   FAULTS    anti_faults, whose seam runs a command before a call
#   RUNTIME   the runtime archive
#   WORK      a directory for the project
#   MODE      build, release or test
#   ORDER     what happens during the run, one of the names below
#   KIND      the kind of call of src/rt/fault.h it happens before
#   PART      the numbers of the calls, apart by commas, each of which the
#             run must reach, or <i>/<n>, every n-th call from the i-th
#
# T1348, T1349 and T1350 of docs/audit/tests-findings.md. The result of the
# program follows a constant of `app.part`, which `app.mid` puts into a
# constant of its own and `app.main` returns. The script starts one run of
# anti_faults per call of KIND, each in a new project. Before that call the
# script starts itself once more, with STEP set, as the command of the seam.
#   edit   the constant changes from 1 to 2, and another run of anti ends
#   undo   the same, and before a later call the constant changes back, and
#          a third run ends: the next call after an odd one, and the fourth
#          after an even one. The mode test runs no other anti here, since
#          each of its runs links two runners
#   same   another run of the unchanged project ends
# The first run ends with 0, or with 1 and one message that names a file
# that changed. With the order same it ends with 0. The run after it
# gives the result of the source that stands.

cmake_minimum_required(VERSION 3.21)

set(here "${WORK}/app")
set(part "${here}/src/app/part.anti")
set(command_build build)
set(command_release build --release)
set(command_test test)

function(write_main tests)
    file(WRITE "${here}/src/app/main.anti"
         "//! The program.\n\nimport app.mid;\n\n"
         "fn main() -> int\n{\n\treturn mid.both();\n}\n${tests}")
endfunction()

# The source of the constant. `mid` stays as it is, since a change of its own
# source gives it a new key and hides a wrong one. In a run of the tests
# `main` holds the value it expects, so it fails for an object of the other
# version.
function(write_part value)
    file(WRITE "${part}"
         "//! The part.\n\n/// The number.\npub const N: int = ${value};\n")
    if(MODE STREQUAL "test")
        math(EXPR all "${value} * 11")
        write_main("\ntests\n{\n\tfn both_agree()\n\t{\n\t\tlet n = mid.both();\n\t\tassert(n == ${all});\n\t}\n}\n")
    endif()
endfunction()

function(run_anti out_status out_text program)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${ARGN}
                "${program}" ${command_${MODE}} --runtime "${RUNTIME}"
        WORKING_DIRECTORY "${here}"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        ENCODING NONE)
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

if(DEFINED STEP)
    # The command of the seam. Its first run edits, and the next one of the
    # order undo takes the edit back. A call of a child that anti starts may
    # have the number of one of anti itself, and the command then runs twice.
    if(ORDER STREQUAL "undo" AND EXISTS "${WORK}/ran")
        set(value 1)
    else()
        set(value 2)
    endif()
    file(APPEND "${WORK}/ran" "x")
    if(NOT ORDER STREQUAL "same")
        write_part(${value})
    endif()
    if(ORDER STREQUAL "undo" AND MODE STREQUAL "test")
        return()
    endif()
    run_anti(status got "${ANTI}")
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the other run: status ${status}\n${got}")
    endif()
    return()
endif()

if(PART MATCHES "^([0-9]+)/([0-9]+)$")
    set(at "${CMAKE_MATCH_1}")
    set(step "${CMAKE_MATCH_2}")
    set(calls "")
else()
    string(REPLACE "," ";" calls "${PART}")
    list(POP_FRONT calls at)
    set(step 0)
endif()
set(values "")
foreach(name ANTI RUNTIME WORK MODE ORDER)
    string(APPEND values " \"-D${name}=${${name}}\"")
endforeach()
set(ENV{ANTI_FAULT_RUN}
    "\"${CMAKE_COMMAND}\"${values} -DSTEP=1 -P \"${CMAKE_CURRENT_LIST_FILE}\"")

set(ended 0)
set(refused 0)
while(TRUE)
    file(REMOVE_RECURSE "${WORK}")
    file(WRITE "${here}/anti.toml" "[package]\nname = \"app.main\"\n")
    file(WRITE "${here}/src/app/mid.anti"
         "//! The middle.\n\nimport app.part;\n\n/// Ten times it.\n"
         "pub const M: int = part.N * 10;\n\n/// Both.\n"
         "pub fn both() -> int\n{\n\treturn part.N + M;\n}\n\n"
         "tests\n{\n\tfn runs()\n\t{\n\t\tassert(both() > 0);\n\t}\n}\n")
    write_main("")
    write_part(1)
    set(faults "${KIND}:${at}:RUN")
    if(ORDER STREQUAL "undo")
        math(EXPR second "${at} + 1 + 3 * ((${at} + 1) % 2)")
        string(APPEND faults ",${KIND}:${second}:RUN")
    endif()
    message(STATUS "${faults}")
    run_anti(status got "${FAULTS}" "ANTI_FAULT=${faults}")
    if(NOT EXISTS "${WORK}/ran")
        if(NOT step)
            message(FATAL_ERROR "the run made no call ${KIND}:${at}")
        endif()
        break()
    endif()
    file(READ "${WORK}/ran" ran)
    if(status EQUAL 0)
        math(EXPR ended "${ended} + 1")
    elseif(NOT ORDER STREQUAL "same" AND status EQUAL 1 AND got MATCHES
           "^(anti test: [^\n]*\n)?anti: `[^`\n]+` changed while the build read it, build again\n$")
        math(EXPR refused "${refused} + 1")
    else()
        message(FATAL_ERROR "${faults}: status ${status}\n${got}")
    endif()
    set(value 1)
    if(ORDER STREQUAL "edit" OR (ORDER STREQUAL "undo" AND ran STREQUAL "x"))
        set(value 2)
    endif()
    run_anti(status after "${ANTI}")
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "${faults}: the next run: status ${status}\n"
                            "${after}\nafter\n${got}")
    endif()
    if(NOT MODE STREQUAL "test")
        file(GLOB program "${here}/dist/*/*/main" "${here}/dist/*/*/main.exe")
        execute_process(COMMAND "${program}" RESULT_VARIABLE result)
        math(EXPR want "${value} * 11")
        if(NOT result EQUAL want)
            message(FATAL_ERROR "${faults}: the program of the next run gives "
                                "${result}, expected ${want}, after\n${got}")
        endif()
    endif()
    file(GLOB_RECURSE left LIST_DIRECTORIES true "${here}/*.new")
    list(FILTER left INCLUDE REGEX "[.]new$")
    if(left)
        message(FATAL_ERROR "${faults}: the runs left ${left}")
    endif()
    if(step)
        math(EXPR at "${at} + ${step}")
    elseif(calls)
        list(POP_FRONT calls at)
    else()
        break()
    endif()
endwhile()
message(STATUS "${ended} runs ended with 0, ${refused} named a changed file")
if(ended EQUAL 0 AND refused EQUAL 0)
    message(FATAL_ERROR "no call of the kind ${KIND}")
endif()
