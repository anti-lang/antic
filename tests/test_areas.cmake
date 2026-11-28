# The areas of the tests and the map of tests/test-areas.txt, read by
# tests/CMakeLists.txt and src/native/CMakeLists.txt, which give every
# test its areas, and by tests/runners/run_test_areas.cmake, which checks
# the labels of the tree and the lines of the map.
#
# DESIGN: answer 2 of "Answers of 2026-11-25" in docs/decisions.md. Every
# test carries one area or more as a label of ctest, and `./c test
# changed` runs the tests of the areas a change touches. The line of the
# map that starts with `areas:` names the set, so the set has one
# definition. "Choosing the tests of a change" in
# docs/notes/hosts-and-harness.md gives the rule of each area.
#
# DESIGN: answer 1 of "Answers of 2026-11-28". A change of src/antic/,
# src/rt/ or src/std/ selects the unit tests and the guards alone, and
# the full suites of a push run the rest. The fix of a finding changes
# tests/known-failures.txt and often a list of cases of
# tests/CMakeLists.txt, so a change of either selects the tests of the
# lines it changes, and every test for a line it cannot tie to a test.
#
# Run as a script, with cmake -P and SELECT, the file gives `./c test
# changed` what a change selects:
#   SELECT=words  MAP, PATHS a file of one path per line and OUT, which
#                 gets one line per path: the path and its words
#   SELECT=lines  DIFF the output of git diff -U0 of a list of tests such
#                 as tests/known-failures.txt, NAMES a file of the names
#                 of the tests of the tree and OUT
#   SELECT=cases  DIFF the output of git diff -U0 of tests/CMakeLists.txt,
#                 OLD the file at the base, NEW the file of the tree,
#                 JSON the output of ctest --show-only=json-v1 and OUT
# OUT gets the names of the tests, one per line, or the line all. A change
# of comments and empty lines alone of tests/CMakeLists.txt leaves it
# empty.

set(ANTIC_TEST_AREAS_MAP "${CMAKE_CURRENT_LIST_DIR}/test-areas.txt")

# The words a line of the map may give in place of areas: every test, no
# test, the tests whose command names the path, the tests whose lines a
# change of the path adds or removes, and the tests of the loops whose
# lists of cases a change of the path changes.
set(ANTIC_TEST_AREAS_WORDS all none named lines cases)

# Set <out> to the areas of the map <file>, the words of its one line
# that starts with `areas:`.
function(test_areas_set out file)
    file(STRINGS "${file}" lines REGEX "^areas:")
    list(LENGTH lines count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR
            "${file} holds ${count} lines that start with areas:, not one")
    endif()
    string(REGEX REPLACE "^areas: *" "" areas "${lines}")
    string(STRIP "${areas}" areas)
    string(REGEX REPLACE " +" ";" areas "${areas}")
    set(${out} "${areas}" PARENT_SCOPE)
endfunction()

# Set ANTIC_TEST_AREAS of the calling directory to the areas of the map,
# which then is an input of the configure step.
macro(antic_test_areas_read)
    test_areas_set(ANTIC_TEST_AREAS "${ANTIC_TEST_AREAS_MAP}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${ANTIC_TEST_AREAS_MAP}")
endmacro()

# antic_test_area(<area>...) gives every test of the directory without a
# label the areas of the call before, and names the areas of the tests
# registered after it. A test that sets LABELS itself keeps them. The last
# call of a directory names no area.
#
# DESIGN: the property TESTS of a directory lists the tests in the order
# of their names, not of their registration, so a call finds the new tests
# by the label they lack. 100 calls over 8500 tests took 0.7 s of a
# configure step on the development Mac.
function(antic_test_area)
    foreach(area IN LISTS ARGN)
        if(NOT area IN_LIST ANTIC_TEST_AREAS)
            message(FATAL_ERROR "antic_test_area: ${area} is no area of "
                                "${ANTIC_TEST_AREAS_MAP}")
        endif()
    endforeach()
    get_property(current DIRECTORY PROPERTY ANTIC_TEST_AREA)
    get_property(tests DIRECTORY PROPERTY TESTS)
    set(new "")
    foreach(test IN LISTS tests)
        get_property(labelled TEST ${test} PROPERTY LABELS SET)
        if(NOT labelled)
            list(APPEND new ${test})
        endif()
    endforeach()
    if(NOT new STREQUAL "")
        if(current STREQUAL "")
            list(GET new 0 first)
            message(FATAL_ERROR "antic_test_area: ${first} and the tests "
                                "beside it stand before the first call")
        endif()
        set_property(TEST ${new} PROPERTY LABELS ${current})
    endif()
    set_property(DIRECTORY PROPERTY ANTIC_TEST_AREA "${ARGN}")
endfunction()

# Set <lines> to the lines of the map <file> that name a path, each as the
# path, one space and its words, and <wrong> to the numbers of the lines
# that are neither such a line, nor `areas:`, nor a comment or empty.
function(test_areas_lines file lines wrong)
    file(READ "${file}" text)
    string(REPLACE ";" "," text "${text}")
    string(REPLACE "[" "(" text "${text}")
    string(REPLACE "]" ")" text "${text}")
    string(REGEX REPLACE "\r?\n" ";" all "${text}")
    set(found "")
    set(bad "")
    set(number 0)
    foreach(line IN LISTS all)
        math(EXPR number "${number} + 1")
        if(line STREQUAL "" OR line MATCHES "^#" OR line MATCHES "^areas:")
            continue()
        endif()
        if(line MATCHES "^([^ ]+) +([^ ].*)$")
            set(path "${CMAKE_MATCH_1}")
            string(STRIP "${CMAKE_MATCH_2}" words)
            string(REGEX REPLACE " +" " " words "${words}")
            list(APPEND found "${path} ${words}")
        else()
            list(APPEND bad ${number})
        endif()
    endforeach()
    set(${lines} "${found}" PARENT_SCOPE)
    set(${wrong} "${bad}" PARENT_SCOPE)
endfunction()

# Set <out> to the lines of <file>, an empty line as an empty element. A
# `;` stands as `,`, a `[` as `<`, a `]` as `>` and a `\` as the byte 1,
# so no character of a line changes how the list splits.
function(test_areas_file_lines out file)
    file(READ "${file}" text)
    string(ASCII 1 escape)
    string(REPLACE "\\" "${escape}" text "${text}")
    string(REPLACE ";" "," text "${text}")
    string(REPLACE "[" "<" text "${text}")
    string(REPLACE "]" ">" text "${text}")
    string(REGEX REPLACE "\r?\n$" "" text "${text}")
    string(REGEX REPLACE "\r?\n" ";" lines "${text}")
    set(${out} "${lines}" PARENT_SCOPE)
endfunction()

# Set <out> to the words of the first line of the map <file> that names
# <path>, and to all when no line names it. A path of the map that ends in
# / names a directory and every file below it, and a * of any other path
# stands for any characters but /.
function(test_areas_words out file path)
    test_areas_lines("${file}" lines wrong)
    foreach(line IN LISTS lines)
        string(REGEX MATCH "^([^ ]*) (.*)$" parts "${line}")
        set(pattern "${CMAKE_MATCH_1}")
        set(words "${CMAKE_MATCH_2}")
        if(pattern MATCHES "/$")
            string(LENGTH "${pattern}" length)
            string(SUBSTRING "${path}" 0 ${length} start)
            if(start STREQUAL pattern)
                set(${out} "${words}" PARENT_SCOPE)
                return()
            endif()
            continue()
        endif()
        set(expression "${pattern}")
        foreach(special "\\" "." "+" "?" "^" "$" "(" ")" "|" "{" "}"
                        "[" "]")
            string(REPLACE "${special}" "\\${special}" expression
                   "${expression}")
        endforeach()
        string(REPLACE "*" "[^/]*" expression "${expression}")
        if(path MATCHES "^${expression}$")
            set(${out} "${words}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${out} all PARENT_SCOPE)
endfunction()

# Set <out> to the hunks of the diff <file>, each as old:count:new:count
# of its header, and <changed> to the lines it removes and adds.
function(test_areas_hunks out changed file)
    test_areas_file_lines(lines "${file}")
    set(hunks "")
    set(texts "")
    set(in_hunk FALSE)
    foreach(line IN LISTS lines)
        if(line MATCHES "^@@ -([0-9]+)(,([0-9]+))? \\+([0-9]+)(,([0-9]+))? @@")
            set(old_count 1)
            set(new_count 1)
            if(NOT "${CMAKE_MATCH_3}" STREQUAL "")
                set(old_count ${CMAKE_MATCH_3})
            endif()
            if(NOT "${CMAKE_MATCH_6}" STREQUAL "")
                set(new_count ${CMAKE_MATCH_6})
            endif()
            list(APPEND hunks
                 "${CMAKE_MATCH_1}:${old_count}:${CMAKE_MATCH_4}:${new_count}")
            set(in_hunk TRUE)
        elseif(in_hunk AND line MATCHES "^[-+]")
            list(APPEND texts "${line}")
        endif()
    endforeach()
    set(${out} "${hunks}" PARENT_SCOPE)
    set(${changed} "${texts}" PARENT_SCOPE)
endfunction()

# Set <out> to the tests whose lines the diff <diff> of a list of tests
# removes or adds, each named by the first word of its line, or to all.
# A line that is empty, a comment or names no test of the file <names>
# selects every test.
function(test_areas_select_lines out diff names)
    file(STRINGS "${names}" known)
    test_areas_hunks(hunks texts "${diff}")
    set(selected "")
    foreach(text IN LISTS texts)
        string(SUBSTRING "${text}" 1 -1 body)
        if(NOT body MATCHES "^([^ \t#]+)")
            set(${out} all PARENT_SCOPE)
            return()
        endif()
        set(name "${CMAKE_MATCH_1}")
        if(NOT name IN_LIST known)
            set(${out} all PARENT_SCOPE)
            return()
        endif()
        list(APPEND selected "${name}")
    endforeach()
    if(selected STREQUAL "")
        set(selected all)
    endif()
    list(REMOVE_DUPLICATES selected)
    list(SORT selected)
    set(${out} "${selected}" PARENT_SCOPE)
endfunction()

# Set <tied> to the lines of the CMake file <file> that hold cases of a
# list, each as line:list, <loops> to the bodies of the loops that read
# each list, each as list:first:last, and <quiet> to the lines that are
# empty or a comment alone and start outside a text. A list of cases is the
# arguments of a foreach(case ...) after its first line, read by its own
# loop, or those of a set(<name>_cases ...) after its first line, read by
# each foreach(case IN LISTS <name>_cases). A line of a list is left out
# when it is empty or a comment, when it holds a ( outside a text or text
# after its ), and when the list holds a text that its line does not end.
function(test_areas_case_lists tied loops quiet file)
    test_areas_file_lines(lines "${file}")
    string(ASCII 1 escape)
    set(quoted "\"([^\"${escape}]|${escape}.)*\"")
    set(in_text FALSE)
    set(silent "")
    set(number 0)
    set(list 0)
    set(depth 0)
    set(current "")
    set(stack "")
    set(lines_of "")
    set(bodies "")
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        if(NOT in_text AND line MATCHES "^[ \t]*(#.*)?$")
            list(APPEND silent ${number})
        endif()
        string(REGEX REPLACE "${escape}." "" marks "${line}")
        string(REGEX REPLACE "[^\"]" "" marks "${marks}")
        string(LENGTH "${marks}" mark_count)
        math(EXPR odd "${mark_count} % 2")
        if(odd EQUAL 1)
            if(in_text)
                set(in_text FALSE)
            else()
                set(in_text TRUE)
            endif()
        endif()
        string(REGEX REPLACE "${quoted}" "\"\"" code "${line}")
        string(REGEX REPLACE "#.*$" "" code "${code}")
        string(REGEX REPLACE "[^(]" "" opens "${code}")
        string(REGEX REPLACE "[^)]" "" closes "${code}")
        string(LENGTH "${opens}" open_count)
        string(LENGTH "${closes}" close_count)
        if(NOT current STREQUAL "")
            string(REGEX REPLACE "\"\"" "" bare "${code}")
            if(bare MATCHES "\"")
                set(broken_${current} TRUE)
            endif()
            if(open_count EQUAL 0 AND code MATCHES "^[^)]*\\)?[ \t]*$"
               AND NOT line MATCHES "^[ \t]*(#|$)")
                list(APPEND lines_of_${current} ${number})
            endif()
            math(EXPR depth "${depth} + ${open_count} - ${close_count}")
            if(depth LESS_EQUAL 0)
                set(body_${current} ${number})
                set(current "")
            endif()
            continue()
        endif()
        if(code MATCHES "^[ \t]*foreach[ \t]*\\(")
            if(code MATCHES "^[ \t]*foreach[ \t]*\\([ \t]*case[ \t]+IN[ \t]+LISTS[ \t]+([A-Za-z0-9_]+)[ \t]*\\)")
                list(APPEND stack "lists:${CMAKE_MATCH_1}:${number}")
            elseif(code MATCHES "^[ \t]*foreach[ \t]*\\([ \t]*case([ \t]|$)")
                math(EXPR list "${list} + 1")
                list(APPEND stack "list:${list}:${number}")
                set(current ${list})
            else()
                list(APPEND stack "other::${number}")
            endif()
        elseif(code MATCHES "^[ \t]*endforeach[ \t]*\\(")
            list(LENGTH stack size)
            if(size GREATER 0)
                list(POP_BACK stack top)
                string(REPLACE ":" ";" top "${top}")
                list(GET top 0 kind)
                list(GET top 1 name)
                list(GET top 2 first)
                math(EXPR last "${number} - 1")
                if(kind STREQUAL "list")
                    set(start ${body_${name}})
                    math(EXPR start "${start} + 1")
                    list(APPEND bodies "${name}:${start}:${last}")
                elseif(kind STREQUAL "lists")
                    math(EXPR start "${first} + 1")
                    list(APPEND bodies "${name}:${start}:${last}")
                endif()
            endif()
            continue()
        elseif(code MATCHES "^[ \t]*set[ \t]*\\([ \t]*([A-Za-z0-9_]+_cases)([ \t]|$)")
            math(EXPR list "${list} + 1")
            set(name_${list} "${CMAKE_MATCH_1}")
            set(current ${list})
        else()
            continue()
        endif()
        if(NOT current STREQUAL "")
            set(lines_of_${current} "")
            math(EXPR depth "${open_count} - ${close_count}")
            if(depth LESS_EQUAL 0)
                set(body_${current} ${number})
                set(current "")
            endif()
        endif()
    endforeach()
    set(found "")
    set(read "")
    if(list GREATER 0)
        foreach(id RANGE 1 ${list})
            if(broken_${id})
                continue()
            endif()
            foreach(at IN LISTS lines_of_${id})
                list(APPEND found "${at}:${id}")
            endforeach()
            foreach(body IN LISTS bodies)
                string(REPLACE ":" ";" parts "${body}")
                list(GET parts 0 owner)
                if(owner STREQUAL "${id}" OR
                   (DEFINED name_${id} AND owner STREQUAL "${name_${id}}"))
                    list(GET parts 1 first)
                    list(GET parts 2 last)
                    list(APPEND read "${id}:${first}:${last}")
                endif()
            endforeach()
        endforeach()
    endif()
    set(${tied} "${found}" PARENT_SCOPE)
    set(${loops} "${read}" PARENT_SCOPE)
    set(${quiet} "${silent}" PARENT_SCOPE)
endfunction()

# Set <out> to the tests of the loops whose lists of cases the diff <diff>
# of the CMake file changes, from the file <old> at the base, the file
# <new> of the tree and <json>, the list of ctest --show-only=json-v1 of
# the tree, or to all. A line that is empty or a comment alone selects no
# test. A hunk that removes cases and adds none, any other line outside a
# list and a list whose loops register no test select every test.
function(test_areas_select_cases out diff old new json)
    test_areas_hunks(hunks texts "${diff}")
    if(hunks STREQUAL "")
        set(${out} all PARENT_SCOPE)
        return()
    endif()
    test_areas_case_lists(old_tied old_loops old_quiet "${old}")
    test_areas_case_lists(new_tied new_loops new_quiet "${new}")
    set(ids "")
    foreach(hunk IN LISTS hunks)
        string(REPLACE ":" ";" parts "${hunk}")
        list(GET parts 0 old_first)
        list(GET parts 1 old_count)
        list(GET parts 2 new_first)
        list(GET parts 3 new_count)
        set(old_cases 0)
        set(new_cases 0)
        foreach(side old new)
            if(${side}_count EQUAL 0)
                continue()
            endif()
            math(EXPR last "${${side}_first} + ${${side}_count} - 1")
            foreach(at RANGE ${${side}_first} ${last})
                if(at IN_LIST ${side}_quiet)
                    continue()
                endif()
                math(EXPR ${side}_cases "${${side}_cases} + 1")
                set(id "")
                foreach(entry IN LISTS ${side}_tied)
                    if(entry MATCHES "^${at}:([0-9]+)$")
                        set(id ${CMAKE_MATCH_1})
                        break()
                    endif()
                endforeach()
                if(id STREQUAL "")
                    set(${out} all PARENT_SCOPE)
                    return()
                endif()
                if(side STREQUAL "new")
                    list(APPEND ids ${id})
                endif()
            endforeach()
        endforeach()
        if(new_cases EQUAL 0 AND old_cases GREATER 0)
            set(${out} all PARENT_SCOPE)
            return()
        endif()
    endforeach()
    if(ids STREQUAL "")
        set(${out} "" PARENT_SCOPE)
        return()
    endif()
    list(REMOVE_DUPLICATES ids)
    set(ranges "")
    foreach(id IN LISTS ids)
        set(hit_${id} FALSE)
        set(some FALSE)
        foreach(entry IN LISTS new_loops)
            if(entry MATCHES "^${id}:([0-9]+):([0-9]+)$")
                list(APPEND ranges "${id}:${CMAKE_MATCH_1}:${CMAKE_MATCH_2}")
                set(some TRUE)
            endif()
        endforeach()
        if(NOT some)
            set(${out} all PARENT_SCOPE)
            return()
        endif()
    endforeach()

    # DESIGN: the list is read line by line, by the indentation ctest gives
    # it, as tests/runners/run_test_areas.cmake reads it. A node of the
    # graph stands at six spaces and its fields at eight, a test at four
    # and its name and its node at six. A test belongs to a loop when a
    # node of its chain stands in the body of the loop in <new>.
    test_areas_file_lines(lines "${json}")
    string(ASCII 1 escape)
    string(REPLACE "\\" "${escape}" new_path "${new}")
    set(section "")
    set(file_index -1)
    set(wanted -1)
    set(node -1)
    set(selected "")
    set(name "")
    set(start "")
    foreach(line IN LISTS lines)
        if(line MATCHES "^    \"files\" :")
            set(section files)
        elseif(line MATCHES "^    \"nodes\" :")
            set(section nodes)
        elseif(line MATCHES "^  \"tests\" :")
            set(section tests)
        elseif(section STREQUAL "files")
            if(line MATCHES "^      \"(.*)\",?$")
                math(EXPR file_index "${file_index} + 1")
                if(CMAKE_MATCH_1 STREQUAL new_path)
                    set(wanted ${file_index})
                endif()
            endif()
        elseif(section STREQUAL "nodes")
            if(line MATCHES "^      {")
                math(EXPR node "${node} + 1")
                set(field_file "")
                set(field_line "")
            elseif(line MATCHES "^        \"file\" : ([0-9]+)")
                set(field_file ${CMAKE_MATCH_1})
            elseif(line MATCHES "^        \"line\" : ([0-9]+)")
                set(field_line ${CMAKE_MATCH_1})
            elseif(line MATCHES "^        \"parent\" : ([0-9]+)")
                set(parent_${node} ${CMAKE_MATCH_1})
            elseif(line MATCHES "^      }")
                if(field_file STREQUAL "${wanted}" AND
                   NOT field_line STREQUAL "")
                    set(line_${node} ${field_line})
                endif()
            endif()
        elseif(section STREQUAL "tests")
            if(line MATCHES "^      \"backtrace\" : ([0-9]+)")
                set(start ${CMAKE_MATCH_1})
            elseif(line MATCHES "^      \"name\" : \"(.*)\",?$")
                set(name "${CMAKE_MATCH_1}")
            elseif(line MATCHES "^    },?$")
                set(at "${start}")
                while(NOT at STREQUAL "")
                    if(DEFINED line_${at})
                        foreach(range IN LISTS ranges)
                            string(REPLACE ":" ";" parts "${range}")
                            list(GET parts 0 id)
                            list(GET parts 1 first)
                            list(GET parts 2 last)
                            if(line_${at} GREATER_EQUAL first AND
                               line_${at} LESS_EQUAL last)
                                list(APPEND selected "${name}")
                                set(hit_${id} TRUE)
                            endif()
                        endforeach()
                    endif()
                    set(at "${parent_${at}}")
                endwhile()
                set(name "")
                set(start "")
            endif()
        endif()
    endforeach()
    foreach(id IN LISTS ids)
        if(NOT hit_${id})
            set(${out} all PARENT_SCOPE)
            return()
        endif()
    endforeach()
    list(REMOVE_DUPLICATES selected)
    list(SORT selected)
    set(${out} "${selected}" PARENT_SCOPE)
endfunction()

# The file run as a script.
if(CMAKE_SCRIPT_MODE_FILE AND DEFINED SELECT)
    if(SELECT STREQUAL "words")
        file(STRINGS "${PATHS}" paths)
        set(text "")
        foreach(path IN LISTS paths)
            test_areas_words(words "${MAP}" "${path}")
            string(APPEND text "${path} ${words}\n")
        endforeach()
        file(WRITE "${OUT}" "${text}")
    elseif(SELECT STREQUAL "lines")
        test_areas_select_lines(selected "${DIFF}" "${NAMES}")
        list(JOIN selected "\n" text)
        file(WRITE "${OUT}" "${text}\n")
    elseif(SELECT STREQUAL "cases")
        test_areas_select_cases(selected "${DIFF}" "${OLD}" "${NEW}"
                                "${JSON}")
        if(selected STREQUAL "")
            file(WRITE "${OUT}" "")
        else()
            list(JOIN selected "\n" text)
            file(WRITE "${OUT}" "${text}\n")
        endif()
    else()
        message(FATAL_ERROR "SELECT takes words, lines or cases, not ${SELECT}")
    endif()
endif()
