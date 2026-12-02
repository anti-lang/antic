# tests/runners/run_done_covered.cmake accepts a tree in which every
# required cell of the table of the definition of done is named by a test
# or listed as open, and refuses every other one with a text that names
# the fault. Run with cmake -P and these values:
#   RUNNER  tests/runners/run_done_covered.cmake
#   WORK    a directory for the trees
#
# Each case writes a specification with a table of two rows, five test
# files and a list, runs the runner on it and states whether it must
# accept the tree. A case that must be refused names a text of the
# message, so a refusal for another reason fails the case.

cmake_minimum_required(VERSION 3.21)

set(columns "| Feature | Rules | Across a library file | In a generic | Dev and release | C header | JSON |")
set(alpha "| Alpha | `A-1` to `A-3` | yes | yes | yes | yes, the header | yes |")
set(beta "| Beta | `B-2`, `C-4` | yes, in a file | n/a: refused | yes | n/a: no C form | n/a: no data |")
# Required: A-1 libfile, generic, dev_release, header and json, B-2
# libfile and dev_release.
set(spec_head "# A specification\n\n## Definition of done\n\nThe cells.\n\n")
set(spec_tail "\n## Later list\n\n| Feature | Rules |\n|---|---|\n| Gamma | `G-1` |\n")
set(spec "${spec_head}${columns}\n|---|---|---|---|---|---|---|\n${alpha}\n${beta}\n${spec_tail}")
set(program "//! A program.\n// done: A-1 libfile dev_release header\n\nfn main() -> int\n{\n\treturn 0;\n}\n")
set(generic "//! A generic.\n// done: A-1 generic\n")
set(client "//! A client.\n// done: B-2 libfile\n")
set(open "# open\n\nA-1 json\nB-2 dev_release\n")

set(failures "")
# done_case(<name> accept|<text of the refusal> [SPEC <text>]
#           [PROGRAM <text>] [CLIENT <text>] [OPEN <text>]
#           [REFUSAL <text>] [LIBRARY <text>] [ERRORS <text>]
#           [KNOWN <text>] [NO_HEADER] [NO_LIBRARY])
# Each keyword replaces one file of the tree. NO_HEADER leaves the header
# of the library out, and NO_LIBRARY the library and its header. ERRORS is
# a refusal of tests/errors, and KNOWN the list of the known failures.
function(done_case name verdict)
    cmake_parse_arguments(PARSE_ARGV 2 arg "NO_HEADER;NO_LIBRARY"
                          "SPEC;PROGRAM;CLIENT;OPEN;REFUSAL;LIBRARY;ERRORS;KNOWN"
                          "")
    foreach(value SPEC PROGRAM CLIENT OPEN)
        if(NOT DEFINED arg_${value})
            string(TOLOWER "${value}" variable)
            set(arg_${value} "${${variable}}")
        endif()
    endforeach()
    if(NOT DEFINED arg_REFUSAL)
        set(arg_REFUSAL "//! A refusal.\n")
    endif()
    if(NOT DEFINED arg_LIBRARY)
        set(arg_LIBRARY "//! A library.\n")
    endif()
    if(NOT DEFINED arg_ERRORS)
        set(arg_ERRORS "//! A refusal.\n")
    endif()
    if(NOT DEFINED arg_KNOWN)
        set(arg_KNOWN "# No known failure.\n")
    endif()
    set(dir "${WORK}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(WRITE "${dir}/spec.md" "${arg_SPEC}")
    file(WRITE "${dir}/tests/matrix/alpha.anti" "${arg_PROGRAM}")
    file(WRITE "${dir}/tests/matrix/alpha.expected" "exit 0\n")
    if(NOT arg_NO_LIBRARY)
        file(WRITE "${dir}/tests/matrix/alpha_lib.anti" "${arg_LIBRARY}")
        if(NOT arg_NO_HEADER)
            file(WRITE "${dir}/tests/matrix/alpha_lib.h" "/* A header. */\n")
        endif()
    endif()
    file(WRITE "${dir}/tests/matrix/beta.anti" "${arg_REFUSAL}")
    file(WRITE "${dir}/tests/matrix/beta.err" "beta.anti:1:1: error: a refusal\n")
    file(WRITE "${dir}/tests/matrix/alpha_beta.anti" "//! A program.\n")
    file(WRITE "${dir}/tests/matrix/alpha_beta.expected" "exit 0\n")
    file(WRITE "${dir}/tests/errors/gamma.anti" "${arg_ERRORS}")
    file(WRITE "${dir}/tests/known-failures.txt" "${arg_KNOWN}")
    file(WRITE "${dir}/tests/programs/generic.anti" "${generic}")
    file(WRITE "${dir}/tests/modules/beta/client.anti" "${arg_CLIENT}")
    file(WRITE "${dir}/open.txt" "${arg_OPEN}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSPEC=${dir}/spec.md"
                            "-DTESTS=${dir}/tests" "-DOPEN=${dir}/open.txt"
                            -P "${RUNNER}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    # CMake breaks a long message into lines, so the texts are compared
    # with every run of white space as one space.
    string(REGEX REPLACE "[ \n]+" " " said "${out}${err}")
    if(verdict STREQUAL "accept")
        if(NOT status EQUAL 0)
            set(failures "${failures}${name}: refused\n${out}${err}\n"
                PARENT_SCOPE)
        endif()
        return()
    endif()
    string(FIND "${said}" "${verdict}" at)
    if(status EQUAL 0)
        set(failures "${failures}${name}: accepted\n" PARENT_SCOPE)
    elseif(at EQUAL -1)
        set(failures "${failures}${name}: refused without `${verdict}`\n${out}${err}\n"
            PARENT_SCOPE)
    endif()
endfunction()

# Seven required cells, five named by a test and two open.
done_case(agree accept)
# A program that names cells of two features on two lines.
done_case(two_lines accept
    PROGRAM "${program}// done: B-2 libfile\n"
    CLIENT "//! A client.\n")
# A required cell that no test names and no line lists.
done_case(neither
    "A-1 json, Alpha: no test names it and open.txt does not list it"
    OPEN "B-2 dev_release\n")
# A line for a cell that a test names.
done_case(listed_and_held
    "open.txt:5: A-1 generic: programs/generic.anti holds it"
    OPEN "${open}A-1 generic\n")
# A line for a feature that no row starts with.
done_case(listed_unknown_feature
    "open.txt:5: C-4 json: no row of the table starts with C-4"
    OPEN "${open}C-4 json\n")
# A line for a cell that the table gives n/a.
done_case(listed_not_required
    "open.txt:5: B-2 json: the table gives n/a for B-2 json, Beta"
    OPEN "${open}B-2 json\n")
# A line for a context that the table has no column of.
done_case(listed_unknown_context
    "open.txt:5: A-1 release: release is no context"
    OPEN "${open}A-1 release\n")
# A line that stands twice.
done_case(listed_twice "open.txt:5: A-1 json stands twice"
    OPEN "${open}A-1 json\n")
# A line that is no feature and context.
done_case(listed_malformed "open.txt:5: `A-1 json generic` is no"
    OPEN "${open}A-1 json generic\n")
# A test that names a cell the table gives n/a.
done_case(test_not_required
    "modules/beta/client.anti: B-2 generic: the table gives n/a for B-2 generic"
    CLIENT "//! A client.\n// done: B-2 libfile generic\n")
# A test that names a feature no row starts with.
done_case(test_unknown_feature
    "modules/beta/client.anti: G-1 libfile: no row of the table starts with G-1"
    CLIENT "${client}// done: G-1 libfile\n")
# A line of a test that is no `// done: <rule id> <context>...`.
done_case(test_malformed
    "modules/beta/client.anti: `// done: B-2` is no"
    CLIENT "${client}// done: B-2\n")
# A program of the matrix that names libfile without its library, and
# header without the header of its library.
done_case(matrix_without_library
    "matrix/alpha.anti: A-1 libfile: libfile needs the library alpha_lib.anti beside it"
    NO_LIBRARY)
done_case(matrix_without_header
    "matrix/alpha.anti: A-1 header: header needs the header alpha_lib.h beside it"
    NO_HEADER)
# A refusal of the matrix runs in no mode and imports no library.
done_case(matrix_refusal
    "matrix/beta.anti: A-1 dev_release: a refusal of the matrix holds no dev_release"
    REFUSAL "//! A refusal.\n// done: A-1 dev_release\n")
# A library of the matrix names its program's cells in the program.
done_case(matrix_library
    "matrix/alpha_lib.anti: A-1 json: a library of the matrix names no cell"
    LIBRARY "//! A library.\n// done: A-1 json\n")
# A program of the matrix with a known failure, whatever its run.
done_case(matrix_known_failure
    "matrix/alpha.anti: matrix_alpha_memory_checks is a known failure, so the file names no cell"
    KNOWN "matrix_alpha_memory_checks T900 A defect.\n")
# The same for a defect of another host, since a cell holds on every target.
done_case(matrix_known_failure_of_a_host
    "matrix/alpha.anti: matrix_alpha_dev is a known failure, so the file names no cell"
    KNOWN "matrix_alpha_dev T900 A defect. host=linux\n")
# A known failure of matrix/alpha_beta.anti is none of matrix/alpha.anti.
done_case(matrix_known_failure_of_another accept
    KNOWN "matrix_alpha_beta_dev T900 A defect.\n")
# A refusal of tests/errors runs no program in either mode.
done_case(errors_dev_release
    "errors/gamma.anti: A-1 dev_release: a refusal of tests/errors holds no dev_release"
    ERRORS "//! A refusal.\n// done: A-1 dev_release\n")
# It holds a refusal of another context.
done_case(errors_json accept
    ERRORS "//! A refusal.\n// done: A-1 json\n" OPEN "B-2 dev_release\n")
# The table has a column that the runner does not read.
string(REPLACE "| JSON |" "| JSON | Wire |" wider "${spec}")
done_case(other_columns "and the runner reads" SPEC "${wider}")
# A cell that is a bare n/a, in each of the two forms, and one that says
# what it leaves out and gives no reason after a colon.
string(REPLACE "n/a: no C form" "n/a" bare "${spec}")
done_case(bare_na
    "the row of Beta gives no reason for its n/a in header, write `n/a: <reason>`"
    SPEC "${bare}")
string(REPLACE "n/a: refused" "n/a:" bare "${spec}")
done_case(bare_na_with_a_colon
    "the row of Beta gives no reason for its n/a in generic, write `n/a: <reason>`"
    SPEC "${bare}")
string(REPLACE "n/a: no data" "n/a for slices" bare "${spec}")
done_case(na_for_a_part
    "the row of Beta gives no reason for its n/a in json, write `n/a: <reason>`"
    SPEC "${bare}")
# A reason that holds no word, or "n/a" alone.
set(number 0)
foreach(reason IN ITEMS "." "-" "n/a")
    math(EXPR number "${number} + 1")
    string(REPLACE "n/a: no C form" "n/a: ${reason}" bare "${spec}")
    done_case(reason_without_a_word_${number}
        "the row of Beta gives no reason for its n/a in header, write `n/a: <reason>`"
        SPEC "${bare}")
endforeach()
# A later n/a of a cell gives the reason of the part it leaves out.
string(REPLACE "n/a: no C form" "fixed arrays. n/a for slices" bare "${spec}")
done_case(mixed_cell_without_a_reason
    "the row of Beta gives no reason for a later n/a in header, write `n/a for <part>: <reason>`"
    SPEC "${bare}" OPEN "${open}B-2 header\n")
# A cell that starts with what works is required, whatever it leaves out.
string(REPLACE "n/a: no C form" "fixed arrays. n/a for slices: refused" mixed
       "${spec}")
done_case(mixed_cell
    "B-2 header, Beta: no test names it and open.txt does not list it"
    SPEC "${mixed}")
done_case(mixed_cell_listed accept SPEC "${mixed}" OPEN "${open}B-2 header\n")
# A row whose column of the rules names no rule id.
string(REPLACE "`B-2`, `C-4`" "none" no_id "${spec}")
done_case(row_without_id "the row of Beta names no rule id" SPEC "${no_id}")
# Two rows that start with the same rule id.
string(REPLACE "`B-2`, `C-4`" "`A-1`" twice "${spec}")
done_case(row_twice "the rows of Alpha and Beta both start with A-1"
    SPEC "${twice}")

if(NOT failures STREQUAL "")
    message(FATAL_ERROR "run_done_covered.cmake:\n${failures}")
endif()
