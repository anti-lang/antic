# tests/test_areas.cmake run as a script gives `./c test changed` what a
# change selects: the words of the map for each changed path, the tests
# whose lines a change of tests/known-failures.txt adds or removes, and the
# tests of the loops whose lists of cases a change of tests/CMakeLists.txt
# changes, with the tests registered from the lines it adds outside a list,
# or every test. Run with cmake -P and these values:
#   AREAS  tests/test_areas.cmake
#   MAP    tests/test-areas.txt
#   WORK   a directory for the files
#
# The cases of the words read the map of the tree, so they hold answer 1
# of "Answers of 2026-11-28" in docs/decisions.md: a change of src/antic/,
# src/rt/ or src/std/ selects the unit tests and the guards alone.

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
set(paths src/antic/lexer.c src/rt/sync.c src/std/anti/lang.anti
    src/anti/build.c src/native/pcre2.cmake tests/known-failures.txt
    tests/CMakeLists.txt tests/errors/layout.anti tests/runners/run_expect.cmake
    tools/fuzz/run.cmake tools/get-clang.cmake tools/keys/release.pem
    docs/notes/llvm.md no/such/path)
list(JOIN paths "\n" text)
file(WRITE "${WORK}/paths.txt" "${text}\n")
selection_case(words
    "src/antic/lexer.c unit repo;src/rt/sync.c unit repo;src/std/anti/lang.anti unit repo;src/anti/build.c tool;src/native/pcre2.cmake runtime packaging;tests/known-failures.txt lines;tests/CMakeLists.txt cases;tests/errors/layout.anti named;tests/runners/run_expect.cmake all;tools/fuzz/run.cmake compiler;tools/get-clang.cmake all;tools/keys/release.pem packaging;docs/notes/llvm.md none;no/such/path all"
    words "-DMAP=${MAP}" "-DPATHS=${WORK}/paths.txt")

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
lines_case(lines_comment all "${head}@@ -3 +3 @@\n-# One line.\n+# One line each.\n")
lines_case(lines_empty all "${head}@@ -3,0 +4 @@\n+\n")
lines_case(lines_unknown all "${head}@@ -20,0 +21 @@\n+no_such_test T999 It fails.\n")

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
cases_case(cases_text all "${head}@@ -15,0 +19 @@\n+x\n")
# A line outside a list, the first line of a list and a line of the body
# of its loop select every test.
cases_case(cases_registration all "${head}@@ -13 +15 @@\n-x\n+x\n")
cases_case(cases_opener all "${head}@@ -2 +2 @@\n-x\n+x\n")
cases_case(cases_body all "${head}@@ -6 +7 @@\n-x\n+x\n")
# Lines added outside a list select the tests that ctest registers from
# them, through any frame of the file, by answer 1 of "Answers of
# 2026-11-28, second set": a new add_test, a new call of a helper whose
# add_test stands in another file, and a registration over two lines.
cases_case(cases_new_test probe "${head}@@ -21,0 +22 @@\n+x\n")
cases_case(cases_new_call helper_delta "${head}@@ -21,0 +23 @@\n+x\n")
cases_case(cases_new_lines long "${head}@@ -21,0 +24,2 @@\n+x\n+x\n")
cases_case(cases_new_three "helper_delta;long;probe"
    "${head}@@ -21,0 +22,4 @@\n+x\n+x\n+x\n+x\n")
cases_case(cases_new_and_case "probe;tool_four;tool_one"
    "${head}@@ -9 +11 @@\n-x\n+x\n@@ -21,0 +22 @@\n+x\n")
# An added line that registers no test, the second line of a registration
# without its first, and an added line beside a removed one outside a
# list select every test.
cases_case(cases_new_set all "${head}@@ -21,0 +26 @@\n+x\n")
cases_case(cases_new_part all "${head}@@ -21,0 +25 @@\n+x\n")
cases_case(cases_new_changed all "${head}@@ -13 +15,8 @@\n-x\n+x\n+x\n+x\n+x\n+x\n+x\n+x\n+x\n")
# The removal of a case alone, and a list whose loop registers no test.
cases_case(cases_removed all "${head}@@ -3 +2,0 @@\n-x\n")
cases_case(cases_no_loop all "${head}@@ -15 +17 @@\n-x\n+x\n")

if(NOT failures STREQUAL "")
    message(FATAL_ERROR "the selection of tests/test_areas.cmake:\n${failures}")
endif()
