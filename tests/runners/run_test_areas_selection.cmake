# tests/test_areas.cmake run as a script chooses the tests of `./c test
# changed` and `./c test areas`: the words of the map for each changed path,
# the tests whose lines a change of tests/known-failures.txt adds or
# removes, the tests that the changed lines of tests/CMakeLists.txt
# register, and the tests of the areas with their report. A line that ties
# to no test gives the area core and never every test. Run with cmake -P
# and these values:
#   AREAS  tests/test_areas.cmake
#   MAP    tests/test-areas.txt
#   WORK   a directory for the files

cmake_minimum_required(VERSION 3.21)

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(failures "")

# Run the script with SELECT=<select> and the values after it, and compare
# the lines it writes with <expected>, a list.
function(selection_case name expected select)
    set(out "${WORK}/${name}.out")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSELECT=${select}" ${ARGN}
                            "-DOUT=${out}" -P "${AREAS}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE output
                    ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        set(failures "${failures}${name}: failed with ${status}\n${output}${err}\n"
            PARENT_SCOPE)
        return()
    endif()
    if(NOT EXISTS "${out}")
        set(failures "${failures}${name}: wrote no file\n" PARENT_SCOPE)
        return()
    endif()
    file(STRINGS "${out}" lines)
    if(NOT "${lines}" STREQUAL "${expected}")
        set(failures "${failures}${name}: wrote `${lines}`, not `${expected}`\n"
            PARENT_SCOPE)
    endif()
endfunction()

# The words of the map for each path, in the order of the paths.
set(map "areas: core flow unit\ndocs/ none\nsrc/a.* programs flow core\ntools/*-pin core\ntests/list.txt lines\ntests/ named\ntest program_ flow\n")
file(WRITE "${WORK}/map.txt" "${map}")
set(paths docs/a.md src/a.c src/a.h src/b.c tools/x-pin tools/keys/x-pin
    tests/list.txt tests/runners/a.cmake)
list(JOIN paths "\n" text)
file(WRITE "${WORK}/paths.txt" "${text}\n")
selection_case(words
    "docs/a.md none;src/a.c programs flow core;src/a.h programs flow core;src/b.c ;tools/x-pin core;tools/keys/x-pin ;tests/list.txt lines;tests/runners/a.cmake named"
    words "-DMAP=${WORK}/map.txt" "-DPATHS=${WORK}/paths.txt")
selection_case(areas "core;flow;unit" areas "-DMAP=${WORK}/map.txt")

# The lines of tests/known-failures.txt. Each names a test of the tree by
# its first word.
file(WRITE "${WORK}/names.txt" "trace_nested\nunit_modules\nclib_created\n")
function(lines_case name expected diff)
    file(WRITE "${WORK}/${name}.diff" "${diff}")
    selection_case(${name} "${expected}" lines
        "-DDIFF=${WORK}/${name}.diff" "-DNAMES=${WORK}/names.txt")
    set(failures "${failures}" PARENT_SCOPE)
endfunction()
set(head "diff --git a/tests/known-failures.txt b/tests/known-failures.txt\n--- a/tests/known-failures.txt\n+++ b/tests/known-failures.txt\n")
lines_case(lines_removed clib_created
    "${head}@@ -22 +21,0 @@\n-clib_created T441 It fails.\n")
lines_case(lines_both "clib_created;unit_modules"
    "${head}@@ -20,0 +21 @@\n+unit_modules T443 It fails.\n@@ -22 +23 @@\n-clib_created T441 It fails.\n+clib_created T441 It fails twice.\n")
lines_case(lines_comment "" "${head}@@ -3 +3 @@\n-# One line.\n+# One line each.\n")
lines_case(lines_empty "" "${head}@@ -3,0 +4 @@\n+\n")
lines_case(lines_unknown "area core" "${head}@@ -20,0 +21 @@\n+no_such_test T999 It fails.\n")
lines_case(lines_unknown_beside "clib_created;area core"
    "${head}@@ -20,0 +21,2 @@\n+no_such_test T999 It fails.\n+clib_created T441 It fails.\n")

# The lists of cases of tests/CMakeLists.txt. The list of tests holds the
# line of each registration, as ctest --show-only=json-v1 writes it, and
# error_gamma stands in a function of another file that line 7 calls.
# Lines 22 to 26 hold new registrations: probe, helper_delta, which the
# helper of the other file registers, long over two lines and a set().
set(old_text [=[# The refusals.
foreach(case
        "alpha|x")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    add_test(NAME error_${name} COMMAND x)
endforeach()
set(tool_cases one two
    three)
foreach(case IN LISTS tool_cases)
    add_test(NAME tool_${case} COMMAND x)
endforeach()
add_test(NAME other COMMAND x)
set(empty_cases a
    b)
]=])
set(new_text [=[# The refusals.
foreach(case
        "alpha|x"
        "beta|y,[0-9]+(a)")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    add_test(NAME error_${name} COMMAND x)
endforeach()
set(tool_cases one two
    # the third and the fourth
    three four)
foreach(case IN LISTS tool_cases)
    add_test(NAME tool_${case} COMMAND x)
endforeach()
add_test(NAME other COMMAND x)
set(empty_cases a
    b)
set(text "one
# inside a text
two")

add_test(NAME probe COMMAND x)
helper(delta)
add_test(NAME long
    COMMAND x "(")
set(probe_flag ON)
]=])
file(WRITE "${WORK}/old.txt" "${old_text}")
file(WRITE "${WORK}/new.txt" "${new_text}")
file(WRITE "${WORK}/tests.json" "{
  \"backtraceGraph\" :
  {
    \"commands\" :
    [
      \"add_test\",
      \"helper\"
    ],
    \"files\" :
    [
      \"${WORK}/new.txt\",
      \"${WORK}/helper.cmake\"
    ],
    \"nodes\" :
    [
      {
        \"file\" : 0
      },
      {
        \"command\" : 0,
        \"file\" : 0,
        \"line\" : 7,
        \"parent\" : 0
      },
      {
        \"command\" : 0,
        \"file\" : 0,
        \"line\" : 13,
        \"parent\" : 0
      },
      {
        \"command\" : 0,
        \"file\" : 0,
        \"line\" : 15,
        \"parent\" : 0
      },
      {
        \"command\" : 0,
        \"file\" : 1,
        \"line\" : 7,
        \"parent\" : 1
      },
      {
        \"command\" : 0,
        \"file\" : 0,
        \"line\" : 22,
        \"parent\" : 0
      },
      {
        \"command\" : 1,
        \"file\" : 0,
        \"line\" : 23,
        \"parent\" : 0
      },
      {
        \"command\" : 0,
        \"file\" : 1,
        \"line\" : 7,
        \"parent\" : 6
      },
      {
        \"command\" : 0,
        \"file\" : 0,
        \"line\" : 24,
        \"parent\" : 0
      }
    ]
  },
  \"kind\" : \"ctestInfo\",
  \"tests\" :
  [
    {
      \"backtrace\" : 1,
      \"name\" : \"error_alpha\"
    },
    {
      \"backtrace\" : 1,
      \"name\" : \"error_beta\"
    },
    {
      \"backtrace\" : 4,
      \"name\" : \"error_gamma\"
    },
    {
      \"backtrace\" : 2,
      \"name\" : \"tool_one\"
    },
    {
      \"backtrace\" : 2,
      \"name\" : \"tool_four\"
    },
    {
      \"backtrace\" : 3,
      \"name\" : \"other\"
    },
    {
      \"backtrace\" : 5,
      \"name\" : \"probe\"
    },
    {
      \"backtrace\" : 7,
      \"name\" : \"helper_delta\"
    },
    {
      \"backtrace\" : 8,
      \"name\" : \"long\"
    }
  ],
  \"version\" :
  {
    \"major\" : 1,
    \"minor\" : 0
  }
}
")
function(cases_case name expected diff)
    file(WRITE "${WORK}/${name}.diff" "${diff}")
    selection_case(${name} "${expected}" cases
        "-DDIFF=${WORK}/${name}.diff" "-DOLD=${WORK}/old.txt"
        "-DNEW=${WORK}/new.txt" "-DJSON=${WORK}/tests.json")
    set(failures "${failures}" PARENT_SCOPE)
endfunction()
set(head "diff --git a/tests/CMakeLists.txt b/tests/CMakeLists.txt\n--- a/tests/CMakeLists.txt\n+++ b/tests/CMakeLists.txt\n")
# A case added at the end of a list, whose last line changes.
cases_case(cases_added "error_alpha;error_beta;error_gamma"
    "${head}@@ -3 +3,2 @@\n-        \"alpha|x\")\n+        \"alpha|x\"\n+        \"beta|y,[0-9]+(a)\")\n")
# A case of a list that a foreach(case IN LISTS) reads.
cases_case(cases_listed "tool_four;tool_one"
    "${head}@@ -9 +11 @@\n-    three)\n+    three four)\n")
cases_case(cases_both "error_alpha;error_beta;error_gamma;tool_four;tool_one"
    "${head}@@ -3 +3,2 @@\n-        \"alpha|x\")\n+        \"alpha|x\"\n+        \"beta|y,[0-9]+(a)\")\n@@ -9 +11 @@\n-    three)\n+    three four)\n")
# A comment and an empty line select no test, in a list or outside it,
# and beside a case they leave the tests of its loop. A line of a text
# that spans lines is no comment.
cases_case(cases_comment "" "${head}@@ -8,0 +10 @@\n+x\n")
cases_case(cases_comment_outside "" "${head}@@ -1 +1 @@\n-x\n+x\n")
cases_case(cases_comment_removed "" "${head}@@ -1 +0,0 @@\n-x\n")
cases_case(cases_blank "" "${head}@@ -15,0 +21 @@\n+\n")
cases_case(cases_comment_and_case "tool_four;tool_one"
    "${head}@@ -8,0 +10 @@\n+x\n@@ -9 +11 @@\n-x\n+x\n")
cases_case(cases_text "area core" "${head}@@ -15,0 +19 @@\n+x\n")
# A changed line outside a list selects the tests its command registers.
# The first line of a list and a line of the body of its loop select the
# area core.
cases_case(cases_registration other "${head}@@ -13 +15 @@\n-x\n+x\n")
cases_case(cases_opener "area core" "${head}@@ -2 +2 @@\n-x\n+x\n")
cases_case(cases_body "error_alpha;error_beta;error_gamma"
    "${head}@@ -6 +7 @@\n-x\n+x\n")
# Lines added outside a list select the tests that ctest registers from
# them, through any frame of the file: a new add_test, a new call of a helper whose
# add_test stands in another file, and a registration over two lines.
cases_case(cases_new_test probe "${head}@@ -21,0 +22 @@\n+x\n")
cases_case(cases_new_call helper_delta "${head}@@ -21,0 +23 @@\n+x\n")
cases_case(cases_new_lines long "${head}@@ -21,0 +24,2 @@\n+x\n+x\n")
cases_case(cases_new_three "helper_delta;long;probe"
    "${head}@@ -21,0 +22,4 @@\n+x\n+x\n+x\n+x\n")
cases_case(cases_new_and_case "probe;tool_four;tool_one"
    "${head}@@ -9 +11 @@\n-x\n+x\n@@ -21,0 +22 @@\n+x\n")
# A line that registers no test selects core, the second line of a
# registration the tests of its command, and a line beside a removed one
# its own tests.
cases_case(cases_new_set "area core" "${head}@@ -21,0 +26 @@\n+x\n")
cases_case(cases_new_part long "${head}@@ -21,0 +25 @@\n+x\n")
cases_case(cases_new_set_and_test "probe;area core"
    "${head}@@ -21,0 +22 @@\n+x\n@@ -21,0 +26 @@\n+x\n")
# The removal of a case alone, and a list whose loop registers no test.
cases_case(cases_removed "area core" "${head}@@ -3 +2,0 @@\n-x\n")
cases_case(cases_no_loop "area core" "${head}@@ -15 +17 @@\n-x\n+x\n")

# The tests that name a file of tests/, a file of its stem or a directory that
# holds it. The names stand in the commands and the properties of the test
# files of ctest, and no other line counts.
set(root "${WORK}/a tree")
file(WRITE "${WORK}/ctest-a.txt" "# ${root}/tests/x/lonely.anti\"
add_test(\"one\" \"tool\" \"-DSOURCE=${root}/tests/x/alpha.anti\" \"-P\" \"${root}/tests/run.cmake\")
set_tests_properties(\"one\" PROPERTIES  _BACKTRACE_TRIPLES \"${root}/tests/CMakeLists.txt;3;add_test;${root}/tests/lists.cmake;0;\")
add_test(\"two\" \"tool\" \"${root}/tests/x/alpha.out\" \"-DDIR=${root}/tests/y\" \"${root}/tests/run.cmake\")
add_test(\"last\" \"tool\" \"${root}/tests/x/alpha2.anti\" \"[${root}/tests/x/a,b.anti]\" \"${root}/build/tests/z/beta.anti\")
subdirs(\"more\")
")
file(WRITE "${WORK}/ctest-b.txt" "add_test(\"also\" \"tool\" \"${root}/tests/y/one.anti,${root}/tests/w/\")\n")
function(named_case name expected untied)
    list(JOIN ARGN "\n" text)
    file(WRITE "${WORK}/${name}.paths" "${text}\n")
    selection_case(${name} "${expected}" named
        "-DPATHS=${WORK}/${name}.paths" "-DSOURCE=${root}"
        "-DFILES=${WORK}/ctest-a.txt,${WORK}/ctest-b.txt"
        "-DUNTIED=${WORK}/${name}.untied")
    file(STRINGS "${WORK}/${name}.untied" lines)
    if(NOT "${lines}" STREQUAL "${untied}")
        string(APPEND failures
            "${name}: left `${lines}`, not `${untied}`\n")
    endif()
    set(failures "${failures}" PARENT_SCOPE)
endfunction()
named_case(named_file "tests/run.cmake one;tests/run.cmake two" "" tests/run.cmake)
named_case(named_stem "tests/x/alpha.err one;tests/x/alpha.err two" ""
    tests/x/alpha.err)
# A `;` ends a path of the properties, and a `,` or a `]` stands in one or
# after it.
named_case(named_property "tests/lists.cmake one" "" tests/lists.cmake)
named_case(named_comma "tests/x/a,b.anti last" "" tests/x/a,b.anti)
# No test names the file, so those of its directory count, or of the one
# above. A file that has a test of its own leaves its directory alone.
named_case(named_directory "tests/y/deep/new.anti two;tests/w/new.anti also" ""
    tests/y/deep/new.anti tests/w/new.anti)
named_case(named_both "tests/y/one.anti also;tests/y/new.anti two" ""
    tests/y/one.anti tests/y/new.anti)
named_case(named_nowhere "" "tests/x/lonely.anti;tests/z/beta.anti"
    tests/x/lonely.anti tests/z/beta.anti)

# The tests of the areas. A path with programs leaves out the refusals
# unless another path asks for its area without it, and a test with modes
# runs only when asked. The report names each area, its tests and its
# paths.
file(WRITE "${WORK}/list-a.txt" "run_dev flow modes\nrun_checks flow\nno flow refusal\nbasic text core\n")
file(WRITE "${WORK}/list-b.txt" "one unit\ntwo text\nother types\n")
file(WRITE "${WORK}/no-ties.txt" "")
function(tests_case name expected report words tied modes base)
    file(WRITE "${WORK}/${name}.words" "${words}")
    file(WRITE "${WORK}/${name}.tied" "${tied}")
    selection_case(${name} "${expected}" tests
        "-DLISTS=${WORK}/list-a.txt,${WORK}/list-b.txt"
        "-DWORDS=${WORK}/${name}.words" "-DTIED=${WORK}/${name}.tied"
        "-DMODES=${modes}" "-DBASE=${base}" "-DREPORT=${WORK}/${name}.report")
    file(STRINGS "${WORK}/${name}.report" lines)
    if(NOT "${lines}" STREQUAL "${report}")
        string(APPEND failures
            "${name}: reported `${lines}`, not `${report}`\n")
    endif()
    set(failures "${failures}" PARENT_SCOPE)
endfunction()
tests_case(tests_area "run_checks;no;one"
    "area flow, 2 tests, for a.c;area unit, 1 tests, for every change"
    "a.c flow\n" "" OFF unit)
tests_case(tests_programs "run_checks" "area flow, 1 tests, for a.c"
    "a.c programs flow\n" "" OFF "")
tests_case(tests_programs_beside "run_checks;no"
    "area flow, 2 tests, for a.c, b.c" "a.c programs flow\nb.c flow\n" ""
    OFF "")
tests_case(tests_modes "run_dev;run_checks;no" "area flow, 3 tests, for asked"
    "asked flow\n" "" ON "")
tests_case(tests_tied "basic;two;other"
    "area core, 1 tests, for a.c;t.txt names or registers 2 tests"
    "a.c core\n" "t.txt two\nt.txt other\nt.txt two\n" OFF "")
# A runner that more tests name than the bound selects an even share of
# them and those of core. Any other file selects every test that names it.
set(ties "")
set(messages "")
set(every "")
foreach(number RANGE 1 400)
    string(APPEND ties "tests/runners/r.cmake t${number}\n")
    string(APPEND messages "tests/doc/messages.cmake t${number}\n")
    list(APPEND every "t${number}")
endforeach()
string(APPEND ties "tests/runners/r.cmake basic\n")
set(share "")
foreach(number RANGE 1 400 3)
    list(APPEND share "t${number}")
endforeach()
tests_case(tests_many "${share};basic"
    "tests/runners/r.cmake names or registers 401 tests, of which 135 run"
    "" "${ties}" OFF "")
tests_case(tests_many_of_a_file "${every}"
    "tests/doc/messages.cmake names or registers 400 tests" "" "${messages}"
    OFF "")

if(NOT failures STREQUAL "")
    message(FATAL_ERROR "the selection of tests/test_areas.cmake:\n${failures}")
endif()
