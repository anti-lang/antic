# The marks `built` and `tested` of run_document_examples.cmake. A program
# marked `built` compiles and links and does not start, and one that does not
# compile fails the run all the same. A module marked `tested` prints what its
# output block holds. An `input` block is what a program reads. A fence that
# is no mark, and an output or an input that belongs to no program, fail the
# run. Run with cmake -P and these values:
#   ANTIC, ANTI  the two tools
#   RUNTIME      the runtime archive
#   EXAMPLES     run_document_examples.cmake
#   WORK         a directory the run may write into

cmake_minimum_required(VERSION 3.21)

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# Run the examples of a document that holds `text`. The run gives 0 when
# `message` is empty, and otherwise fails with `message` on its standard error.
function(expect name text message)
    file(WRITE "${WORK}/${name}.md" "${text}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DANTIC=${ANTIC}" "-DANTI=${ANTI}"
                "-DRUNTIME=${RUNTIME}" "-DDOCUMENTS=${WORK}/${name}.md"
                "-DWORK=${WORK}/${name}" -P "${EXAMPLES}"
        RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err
        ENCODING NONE)
    if(message STREQUAL "")
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "${name} fails:\n${out}${err}")
        endif()
        return()
    endif()
    # cmake wraps a long message, so the blanks of both are made one.
    string(REGEX REPLACE "[ \n]+" " " err "${err}")
    string(FIND "${err}" "${message}" at)
    if(status EQUAL 0 OR at EQUAL -1)
        message(FATAL_ERROR
            "${name} gave `${status}` and not `${message}`:\n${out}${err}")
    endif()
endfunction()

# The program would end with 1, which the run of a program refuses.
expect(built
    "```anti built\nimport anti.audio;\nfn main() -> int { return 1; }\n```\n" "")
expect(built_without_a_window
    "```anti built\nimport anti.io;\nfn main() -> int { return 1; }\n```\n"
    "is marked `built` and imports none of `anti.graphics`, `anti.audio` and `anti.raylib`")
expect(built_with_an_output
    "```anti built\nimport anti.audio;\nfn main() -> int { return 1; }\n```\n```text output\n1\n```\n"
    "belongs to no program that runs")
expect(output_of_no_program
    "```anti\nfn one() -> int { return 1; }\n```\n```text output\n1\n```\n"
    "belongs to no program that runs")
expect(input_of_no_program
    "```anti\nfn one() -> int { return 1; }\n```\n```text input\n1\n```\n"
    "belongs to no program that runs")
set(no_mark "opens no block of an example")
expect(unknown_mark "```anti build\nfn one() -> int { return x; }\n```\n" "${no_mark}")
expect(mark_after_two_blanks
    "```anti  tested\nfn one() -> int { return x; }\n```\n" "${no_mark}")
expect(blank_after_the_mark
    "```anti \nfn one() -> int { return x; }\n```\n" "${no_mark}")
expect(indented_fence
    "  ```anti\nfn one() -> int { return x; }\n  ```\n" "${no_mark}")
expect(built_refused
    "```anti built\nimport anti.audio;\nfn main() -> int { return x; }\n```\n"
    "unknown name `x`")
expect(built_without_main
    "```anti built\nfn one() -> int { return 1; }\n```\n"
    "is marked `built` and declares no `main`")
set(module "//! name: sum\ntests\n{\n\tfn adds() { assert(1 + 1 == 2); }\n}\n")
expect(tested
    "```anti tested\n${module}```\n```text output\nok sum.adds\nanti test: 1 tests in 1 modules, 0 modules failed\n```\n" "")
expect(tested_with_another_output
    "```anti tested\n${module}```\n```text output\nok sum.other\n```\n"
    "ok sum.other")
set(echo "import anti.io;\nfn main() -> int\n{\n\tlet s = io.read_line() catch fatal;\n\tio.println(s ?? \"none\");\n\treturn 0;\n}\n")
expect(input
    "```anti\n${echo}```\n```text input\n[a; b]\n```\n```text output\n[a; b]\n```\n" "")
expect(no_input
    "```anti\n${echo}```\n```text output\nnone\n```\n" "")
