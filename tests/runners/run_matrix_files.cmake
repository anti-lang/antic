# Every file of tests/matrix registers a test. tests/CMakeLists.txt reads
# the directory and registers a program for <name>.anti with
# <name>.expected and a refusal for <name>.anti with <name>.err, so a
# source without either, or with both, would check nothing and the suite
# would pass without it. A source <name>_lib.anti with neither, beside a
# program <name>.anti, is the library module of that program, and
# <name>_lib.h beside it is the C header of the library. Run with cmake -P
# and this value:
#   MATRIX  the directory tests/matrix
#
# The test fails when
#   - a file is no <name>.anti, .expected, .err, .args or _lib.h, with a
#     name of small letters, digits and `_`
#   - a source has no .expected and no .err, or has both, and is no
#     library beside a program
#   - a <name>_lib.anti beside a <name>.anti has an .expected or an .err,
#     so it would be a library and a test of its own
#   - a <name>_lib.h stands beside no library
#   - an .expected, an .err or an .args has no source
#   - an .args stands beside a refusal, which takes no arguments

cmake_minimum_required(VERSION 3.21)

file(GLOB files RELATIVE "${MATRIX}" "${MATRIX}/*" "${MATRIX}/.*")
set(faults "")
set(programs 0)
set(refusals 0)
set(libraries 0)
foreach(file IN LISTS files)
    if(IS_DIRECTORY "${MATRIX}/${file}")
        if(NOT file MATCHES "^\\.\\.?$")
            string(APPEND faults "${file}: a directory\n")
        endif()
        continue()
    endif()
    if(file MATCHES "^([a-z0-9_]+)_lib\\.h$")
        set(program "${CMAKE_MATCH_1}")
        if(NOT EXISTS "${MATRIX}/${program}_lib.anti"
           OR EXISTS "${MATRIX}/${program}_lib.expected"
           OR EXISTS "${MATRIX}/${program}_lib.err"
           OR NOT EXISTS "${MATRIX}/${program}.expected")
            string(APPEND faults "${file}: stands beside no library "
                                 "${program}_lib.anti of a program\n")
        endif()
        continue()
    endif()
    if(NOT file MATCHES "^([a-z0-9_]+)\\.(anti|expected|err|args)$")
        string(APPEND faults "${file}: no <name>.anti, .expected, .err, "
                             ".args or _lib.h with a name of small letters, "
                             "digits and `_`\n")
        continue()
    endif()
    set(name "${CMAKE_MATCH_1}")
    set(kind "${CMAKE_MATCH_2}")
    set(expected OFF)
    set(refused OFF)
    if(EXISTS "${MATRIX}/${name}.expected")
        set(expected ON)
    endif()
    if(EXISTS "${MATRIX}/${name}.err")
        set(refused ON)
    endif()
    # The variable of the match is read after the if() that sets it, since
    # ${} in the same condition is expanded before it.
    set(program "")
    if(name MATCHES "^(.+)_lib$")
        set(program "${CMAKE_MATCH_1}")
    endif()
    if(kind STREQUAL "anti")
        if(NOT program STREQUAL "" AND EXISTS "${MATRIX}/${program}.anti" AND
           (expected OR refused))
            string(APPEND faults "${file}: is the library of ${program}.anti "
                                 "and has an .expected or an .err\n")
        elseif(expected AND refused)
            string(APPEND faults "${file}: has an .expected and an .err\n")
        elseif(expected)
            math(EXPR programs "${programs} + 1")
        elseif(refused)
            math(EXPR refusals "${refusals} + 1")
        else()
            if(NOT program STREQUAL "" AND EXISTS "${MATRIX}/${program}.expected")
                math(EXPR libraries "${libraries} + 1")
            else()
                string(APPEND faults "${file}: has no .expected and no .err\n")
            endif()
        endif()
    elseif(NOT EXISTS "${MATRIX}/${name}.anti")
        string(APPEND faults "${file}: has no ${name}.anti\n")
    elseif(kind STREQUAL "args" AND NOT expected)
        string(APPEND faults "${file}: stands beside no program\n")
    endif()
endforeach()
if(NOT faults STREQUAL "")
    message(FATAL_ERROR "files of tests/matrix that register no test:\n${faults}")
endif()
message(STATUS "${programs} programs, ${refusals} refusals and "
               "${libraries} libraries")
