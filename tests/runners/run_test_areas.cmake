# Every test of the tree carries an area of tests/test-areas.txt as a
# label, and the map is whole, by the answer of 2026-12-22 in
# docs/v2-decisions.md. The test refuses a test without an area, a label
# outside the areas of the map, a line of the map whose words are wrong or
# whose path names nothing, a source file without a line of its own, a rule
# of the names of tests that no test matches and an area without a test.
# Run with cmake -P and these values:
#   CTEST    the ctest executable
#   TREE     the build tree
#   MAP      tests/test-areas.txt
#   ROOT     the root of the repository
#   SOURCES  the directories of ROOT whose files each need a line, with a
#            `,` between two
#   SCRIPTS  the scripts of ROOT that read the map, with a `,` between two,
#            which each spell its path from ROOT
# or with JSON, a file that holds the list of `ctest --show-only=json-v1`,
# in place of CTEST and TREE.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../test_areas.cmake")

if(DEFINED JSON)
    set(list "${JSON}")
else()
    set(list "${TREE}/Testing/test-areas.json")
    execute_process(COMMAND "${CTEST}" --test-dir "${TREE}"
                            --show-only=json-v1
                    OUTPUT_FILE "${list}" RESULT_VARIABLE status
                    ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "ctest --show-only failed with ${status}\n${err}")
    endif()
endif()

set(wrong "")

# The map: the areas, and each line of a path.
test_areas_set(areas "${MAP}")
test_areas_lines("${MAP}" map_lines map_wrong)
foreach(number IN LISTS map_wrong)
    string(APPEND wrong "  line ${number} of the map is no path and words\n")
endforeach()
foreach(line IN LISTS map_lines)
    string(REGEX MATCH "^([^ ]*) (.*)$" parts "${line}")
    set(path "${CMAKE_MATCH_1}")
    string(REPLACE " " ";" words "${CMAKE_MATCH_2}")
    list(LENGTH words count)
    foreach(word IN LISTS words)
        if(word IN_LIST ANTIC_TEST_AREAS_WORDS)
            if(NOT count EQUAL 1)
                string(APPEND wrong
                    "  ${path}: ${word} stands alone on its line\n")
            endif()
        elseif(word STREQUAL ANTIC_TEST_AREAS_PROGRAMS)
            if(count EQUAL 1)
                string(APPEND wrong
                    "  ${path}: ${word} stands beside an area\n")
            endif()
        elseif(NOT word IN_LIST areas)
            string(APPEND wrong "  ${path}: ${word} is no area of the map\n")
        endif()
    endforeach()
    if(path MATCHES "/$")
        if(NOT IS_DIRECTORY "${ROOT}/${path}")
            string(APPEND wrong "  ${path}: no such directory\n")
        endif()
    elseif(path MATCHES "\\*")
        file(GLOB matches "${ROOT}/${path}")
        if(matches STREQUAL "")
            string(APPEND wrong "  ${path}: names no file\n")
        endif()
    elseif(NOT EXISTS "${ROOT}/${path}" OR IS_DIRECTORY "${ROOT}/${path}")
        string(APPEND wrong "  ${path}: no such file\n")
    endif()
endforeach()

# tools/compile.sh reads the map in another language, so it spells the
# path that tests/test_areas.cmake names.
file(RELATIVE_PATH map_path "${ROOT}" "${MAP}")
string(REPLACE "," ";" scripts "${SCRIPTS}")
foreach(script IN LISTS scripts)
    file(READ "${ROOT}/${script}" body)
    string(FIND "${body}" "${map_path}" at)
    if(at EQUAL -1)
        string(APPEND wrong "  ${script} does not spell ${map_path}\n")
    endif()
endforeach()

# A line of a source file names the file, or its name with .* for the
# file and its header.
string(REPLACE "," ";" sources "${SOURCES}")
foreach(directory IN LISTS sources)
    file(GLOB_RECURSE files RELATIVE "${ROOT}" "${ROOT}/${directory}/*")
    foreach(file IN LISTS files)
        string(REGEX REPLACE "\\.[^./]*$" ".*" both "${file}")
        set(some FALSE)
        foreach(line IN LISTS map_lines)
            string(REGEX REPLACE " .*$" "" path "${line}")
            if(path STREQUAL file OR path STREQUAL both)
                set(some TRUE)
                break()
            endif()
        endforeach()
        if(NOT some)
            string(APPEND wrong
                "  ${file} has no line that names its areas\n")
        endif()
    endforeach()
endforeach()

# The rules of the names of tests, whose words are areas.
test_areas_rules("${MAP}" rules)
foreach(rule IN LISTS rules)
    string(REPLACE " " ";" words "${rule}")
    list(POP_FRONT words kind expression)
    if(words STREQUAL "")
        string(APPEND wrong "  ${rule}: names no area\n")
    endif()
    foreach(word IN LISTS words)
        if(NOT word IN_LIST areas)
            string(APPEND wrong "  ${rule}: ${word} is no area of the map\n")
        endif()
    endforeach()
endforeach()

# DESIGN: the list is read line by line, by the indentation ctest gives
# it, as run_skips_registered.cmake reads it, because string(JSON) parses
# the whole text of several megabytes again at every call. A test stands
# at four spaces, its name at six and the words of the value of a property
# at twelve.
file(READ "${list}" text)
string(REPLACE "\r" "" text "${text}")
string(REPLACE ";" "," text "${text}")
string(REPLACE "[" "<" text "${text}")
string(REPLACE "]" ">" text "${text}")
string(REPLACE "\n" ";" lines "${text}")

set(names "")
set(carried "")
set(name "")
set(labels "")
set(in_labels FALSE)
foreach(line IN LISTS lines)
    if(in_labels)
        if(line MATCHES "^            \"(.*)\",?$")
            list(APPEND labels "${CMAKE_MATCH_1}")
            continue()
        elseif(line MATCHES "^          >")
            set(in_labels FALSE)
        endif()
    endif()
    if(line MATCHES "^      \"name\" : \"(.*)\",?$")
        set(name "${CMAKE_MATCH_1}")
    elseif(line MATCHES "^          \"name\" : \"LABELS\"")
        set(in_labels TRUE)
    elseif(line MATCHES "^    },?$")
        if(NOT name STREQUAL "")
            list(APPEND names "${name}")
            list(REMOVE_ITEM labels ${ANTIC_TEST_AREAS_MODES}
                 ${ANTIC_TEST_AREAS_REFUSAL} "")
            if(labels STREQUAL "")
                string(APPEND wrong
                    "  ${name} carries no area, so no rule of the map matches "
                    "it\n")
            endif()
            foreach(label IN LISTS labels)
                if(NOT label IN_LIST areas)
                    string(APPEND wrong
                        "  ${name} carries ${label}, which is no area\n")
                endif()
            endforeach()
            list(APPEND carried ${labels})
            list(REMOVE_DUPLICATES carried)
        endif()
        set(name "")
        set(labels "")
        set(in_labels FALSE)
    endif()
endforeach()
list(LENGTH names count)
foreach(rule IN LISTS rules)
    string(REPLACE " " ";" words "${rule}")
    list(GET words 1 expression)
    set(some "${names}")
    list(FILTER some INCLUDE REGEX "^(${expression})")
    if(some STREQUAL "")
        string(APPEND wrong "  ${rule}: matches no test\n")
    endif()
endforeach()
foreach(area IN LISTS areas)
    if(NOT area IN_LIST carried)
        string(APPEND wrong "  no test carries the area ${area}\n")
    endif()
endforeach()

if(count EQUAL 0)
    message(FATAL_ERROR "${list} lists no test")
endif()
if(NOT wrong STREQUAL "")
    message(FATAL_ERROR "the areas of the tests, by tests/test-areas.txt:\n"
                        "${wrong}")
endif()
