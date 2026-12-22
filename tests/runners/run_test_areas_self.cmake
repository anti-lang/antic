# tests/runners/run_test_areas.cmake refuses a test without an area, an
# area outside the map or without a test, a source file without a line, a
# rule that matches no test and a wrong line of the map, and accepts the
# rest. Run with cmake -P and these values:
#   RUNNER  tests/runners/run_test_areas.cmake
#   WORK    a directory for the files
#
# Each case writes a list in the form of `ctest --show-only=json-v1` and
# a map, runs the check on both and states whether it must accept them. A
# case that must be refused names a text of the message, so a refusal for
# another reason fails the case.

cmake_minimum_required(VERSION 3.21)

file(REMOVE_RECURSE "${WORK}")
set(root "${WORK}/root")
file(MAKE_DIRECTORY "${root}/src/antic" "${root}/docs" "${root}/tools"
     "${root}/tests")
file(WRITE "${root}/src/antic/a.c" "")
file(WRITE "${root}/src/antic/a.h" "")
file(WRITE "${root}/src/antic/b.c" "")
file(WRITE "${root}/tools/a-pin" "1\n")
file(WRITE "${root}/README.md" "text\n")

# The text of one test of the list: its name and its labels.
function(test_entry out name)
    set(labels "")
    if(NOT "${ARGN}" STREQUAL "")
        list(TRANSFORM ARGN PREPEND "            \"" OUTPUT_VARIABLE values)
        list(TRANSFORM values APPEND "\"")
        list(JOIN values ",\n" values)
        set(labels "        {\n          \"name\" : \"LABELS\",\n          \"value\" : \n          [\n${values}\n          ]\n        },\n")
    endif()
    set(${out} "    {\n      \"backtrace\" : 1,\n      \"command\" : \n      [\n        \"-P\",\n        \"/run.cmake\"\n      ],\n      \"name\" : \"${name}\",\n      \"properties\" : \n      [\n${labels}        {\n          \"name\" : \"WORKING_DIRECTORY\",\n          \"value\" : \"/tmp\"\n        }\n      ]\n    }" PARENT_SCOPE)
endfunction()

set(rules "test program_ flow\nalso program_a$ core\n")
set(good_map "areas: core flow\nareas: unit\n# a comment\n\ndocs/ none\nREADME.md none\ntools/*-pin core\nsrc/antic/a.* flow core\nsrc/antic/b.c programs flow\n${rules}")

set(failures "")
# areas_case(<name> accept|<text of the refusal> <map> <entry>...)
function(areas_case name verdict map)
    list(JOIN ARGN ",\n" entries)
    set(list "${WORK}/${name}.json")
    file(WRITE "${list}" "{\n  \"kind\" : \"ctestInfo\",\n  \"tests\" : \n  [\n${entries}\n  ],\n  \"version\" : \n  {\n    \"major\" : 1,\n    \"minor\" : 0\n  }\n}\n")
    file(WRITE "${WORK}/${name}.txt" "${map}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DJSON=${list}"
                            "-DMAP=${WORK}/${name}.txt" "-DROOT=${root}"
                            "-DSOURCES=src/antic" -P "${RUNNER}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    if(verdict STREQUAL "accept")
        if(NOT status EQUAL 0)
            set(failures "${failures}${name}: refused\n${out}${err}\n"
                PARENT_SCOPE)
        endif()
        return()
    endif()
    if(status EQUAL 0)
        set(failures "${failures}${name}: accepted\n" PARENT_SCOPE)
        return()
    endif()
    # CMake wraps a long message, so the text is read with its spaces and
    # its line ends made one space.
    string(REGEX REPLACE "[ \t\r\n]+" " " flat "${out}${err}")
    string(FIND "${flat}" "${verdict}" at)
    if(at EQUAL -1)
        set(failures
            "${failures}${name}: refused without `${verdict}`\n${out}${err}\n"
            PARENT_SCOPE)
    endif()
endfunction()

test_entry(unit a_unit unit)
test_entry(program program_a flow core)
test_entry(mode program_b flow modes)
test_entry(bare a_bare)
test_entry(marked a_mark refusal)
test_entry(outside an_outside unit docs)

areas_case(good accept "${good_map}" "${unit}" "${program}" "${mode}")
areas_case(bare "a_bare carries no area" "${good_map}" "${unit}"
           "${program}" "${bare}")
areas_case(marked "a_mark carries no area" "${good_map}" "${unit}"
           "${program}" "${marked}")
areas_case(outside "an_outside carries docs, which is no area" "${good_map}"
           "${program}" "${outside}")
areas_case(empty_area "no test carries the area unit" "${good_map}"
           "${program}")
areas_case(no_test "lists no test" "${good_map}")
areas_case(no_areas "holds no line that starts with areas:"
           "docs/ none\n" "${unit}")
areas_case(dead_rule "test other_ flow: matches no test"
           "${good_map}test other_ flow\n" "${unit}" "${program}")
areas_case(rule_area "test a_ docs: docs is no area of the map"
           "${good_map}test a_ docs\n" "${unit}" "${program}")
areas_case(rule_bare "test a_: names no area"
           "${good_map}test a_\n" "${unit}" "${program}")
# A directory names no source file, so b.c has no line here.
string(REPLACE "src/antic/b.c programs flow" "src/antic/ flow" broad
       "${good_map}")
areas_case(no_line "src/antic/b.c has no line that names its areas"
           "${broad}" "${unit}" "${program}")
areas_case(no_directory "src/anti/: no such directory"
           "${good_map}src/anti/ flow\n" "${unit}")
areas_case(no_file "INSTALL.md: no such file"
           "${good_map}INSTALL.md none\n" "${unit}")
areas_case(directory_as_file "docs: no such file"
           "${good_map}docs none\n" "${unit}")
areas_case(no_match "tools/*.sh: names no file"
           "${good_map}tools/*.sh core\n" "${unit}")
areas_case(unknown_word "README.md: all is no area of the map"
           "${good_map}README.md all\n" "${unit}")
areas_case(word_beside "docs/: none stands alone on its line"
           "${good_map}docs/ none unit\n" "${unit}")
areas_case(programs_alone "docs/: programs stands beside an area"
           "${good_map}docs/ programs\n" "${unit}")
areas_case(no_words "line 12 of the map is no path and words"
           "${good_map}README.md\n" "${unit}")

# A script that reads the map spells its path from the root.
file(WRITE "${root}/tests/areas.txt" "${good_map}")
file(WRITE "${root}/tools/reader.sh" "map=tests/areas.txt\n")
file(WRITE "${root}/tools/other.sh" "map=areas.txt\n")
foreach(script reader other)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DJSON=${WORK}/good.json"
                            "-DMAP=${root}/tests/areas.txt" "-DROOT=${root}"
                            "-DSCRIPTS=tools/${script}.sh"
                            -P "${RUNNER}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    string(REGEX REPLACE "[ \t\r\n]+" " " flat "${out}${err}")
    string(FIND "${flat}" "tools/other.sh does not spell tests/areas.txt" at)
    if(script STREQUAL "reader" AND NOT status EQUAL 0)
        string(APPEND failures "script_spells: refused\n${out}${err}\n")
    elseif(script STREQUAL "other" AND (status EQUAL 0 OR at EQUAL -1))
        string(APPEND failures "script_misspells: not refused for it\n${out}${err}\n")
    endif()
endforeach()

if(NOT failures STREQUAL "")
    message(FATAL_ERROR "run_test_areas.cmake:\n${failures}")
endif()
