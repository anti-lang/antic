# Every context that the table "Definition of done" of docs/v2-spec.md
# requires of a feature has a test that names it, or a line of
# tests/done-open.txt. Run with cmake -P and these values:
#   SPEC   docs/v2-spec.md
#   TESTS  the directory tests
#   OPEN   tests/done-open.txt
#
# A row of the table is a feature, named by the first rule id of its
# column "Rules", as T-1 for the numbers. Its five contexts are named by
# the words of CONTEXTS, in the order of the columns. A cell that starts
# with "n/a" requires nothing, and gives its reason as "n/a: <reason>".
# Every other cell requires a test. A cell such as "fixed array fields. n/a
# for slices: `P-10` refuses them" starts with what works, so it requires a
# test of that part. Its later "n/a" names the part it leaves out and gives
# the reason after a colon. A reason holds a word other than "n/a".
#
# A test names a cell with a line of a .anti file anywhere under tests:
#   // done: T-1 libfile generic
# which names one feature and one context or more. A program of
# tests/matrix that names libfile has its library <name>_lib.anti beside
# it, one that names header has the header <name>_lib.h of that library,
# and one that names any of the two or dev_release is a program with an
# expected file. A library of the matrix names nothing, its program does.
# A file of the matrix with a test in TESTS/known-failures.txt names
# nothing either, on whatever host the defect shows, since a feature is
# done when it works on every target.
#
# A line of the open list is a feature and one context, `T-1 libfile`. A
# line that starts with # and an empty line are comments.
#
# The test fails when
#   - the table has other columns than CONTEXTS names, or a row without a
#     rule id or with the rule id of another row
#   - a cell starts with "n/a" and is no "n/a: <reason>", or holds a later
#     "n/a" that is no "n/a for <part>: <reason>"
#   - a required cell has no test that names it and no line of the list
#   - a line of the list names a cell that a test names
#   - a line of the list names no required cell of the table, or stands
#     twice
#   - a test names a feature, a context or a cell that the table does not
#     require, or a context that its kind of matrix file cannot hold
#   - a refusal of tests/errors names dev_release
#   - a file of the matrix with a known failure names a cell

cmake_minimum_required(VERSION 3.21)

set(CONTEXTS libfile generic dev_release header json)
set(COLUMNS "| Feature | Rules | Across a library file | In a generic | Dev and release | C header | JSON |")

include("${CMAKE_CURRENT_LIST_DIR}/../known_failures.cmake")

set(faults "")

# The section of the table, up to the next heading of its level. A `;`
# and a bracket would split the lines of a list of CMake, and no cell
# needs them, so they turn into a `,` and parentheses.
file(READ "${SPEC}" text)
string(FIND "${text}" "\n## Definition of done\n" start)
if(start EQUAL -1)
    message(FATAL_ERROR "${SPEC} has no section `## Definition of done`")
endif()
string(SUBSTRING "${text}" ${start} -1 text)
string(SUBSTRING "${text}" 1 -1 text)
string(FIND "${text}" "\n## " end)
if(NOT end EQUAL -1)
    string(SUBSTRING "${text}" 0 ${end} text)
endif()
string(REPLACE ";" "," text "${text}")
string(REPLACE "[" "(" text "${text}")
string(REPLACE "]" ")" text "${text}")
string(REPLACE "\n" ";" lines "${text}")

set(features "")
set(in_table OFF)
foreach(line IN LISTS lines)
    if(NOT in_table)
        if(line MATCHES "^\\| Feature \\|")
            if(NOT line STREQUAL COLUMNS)
                message(FATAL_ERROR "the table of ${SPEC} has the columns\n"
                    "${line}\nand the runner reads\n${COLUMNS}")
            endif()
            set(in_table ON)
        endif()
        continue()
    endif()
    if(NOT line MATCHES "^\\|")
        break()
    endif()
    if(line MATCHES "^\\|---")
        continue()
    endif()
    string(REGEX REPLACE "^\\| *(.*[^ ]) *\\|$" "\\1" row "${line}")
    string(REGEX REPLACE " *\\| *" ";" cells "${row}")
    list(LENGTH cells count)
    if(NOT count EQUAL 7)
        string(APPEND faults "${SPEC}: the row `${line}` has ${count} cells, not 7\n")
        continue()
    endif()
    list(GET cells 0 feature_name)
    list(GET cells 1 rules)
    string(REGEX MATCH "[A-Z]+-[0-9]+" feature "${rules}")
    if(feature STREQUAL "")
        string(APPEND faults "${SPEC}: the row of ${feature_name} names no rule id\n")
        continue()
    endif()
    if(feature IN_LIST features)
        string(APPEND faults "${SPEC}: the rows of ${name_${feature}} and "
                             "${feature_name} both start with ${feature}\n")
        continue()
    endif()
    list(APPEND features ${feature})
    set(name_${feature} "${feature_name}")
    set(required_${feature} "")
    set(column 2)
    foreach(context IN LISTS CONTEXTS)
        list(GET cells ${column} cell)
        if(NOT cell MATCHES "^n/a")
            list(APPEND required_${feature} ${context})
        elseif(NOT cell MATCHES "^n/a:" OR cell MATCHES "^n/a:[^A-Za-z0-9]*(n/a[^A-Za-z0-9]*)*$")
            string(APPEND faults "${SPEC}: the row of ${feature_name} gives "
                "no reason for its n/a in ${context}, write `n/a: <reason>`\n")
        endif()
        # Each later n/a, with the text up to the next one.
        string(REGEX REPLACE "^n/a" "" rest "${cell}")
        string(FIND "${rest}" "n/a" later)
        while(NOT later EQUAL -1)
            math(EXPR after "${later} + 3")
            string(SUBSTRING "${rest}" ${after} -1 rest)
            string(FIND "${rest}" "n/a" later)
            string(SUBSTRING "${rest}" 0 ${later} part)
            if(NOT part MATCHES "^ for [^:]+:.*[A-Za-z0-9]")
                string(APPEND faults "${SPEC}: the row of ${feature_name} "
                    "gives no reason for a later n/a in ${context}, write "
                    "`n/a for <part>: <reason>`\n")
            endif()
        endwhile()
        math(EXPR column "${column} + 1")
    endforeach()
endforeach()
if(NOT in_table)
    message(FATAL_ERROR "the section of ${SPEC} holds no table that starts "
                        "with\n${COLUMNS}")
endif()

# Set out to the fault of cell <feature> <context> that the table does
# not require, or to the empty text.
function(cell_fault out feature context)
    set(fault "")
    if(NOT feature IN_LIST features)
        set(fault "no row of the table starts with ${feature}")
    elseif(NOT context IN_LIST CONTEXTS)
        list(JOIN CONTEXTS ", " words)
        set(fault "${context} is no context, which are ${words}")
    elseif(NOT context IN_LIST required_${feature})
        string(CONCAT fault "the table gives n/a for ${feature} ${context}, "
                            "${name_${feature}}")
    endif()
    set(${out} "${fault}" PARENT_SCOPE)
endfunction()

# The files of the matrix with a known failure, known_failure_of_<name> set to
# the test. A test is matrix_<name>_<run>, and <run> may hold a `_` as well, so
# the longest name with a source is the file: matrix_a_b_dev belongs to
# a_b.anti where it exists, and not to a.anti.
known_failures_read("${TESTS}/known-failures.txt" known_tests known_ids
                    known_hosts known_wrong)
foreach(test IN LISTS known_tests)
    if(NOT test MATCHES "^matrix_(.+)$")
        continue()
    endif()
    set(name "${CMAKE_MATCH_1}")
    while(name MATCHES "^(.+)_[^_]*$")
        set(name "${CMAKE_MATCH_1}")
        if(EXISTS "${TESTS}/matrix/${name}.anti")
            set(known_failure_of_${name} "${test}")
            break()
        endif()
    endwhile()
endforeach()

# The cells the tests name.
file(GLOB_RECURSE sources RELATIVE "${TESTS}" "${TESTS}/*.anti")
list(SORT sources)
set(held_cells "")
foreach(source IN LISTS sources)
    file(STRINGS "${TESTS}/${source}" declarations REGEX "^// done:")
    if(declarations STREQUAL "")
        continue()
    endif()
    # The kind of a file of the matrix decides the contexts it can hold.
    set(matrix "")
    if(source MATCHES "^matrix/([a-z0-9_]+)\\.anti$")
        set(name "${CMAKE_MATCH_1}")
        set(matrix refusal)
        if(EXISTS "${TESTS}/matrix/${name}.expected")
            set(matrix program)
        elseif(name MATCHES "_lib$")
            set(matrix library)
        endif()
        if(DEFINED known_failure_of_${name})
            string(APPEND faults "${source}: ${known_failure_of_${name}} is a known "
                                 "failure, so the file names no cell\n")
            continue()
        endif()
    endif()
    foreach(declaration IN LISTS declarations)
        if(NOT declaration MATCHES "^// done: ([A-Z]+-[0-9]+)(( [a-z_]+)+)$")
            string(APPEND faults "${source}: `${declaration}` is no "
                                 "`// done: <rule id> <context>...`\n")
            continue()
        endif()
        set(feature "${CMAKE_MATCH_1}")
        string(STRIP "${CMAKE_MATCH_2}" words)
        string(REPLACE " " ";" words "${words}")
        foreach(context IN LISTS words)
            cell_fault(fault ${feature} ${context})
            if(fault STREQUAL "" AND matrix STREQUAL "library")
                set(fault "a library of the matrix names no cell, its program does")
            elseif(fault STREQUAL "" AND matrix STREQUAL "refusal" AND
                   context MATCHES "^(libfile|header|dev_release)$")
                set(fault "a refusal of the matrix holds no ${context}")
            elseif(fault STREQUAL "" AND source MATCHES "^errors/" AND
                   context STREQUAL "dev_release")
                set(fault "a refusal of tests/errors holds no dev_release")
            elseif(fault STREQUAL "" AND matrix STREQUAL "program")
                if(context MATCHES "^(libfile|header)$" AND
                   NOT EXISTS "${TESTS}/matrix/${name}_lib.anti")
                    set(fault "${context} needs the library ${name}_lib.anti beside it")
                elseif(context STREQUAL "header" AND
                       NOT EXISTS "${TESTS}/matrix/${name}_lib.h")
                    set(fault "header needs the header ${name}_lib.h beside it")
                endif()
            endif()
            if(NOT fault STREQUAL "")
                string(APPEND faults "${source}: ${feature} ${context}: ${fault}\n")
                continue()
            endif()
            if(NOT "${feature} ${context}" IN_LIST held_cells)
                list(APPEND held_cells "${feature} ${context}")
                set("held_${feature}_${context}" "${source}")
            endif()
        endforeach()
    endforeach()
endforeach()

# The open list.
get_filename_component(open_name "${OPEN}" NAME)
file(STRINGS "${OPEN}" open_lines)
set(listed_cells "")
set(number 0)
foreach(line IN LISTS open_lines)
    math(EXPR number "${number} + 1")
    if(line STREQUAL "" OR line MATCHES "^#")
        continue()
    endif()
    if(NOT line MATCHES "^([A-Z]+-[0-9]+) ([a-z_]+)$")
        string(APPEND faults "${open_name}:${number}: `${line}` is no "
                             "`<rule id> <context>`\n")
        continue()
    endif()
    set(feature "${CMAKE_MATCH_1}")
    set(context "${CMAKE_MATCH_2}")
    cell_fault(fault ${feature} ${context})
    if(NOT fault STREQUAL "")
        string(APPEND faults "${open_name}:${number}: ${line}: ${fault}\n")
    elseif("${line}" IN_LIST listed_cells)
        string(APPEND faults "${open_name}:${number}: ${line} stands twice\n")
    elseif("${line}" IN_LIST held_cells)
        string(APPEND faults "${open_name}:${number}: ${line}: "
                             "${held_${feature}_${context}} holds it\n")
    else()
        list(APPEND listed_cells "${line}")
    endif()
endforeach()

# Every required cell.
set(required 0)
foreach(feature IN LISTS features)
    foreach(context IN LISTS required_${feature})
        math(EXPR required "${required} + 1")
        if(NOT "${feature} ${context}" IN_LIST held_cells AND
           NOT "${feature} ${context}" IN_LIST listed_cells)
            string(APPEND faults "${feature} ${context}, ${name_${feature}}: "
                "no test names it and ${open_name} does not list it\n")
        endif()
    endforeach()
endforeach()

if(NOT faults STREQUAL "")
    message(FATAL_ERROR "the definition of done is not covered:\n${faults}")
endif()
list(LENGTH features feature_count)
list(LENGTH held_cells held_count)
list(LENGTH listed_cells listed_count)
message(STATUS "${feature_count} features, ${required} required cells: "
               "${held_count} held by a test and ${listed_count} open")
