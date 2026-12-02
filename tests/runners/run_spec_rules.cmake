# Every rule id of the specification is named by a test, or stands in
# the list of the open ones. Run with cmake -P and these values:
#   SPEC   docs/v2-spec.md
#   TESTS  the directory tests/ of the source tree
#   OPEN   tests/spec-rules-open.txt
#
# A rule is a paragraph of SPEC that opens with its id in backquotes and
# a full stop, such as `S-15`. at the start of a line. Its id is capital
# letters, `-` and digits. A test names a rule by `[<id>]`, the id in
# square brackets, anywhere in a file under TESTS: in a comment of an
# Anti source, of a C file or of a CMake file, or in any other text. A
# test name holds no `-`, so it cannot carry the id. OPEN holds one id per
# line, and comment lines that start with `#`. Its own lines are no names.
#
# The test fails when
#   - a rule id is neither named by a test nor listed in OPEN
#   - a line of OPEN names a rule id that a test names
#   - a line of OPEN names no rule id of SPEC, stands twice or is no id
#   - a test names an id that no rule of SPEC has
#   - SPEC opens two paragraphs with the same id

cmake_minimum_required(VERSION 3.21)

foreach(value IN ITEMS SPEC TESTS OPEN)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "run_spec_rules.cmake needs ${value}")
    endif()
endforeach()

set(problems "")

# The rules of SPEC.
file(STRINGS "${SPEC}" heads REGEX "^`[A-Z]+-[0-9]+`\\.")
set(rules "")
foreach(head IN LISTS heads)
    string(REGEX MATCH "^`([A-Z]+-[0-9]+)`" ignored "${head}")
    set(id "${CMAKE_MATCH_1}")
    if(id IN_LIST rules)
        string(APPEND problems "\n${SPEC} opens two paragraphs with the rule id ${id}")
    else()
        list(APPEND rules "${id}")
    endif()
endforeach()
list(LENGTH rules n_rules)
if(n_rules EQUAL 0)
    message(FATAL_ERROR "${SPEC} holds no rule")
endif()

# The ids OPEN lists.
file(STRINGS "${OPEN}" open_lines)
set(open "")
foreach(line IN LISTS open_lines)
    string(STRIP "${line}" line)
    if(line STREQUAL "" OR line MATCHES "^#")
        continue()
    endif()
    if(NOT line MATCHES "^[A-Z]+-[0-9]+$")
        string(APPEND problems "\nthe line `${line}` of ${OPEN} is no rule id")
    elseif(line IN_LIST open)
        string(APPEND problems "\nthe rule id ${line} stands twice in ${OPEN}")
    else()
        list(APPEND open "${line}")
        if(NOT line IN_LIST rules)
            string(APPEND problems "\nthe line ${line} of ${OPEN} names no rule of ${SPEC}")
        endif()
    endif()
endforeach()

# The ids the files under TESTS name, each with the first file that names
# it. file(STRINGS) reads a binary file as well, and gives its runs of
# text alone.
file(GLOB_RECURSE files LIST_DIRECTORIES false "${TESTS}/*")
get_filename_component(open_path "${OPEN}" REALPATH)
set(named "")
foreach(file IN LISTS files)
    get_filename_component(path "${file}" REALPATH)
    if(path STREQUAL open_path)
        continue()
    endif()
    file(STRINGS "${file}" hits REGEX "\\[[A-Z]+-[0-9]+\\]")
    foreach(hit IN LISTS hits)
        string(REGEX MATCHALL "\\[[A-Z]+-[0-9]+\\]" ids "${hit}")
        foreach(id IN LISTS ids)
            string(REGEX REPLACE "^\\[(.*)\\]$" "\\1" id "${id}")
            if(id IN_LIST named)
                continue()
            endif()
            list(APPEND named "${id}")
            file(RELATIVE_PATH where "${TESTS}" "${file}")
            set(where_${id} "${where}")
            if(NOT id IN_LIST rules)
                string(APPEND problems "\ntests/${where} names ${id}, and no rule of ${SPEC} has that id")
            endif()
        endforeach()
    endforeach()
endforeach()

foreach(id IN LISTS rules)
    if(id IN_LIST named AND id IN_LIST open)
        string(APPEND problems "\ntests/${where_${id}} names ${id}, so its line leaves ${OPEN}")
    elseif(NOT id IN_LIST named AND NOT id IN_LIST open)
        string(APPEND problems "\nno test names the rule ${id}, and ${OPEN} does not list it")
    endif()
endforeach()

if(NOT problems STREQUAL "")
    message(FATAL_ERROR "the rule ids of the specification:${problems}")
endif()
list(LENGTH open n_open)
math(EXPR n_named "${n_rules} - ${n_open}")
message(STATUS "${n_named} of ${n_rules} rules named by a test, ${n_open} in ${OPEN}")
