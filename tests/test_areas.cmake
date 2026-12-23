# The areas of the tests and the map of tests/test-areas.txt, read by
# tests/CMakeLists.txt and src/native/CMakeLists.txt, which give every
# test its areas, and by tests/runners/run_test_areas.cmake, which checks
# the labels of the tree and the lines of the map.
#
# DESIGN: the answer of 2026-12-22 in docs/v2-decisions.md. The areas
# follow the structure of the code, and a change runs the tests of the
# areas its files name and never the whole suite. The areas of a test are
# labels of ctest. The rules of the map give them by the name of the test,
# so a new test of the matrix needs no line. A section of unit, repo or
# packaging names its area itself. "Choosing the tests of a change" in
# docs/notes/hosts-and-harness.md describes the whole.
#
# DESIGN: two labels are marks and no areas. `modes` marks a build of a
# program beside the one a change runs, and `refusal` a program of the
# matrix that the front end refuses. The run with --memory-checks is the
# strictest one of a matrix program, since it is a dev build with every
# check of the memory, so its dev and its release run carry `modes`. So
# does the dev build of a program of tests/programs/, whose plain run is
# the release build, and its x86-64 build. A test of core carries no
# `modes`, so core runs both ways.
#
# Run as a script, with cmake -P and SELECT, the file gives tools/compile.sh
# what a change selects:
#   SELECT=words  MAP, PATHS a file of one path per line and OUT, which
#                 gets one line per path: the path and its words
#   SELECT=areas  MAP and OUT, which gets the areas, one per line
#   SELECT=lines  DIFF the output of git diff -U0 of a list of tests such
#                 as tests/known-failures.txt, NAMES a file of the names
#                 of the tests of the tree and OUT
#   SELECT=cases  DIFF the output of git diff -U0 of tests/CMakeLists.txt,
#                 OLD the file at the base, NEW the file of the tree,
#                 JSON the output of ctest --show-only=json-v1 and OUT
#   SELECT=named  PATHS a file of one path of tests/ per line, FILES the test
#                 files of ctest, with a `,` between two, SOURCE the source
#                 directory as they spell it, OUT and UNTIED
#   SELECT=tests  LISTS the files that antic_test_area() wrote, with a `,`
#                 between two, WORDS a file of lines of a path and its
#                 words, TIED a file of lines of a path and one test, MODES
#                 on for every build of a program, BASE the areas every
#                 change selects, with a `,` between two, OUT and REPORT
# lines and cases give OUT the names of the tests, one per line, and after
# them a line `area core` when a changed line ties to no test. named gives
# OUT a line of a path and one test for each test whose command or properties
# name the path, and UNTIED the paths that no test names. tests gives
# OUT the names of the tests to run and REPORT the areas with their number
# of tests and the paths that asked for each.

set(ANTIC_TEST_AREAS_MAP "${CMAKE_CURRENT_LIST_DIR}/test-areas.txt")

# The words a line of the map may give in place of areas: no test, the
# tests whose command names the path, the tests whose lines a change of
# the path adds or removes, and the tests that a changed line of the path
# registers. The word beside areas that leaves out the refusals.
set(ANTIC_TEST_AREAS_WORDS none named lines cases)
set(ANTIC_TEST_AREAS_PROGRAMS programs)

# The marks of a test beside its areas, the area of a change that ties to
# no test, and the file of a build directory that lists its tests with
# their labels.
set(ANTIC_TEST_AREAS_MODES modes)
set(ANTIC_TEST_AREAS_REFUSAL refusal)
set(ANTIC_TEST_AREAS_CORE core)
set(ANTIC_TEST_AREAS_LIST test-areas-tests.txt)

# The most tests that one changed runner selects, and the directory of the
# runners.
# DESIGN: some runners are named by 2000 tests. A change of one runs the
# tests of core among them and an even share of the rest up to this count.
# Any other file selects every test that names it, since a commit that adds
# or changes a case must run that case.
set(ANTIC_TEST_AREAS_MOST 150)
set(ANTIC_TEST_AREAS_RUNNERS tests/runners/)

# Set <out> to the areas of the map <file>, the words of its lines that
# start with `areas:`.
function(test_areas_set out file)
    file(STRINGS "${file}" lines REGEX "^areas:")
    if(lines STREQUAL "")
        message(FATAL_ERROR "${file} holds no line that starts with areas:")
    endif()
    list(TRANSFORM lines REPLACE "^areas: *" "")
    list(JOIN lines " " areas)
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

# Label each test of ARGN by the rules of the map: the areas of the first
# line `test` whose expression matches its name from the start, and those
# of each line `also` that does. A test without a rule gets no area, which
# test_areas refuses.
function(test_areas_label)
    set(rest "${ARGN}")
    set(label_names "")
    test_areas_rules("${ANTIC_TEST_AREAS_MAP}" rules)
    foreach(rule IN LISTS rules)
        string(REPLACE " " ";" words "${rule}")
        list(POP_FRONT words kind expression)
        if(kind STREQUAL "test")
            set(found "${rest}")
        else()
            set(found "${ARGN}")
        endif()
        list(FILTER found INCLUDE REGEX "^(${expression})")
        if(found STREQUAL "")
            continue()
        endif()
        if(kind STREQUAL "test")
            list(FILTER rest EXCLUDE REGEX "^(${expression})")
        endif()
        foreach(test IN LISTS found)
            list(APPEND areas_of_${test} ${words})
        endforeach()
    endforeach()
    foreach(test IN LISTS ARGN)
        set(labels "${areas_of_${test}}")
        if(labels STREQUAL "")
            # Set and empty, so no later section gives it an area.
            set_property(TEST ${test} PROPERTY LABELS "")
            continue()
        endif()
        if(test MATCHES "^matrix_.*_refused$")
            list(APPEND labels ${ANTIC_TEST_AREAS_REFUSAL})
        elseif(NOT ANTIC_TEST_AREAS_CORE IN_LIST labels)
            set(run "")
            if(test MATCHES "^(matrix_.*)_(dev|release)$")
                set(run "${CMAKE_MATCH_1}_memory_checks")
            elseif(test MATCHES "^(program_.*)_(dev|macos-x86_64)$")
                set(run "${CMAKE_MATCH_1}")
            endif()
            if(run AND TEST "${run}")
                list(APPEND labels ${ANTIC_TEST_AREAS_MODES})
            endif()
        endif()
        list(REMOVE_DUPLICATES labels)
        set_property(TEST ${test} PROPERTY LABELS ${labels})
    endforeach()
endfunction()

# antic_test_area(<area>...) gives every test of the directory without a
# label the areas of the call before, and names the areas of the tests
# registered after it. The word rules in place of areas takes them from
# the rules of the map. A test that sets LABELS itself keeps them. The last
# call of a directory names no area and writes the list of its tests with
# their labels.
#
# DESIGN: the property TESTS of a directory lists the tests in the order
# of their names, not of their registration, so a call finds the new tests
# by the label they lack. 100 calls over 8500 tests took 0.7 s of a
# configure step on the development Mac.
function(antic_test_area)
    foreach(area IN LISTS ARGN)
        if(NOT area IN_LIST ANTIC_TEST_AREAS AND NOT area STREQUAL "rules")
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
        elseif(current STREQUAL "rules")
            test_areas_label(${new})
        else()
            set_property(TEST ${new} PROPERTY LABELS ${current})
        endif()
    endif()
    set_property(DIRECTORY PROPERTY ANTIC_TEST_AREA "${ARGN}")
    if("${ARGN}" STREQUAL "")
        set(text "")
        foreach(test IN LISTS tests)
            get_property(labels TEST ${test} PROPERTY LABELS)
            list(JOIN labels " " labels)
            string(APPEND text "${test} ${labels}\n")
        endforeach()
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${ANTIC_TEST_AREAS_LIST}"
             "${text}")
    endif()
endfunction()

# Set <out> to the rules of the names of tests of the map <file>, each as
# its line with one space between two words.
function(test_areas_rules file out)
    file(STRINGS "${file}" lines REGEX "^(test|also) ")
    list(TRANSFORM lines STRIP)
    list(TRANSFORM lines REPLACE " +" " ")
    set(${out} "${lines}" PARENT_SCOPE)
endfunction()

# Set <lines> to the lines of the map <file> that name a path, each as the
# path, one space and its words, and <wrong> to the numbers of the lines
# that are neither such a line, nor `areas:`, nor a rule of the names of
# tests, nor a comment or empty.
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
        if(line STREQUAL "" OR line MATCHES "^#" OR line MATCHES "^areas:" OR
           line MATCHES "^(test|also) ")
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
# <path>, and to an empty list when no line names it. A path of the map
# that ends in / names a directory and every file below it, and a * of any
# other path stands for any characters but /.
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
    set(${out} "" PARENT_SCOPE)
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
# removes or adds, each named by the first word of its line, and <untied>
# to whether a line names no test of the file <names>. A line that is empty
# or a comment selects nothing.
function(test_areas_select_lines out untied diff names)
    file(STRINGS "${names}" known)
    test_areas_hunks(hunks texts "${diff}")
    set(selected "")
    set(missed FALSE)
    foreach(text IN LISTS texts)
        string(SUBSTRING "${text}" 1 -1 body)
        if(NOT body MATCHES "^([^ \t#]+)")
            continue()
        endif()
        set(name "${CMAKE_MATCH_1}")
        if(name IN_LIST known)
            list(APPEND selected "${name}")
        else()
            set(missed TRUE)
        endif()
    endforeach()
    list(REMOVE_DUPLICATES selected)
    list(SORT selected)
    set(${out} "${selected}" PARENT_SCOPE)
    set(${untied} ${missed} PARENT_SCOPE)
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

# Set <out> to the command of each line of <wanted>, numbers of lines of
# the CMake file <file>, as line:first:last, where first and last are the
# lines the command spans. A line that is empty or a comment alone outside
# a command and a text has no command. A text and a comment hold no
# parenthesis of the command.
function(test_areas_commands out file wanted)
    test_areas_file_lines(lines "${file}")
    string(ASCII 1 escape)
    set(quoted "\"[^\"]*\"")
    set(in_text FALSE)
    set(depth 0)
    set(first "")
    set(pending "")
    set(found "")
    set(number 0)
    foreach(line IN LISTS lines)
        math(EXPR number "${number} + 1")
        string(REGEX REPLACE "${escape}." "" code "${line}")
        if(in_text)
            string(FIND "${code}" "\"" at)
            if(at EQUAL -1)
                set(code "")
            else()
                math(EXPR at "${at} + 1")
                string(SUBSTRING "${code}" ${at} -1 code)
                set(in_text FALSE)
            endif()
        elseif(first STREQUAL "" AND code MATCHES "^[ \t]*(#.*)?$")
            continue()
        endif()
        if(first STREQUAL "")
            set(first ${number})
            set(depth 0)
        endif()
        if(number IN_LIST wanted)
            list(APPEND pending ${number})
        endif()
        if(NOT in_text OR NOT code STREQUAL "")
            string(REGEX REPLACE "${quoted}" "" code "${code}")
            string(FIND "${code}" "\"" at)
            if(NOT at EQUAL -1)
                string(SUBSTRING "${code}" 0 ${at} code)
                set(in_text TRUE)
            endif()
            string(REGEX REPLACE "#.*$" "" code "${code}")
            string(REGEX REPLACE "[^(]" "" opens "${code}")
            string(REGEX REPLACE "[^)]" "" closes "${code}")
            string(LENGTH "${opens}" open_count)
            string(LENGTH "${closes}" close_count)
            math(EXPR depth "${depth} + ${open_count} - ${close_count}")
        endif()
        if(NOT in_text AND depth LESS_EQUAL 0)
            foreach(at IN LISTS pending)
                list(APPEND found "${at}:${first}:${number}")
            endforeach()
            set(pending "")
            set(first "")
        endif()
    endforeach()
    set(${out} "${found}" PARENT_SCOPE)
endfunction()

# Set <out> to the tests of the loops whose lists of cases the diff <diff>
# of the CMake file changes, and to those registered by the commands that
# hold a line it adds or changes outside a list, from the file <old> at the
# base, the file <new> of the tree and <json>, the list of ctest
# --show-only=json-v1 of the tree. Set <untied> to whether a changed line
# ties to no test. A line that is empty or a comment alone selects no test.
# A line outside a list selects the tests whose chain of frames in <json>
# holds the first line of its command. A hunk that removes lines and adds
# none, a command that registers no test and a list whose loops register
# no test tie to no test.
function(test_areas_select_cases out untied diff old new json)
    test_areas_hunks(hunks texts "${diff}")
    set(${out} "" PARENT_SCOPE)
    if(hunks STREQUAL "")
        set(${untied} TRUE PARENT_SCOPE)
        return()
    endif()
    set(missed FALSE)
    test_areas_case_lists(old_tied old_loops old_quiet "${old}")
    test_areas_case_lists(new_tied new_loops new_quiet "${new}")
    set(ids "")
    set(outside "")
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
                if(side STREQUAL "new")
                    if(id STREQUAL "")
                        list(APPEND outside ${at})
                    else()
                        list(APPEND ids ${id})
                    endif()
                endif()
            endforeach()
        endforeach()
        if(new_cases EQUAL 0 AND old_cases GREATER 0)
            set(missed TRUE)
        endif()
    endforeach()
    # A line outside a list ties to the command it stands in, and the
    # command to the tests whose frames ctest places on its first line.
    set(ranges "")
    set(commands "")
    if(NOT outside STREQUAL "")
        test_areas_commands(spans "${new}" "${outside}")
        foreach(at IN LISTS outside)
            set(first "")
            foreach(entry IN LISTS spans)
                if(entry MATCHES "^${at}:([0-9]+):([0-9]+)$")
                    set(first "${CMAKE_MATCH_1}")
                    break()
                endif()
            endforeach()
            if(first STREQUAL "")
                set(missed TRUE)
                continue()
            endif()
            list(APPEND commands "r${first}")
            list(APPEND ranges "r${first}:${first}:${first}")
        endforeach()
        list(REMOVE_DUPLICATES commands)
        list(REMOVE_DUPLICATES ranges)
        foreach(id IN LISTS commands)
            set(hit_${id} FALSE)
        endforeach()
    endif()
    if(ids STREQUAL "" AND commands STREQUAL "")
        set(${untied} ${missed} PARENT_SCOPE)
        return()
    endif()
    list(REMOVE_DUPLICATES ids)
    foreach(id IN LISTS ids)
        set(hit_${id} FALSE)
        foreach(entry IN LISTS new_loops)
            if(entry MATCHES "^${id}:([0-9]+):([0-9]+)$")
                list(APPEND ranges "${id}:${CMAKE_MATCH_1}:${CMAKE_MATCH_2}")
            endif()
        endforeach()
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
    foreach(id IN LISTS ids commands)
        if(NOT hit_${id})
            set(missed TRUE)
        endif()
    endforeach()
    list(REMOVE_DUPLICATES selected)
    list(SORT selected)
    set(${out} "${selected}" PARENT_SCOPE)
    set(${untied} ${missed} PARENT_SCOPE)
endfunction()

# Set <out> to <text> with the bytes 1 to 4 for `\`, `;`, `[` and `]`, which
# change how a list splits, or to the text they stand for when BACK follows.
function(test_areas_guard out text)
    set(byte 0)
    foreach(special "\\" "SEMICOLON" "[" "]")
        if(special STREQUAL "SEMICOLON")
            set(special ";")
        endif()
        math(EXPR byte "${byte} + 1")
        string(ASCII ${byte} mark)
        if(ARGN STREQUAL "BACK")
            string(REPLACE "${mark}" "${special}" text "${text}")
        else()
            string(REPLACE "${special}" "${mark}" text "${text}")
        endif()
    endforeach()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# Set <near> to the texts that name the path <path> in a test file, the
# file and a file of its stem beside it, and <far> to those that name a
# directory that holds it, up to its first one. Each ends in a character
# that may end a word there.
function(test_areas_named_texts near far path)
    string(ASCII 2 semicolon)
    string(ASCII 4 close)
    set(ends "\"" "," "${semicolon}" "${close}")
    string(REGEX REPLACE "/[^/]*$" "" directory "${path}")
    string(REGEX REPLACE "^.*/" "" file "${path}")
    string(REGEX REPLACE "\\..*$" "" stem "${file}")
    set(texts "")
    foreach(end IN LISTS ends)
        list(APPEND texts "${path}${end}")
    endforeach()
    if(NOT stem STREQUAL "")
        list(APPEND texts "${directory}/${stem}.")
    endif()
    set(${near} "${texts}" PARENT_SCOPE)
    set(texts "")
    while(TRUE)
        foreach(end IN LISTS ends ITEMS "/\"")
            list(APPEND texts "${directory}${end}")
        endforeach()
        if(NOT directory MATCHES "/")
            break()
        endif()
        string(REGEX REPLACE "/[^/]*$" "" directory "${directory}")
    endwhile()
    set(${far} "${texts}" PARENT_SCOPE)
endfunction()

# Write to the file <out> a line of a path of the file <paths> and one test
# for each test that names it, the paths in their order and the tests of each
# by name, and to the file <untied> the paths that no test names. <files> are the test files of
# ctest and <source> the source directory as they spell it. A path that no
# command and no property names takes the tests that name a directory that
# holds it.
#
# DESIGN: one pass over the test files serves every path. They hold 9 MB,
# and a search of them for each path took minutes for a change of 700
# files. `is_<text>` marks a text to find and `goes_on_<text>` the start of
# a longer one. Each path in the test files looks up its own starts, up to
# each character that may end a word. The lines go to the file path by path,
# since a variable of 30 MB is copied whole by each addition to it.
function(test_areas_select_named out untied paths files source)
    string(ASCII 2 semicolon)
    string(ASCII 4 close)
    string(ASCII 5 here)
    set(ends "\",.${semicolon}${close}")
    set(word "^([^${ends}]*[${ends}])(.*)$")
    file(READ "${paths}" text)
    test_areas_guard(text "${text}")
    string(REGEX REPLACE "\n$" "" text "${text}")
    string(REPLACE "\n" ";" wanted "${text}")
    foreach(path IN LISTS wanted)
        test_areas_named_texts(near far "${path}")
        foreach(text IN LISTS near far)
            set("is_${text}" TRUE)
            set(start "")
            while(text MATCHES "${word}")
                string(APPEND start "${CMAKE_MATCH_1}")
                set(text "${CMAKE_MATCH_2}")
                if(NOT text STREQUAL "")
                    set("goes_on_${start}" TRUE)
                endif()
            endwhile()
        endforeach()
    endforeach()

    test_areas_guard(root "${source}/")
    foreach(file IN LISTS files)
        file(READ "${file}" text)
        test_areas_guard(text "${text}")
        string(REPLACE "${root}" "${here}" text "${text}")
        string(REPLACE "\n" ";" lines "${text}")
        foreach(line IN LISTS lines)
            if(NOT line MATCHES "^(add_test|set_tests_properties)\\(\"([^\"]*)\"")
                continue()
            endif()
            set(test "${CMAKE_MATCH_2}")
            string(REGEX MATCHALL "${here}[^${here}]+" places "${line}")
            list(REMOVE_DUPLICATES places)
            foreach(place IN LISTS places)
                string(SUBSTRING "${place}" 1 -1 place)
                set(start "")
                while(place MATCHES "${word}")
                    string(APPEND start "${CMAKE_MATCH_1}")
                    set(place "${CMAKE_MATCH_2}")
                    if(DEFINED "is_${start}")
                        list(APPEND "tests_${start}" "${test}")
                    endif()
                    if(NOT DEFINED "goes_on_${start}")
                        break()
                    endif()
                endwhile()
            endforeach()
        endforeach()
    endforeach()

    file(WRITE "${out}" "")
    file(WRITE "${untied}" "")
    foreach(path IN LISTS wanted)
        test_areas_named_texts(near far "${path}")
        foreach(texts near far)
            set(tests "")
            foreach(text IN LISTS ${texts})
                set(name "tests_${text}")
                list(APPEND tests ${${name}})
            endforeach()
            if(NOT tests STREQUAL "")
                break()
            endif()
        endforeach()
        test_areas_guard(path "${path}" BACK)
        if(tests STREQUAL "")
            file(APPEND "${untied}" "${path}\n")
            continue()
        endif()
        list(REMOVE_DUPLICATES tests)
        list(SORT tests)
        list(JOIN tests "\n${path} " text)
        test_areas_guard(text "${path} ${text}\n" BACK)
        file(APPEND "${out}" "${text}")
    endforeach()
endfunction()

# Set <out> to the tests a change runs, in the order of <lists>, and
# <report> to the lines that say why. <lists> are the files of tests with
# their labels, <words> a file of lines of a path and its words, <tied> a
# file of lines of a path and one test, <modes> whether every build of a
# program runs and <base> the areas every change selects.
function(test_areas_select_tests out report lists words tied modes base)
    # The paths that ask for each area, and whether one of them asks for
    # the refusals as well.
    set(wanted "")
    file(STRINGS "${words}" lines)
    foreach(line IN LISTS lines)
        string(REPLACE " " ";" areas "${line}")
        list(POP_FRONT areas path)
        set(programs FALSE)
        if(ANTIC_TEST_AREAS_PROGRAMS IN_LIST areas)
            set(programs TRUE)
            list(REMOVE_ITEM areas ${ANTIC_TEST_AREAS_PROGRAMS})
        endif()
        foreach(area IN LISTS areas)
            list(APPEND wanted ${area})
            list(APPEND paths_${area} "${path}")
            if(NOT programs)
                set(refusals_${area} TRUE)
            endif()
        endforeach()
    endforeach()
    foreach(area IN LISTS base)
        list(APPEND wanted ${area})
        list(APPEND paths_${area} "every change")
    endforeach()
    list(REMOVE_DUPLICATES wanted)
    foreach(area IN LISTS wanted)
        set(count_${area} 0)
    endforeach()

    set(selected "")
    set(core "")
    foreach(list IN LISTS lists)
        file(STRINGS "${list}" lines)
        foreach(line IN LISTS lines)
            string(REPLACE " " ";" labels "${line}")
            list(POP_FRONT labels test)
            if(ANTIC_TEST_AREAS_CORE IN_LIST labels)
                list(APPEND core "${test}")
            endif()
            if(NOT modes AND ANTIC_TEST_AREAS_MODES IN_LIST labels)
                continue()
            endif()
            set(refusal FALSE)
            if(ANTIC_TEST_AREAS_REFUSAL IN_LIST labels)
                set(refusal TRUE)
            endif()
            set(hit FALSE)
            foreach(area IN LISTS labels)
                if(DEFINED count_${area} AND
                   (NOT refusal OR refusals_${area}))
                    math(EXPR count_${area} "${count_${area}} + 1")
                    set(hit TRUE)
                endif()
            endforeach()
            if(hit)
                list(APPEND selected "${test}")
            endif()
        endforeach()
    endforeach()

    set(text "")
    foreach(area IN LISTS wanted)
        list(LENGTH paths_${area} count)
        list(SUBLIST paths_${area} 0 3 some)
        list(JOIN some ", " some)
        if(count GREATER 3)
            math(EXPR count "${count} - 3")
            string(APPEND some " and ${count} more")
        endif()
        string(APPEND text
               "area ${area}, ${count_${area}} tests, for ${some}\n")
    endforeach()

    # The tests a file names or registers, up to ANTIC_TEST_AREAS_MOST for
    # a runner.
    set(from "")
    file(STRINGS "${tied}" lines)
    foreach(line IN LISTS lines)
        string(REGEX MATCH "^([^ ]*) (.*)$" parts "${line}")
        string(MAKE_C_IDENTIFIER "${CMAKE_MATCH_1}" id)
        if(NOT DEFINED tests_${id})
            list(APPEND from "${CMAKE_MATCH_1}")
        endif()
        list(APPEND tests_${id} "${CMAKE_MATCH_2}")
    endforeach()
    foreach(path IN LISTS from)
        string(MAKE_C_IDENTIFIER "${path}" id)
        list(REMOVE_DUPLICATES tests_${id})
        list(LENGTH tests_${id} count)
        set(taken "${tests_${id}}")
        string(FIND "${path}" "${ANTIC_TEST_AREAS_RUNNERS}" runner)
        if(runner EQUAL 0 AND count GREATER ANTIC_TEST_AREAS_MOST)
            set(taken "")
            math(EXPR step
                 "(${count} + ${ANTIC_TEST_AREAS_MOST} - 1) / ${ANTIC_TEST_AREAS_MOST}")
            set(at 0)
            foreach(test IN LISTS tests_${id})
                math(EXPR turn "${at} % ${step}")
                math(EXPR at "${at} + 1")
                if(turn EQUAL 0 OR test IN_LIST core)
                    list(APPEND taken "${test}")
                endif()
            endforeach()
        endif()
        list(LENGTH taken some)
        string(APPEND text "${path} names or registers ${count} tests")
        if(some LESS count)
            string(APPEND text ", of which ${some} run")
        endif()
        string(APPEND text "\n")
        list(APPEND selected ${taken})
    endforeach()
    list(REMOVE_DUPLICATES selected)
    set(${out} "${selected}" PARENT_SCOPE)
    set(${report} "${text}" PARENT_SCOPE)
endfunction()

# Write the tests <names> to OUT, one per line, and after them the line
# `area core` when <untied> holds.
function(test_areas_write names untied)
    if(untied)
        list(APPEND names "area ${ANTIC_TEST_AREAS_CORE}")
    endif()
    list(JOIN names "\n" text)
    if(NOT text STREQUAL "")
        string(APPEND text "\n")
    endif()
    file(WRITE "${OUT}" "${text}")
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
    elseif(SELECT STREQUAL "areas")
        test_areas_set(areas "${MAP}")
        test_areas_write("${areas}" FALSE)
    elseif(SELECT STREQUAL "lines")
        test_areas_select_lines(selected untied "${DIFF}" "${NAMES}")
        test_areas_write("${selected}" ${untied})
    elseif(SELECT STREQUAL "cases")
        test_areas_select_cases(selected untied "${DIFF}" "${OLD}" "${NEW}"
                                "${JSON}")
        test_areas_write("${selected}" ${untied})
    elseif(SELECT STREQUAL "named")
        string(REPLACE "," ";" FILES "${FILES}")
        test_areas_select_named("${OUT}" "${UNTIED}" "${PATHS}" "${FILES}"
                                "${SOURCE}")
    elseif(SELECT STREQUAL "tests")
        string(REPLACE "," ";" LISTS "${LISTS}")
        string(REPLACE "," ";" BASE "${BASE}")
        test_areas_select_tests(selected report "${LISTS}" "${WORDS}"
                                "${TIED}" "${MODES}" "${BASE}")
        test_areas_write("${selected}" FALSE)
        file(WRITE "${REPORT}" "${report}")
    else()
        message(FATAL_ERROR
            "SELECT takes words, areas, lines, cases, named or tests, not ${SELECT}")
    endif()
endif()
