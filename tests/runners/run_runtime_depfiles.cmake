# The dependency file of every compile of the runtime names the object that
# its rule makes and files that stand where it says. A relative path is looked
# up in the build directory, where no source stands, and the rule then runs in
# every build. A rule whose file names another object misses each change of a
# header. A line of COMPILES is <library>|<target>/<level>|<command>|<output>:
# the command of a compile, whose `-MF` names the file, and the output of its
# rule.
#
# A compile without `-MF` follows no header. The libm of musl alone has none,
# since src/native/libm.cmake names the files its sources read.
#
#   cmake -DCOMPILES=<file> -P tests/runners/run_runtime_depfiles.cmake

cmake_minimum_required(VERSION 3.21)

set(without anti_rt_libm anti_rt_libm_bitcode_full anti_rt_libm_faults)

file(STRINGS "${COMPILES}" lines)
set(wrong "")
set(read 0)
foreach(line IN LISTS lines)
    if(NOT line MATCHES "^([^|]+)\\|([^|]+)\\|(.+)\\|([^|]+)$")
        message(FATAL_ERROR "a line of no form: ${line}")
    endif()
    set(name "${CMAKE_MATCH_1}")
    set(place "${CMAKE_MATCH_2}")
    set(command "${CMAKE_MATCH_3}")
    set(output "${CMAKE_MATCH_4}")
    if(NOT command MATCHES " -MF (.+) -c ")
        if(NOT name IN_LIST without)
            string(APPEND wrong "${name} of ${place} makes ${output} with no "
                                "dependency file\n")
        endif()
        continue()
    endif()
    set(depfile "${CMAKE_MATCH_1}")
    if(NOT EXISTS "${depfile}")
        string(APPEND wrong "${depfile} of ${output} is missing\n")
        continue()
    endif()
    math(EXPR read "${read} + 1")
    file(READ "${depfile}" text)
    string(REPLACE "\\ " "<space>" text "${text}")
    string(REGEX REPLACE "\\\\\r?\n" " " text "${text}")
    string(REGEX REPLACE "[ \t\r\n]+" ";" words "${text}")
    list(REMOVE_ITEM words "")
    list(TRANSFORM words REPLACE "<space>" " ")
    list(POP_FRONT words object)
    if(NOT object STREQUAL "${output}:")
        string(APPEND wrong "${depfile} names the object ${object}\n")
    endif()
    foreach(file IN LISTS words)
        if(NOT IS_ABSOLUTE "${file}" OR NOT EXISTS "${file}")
            string(APPEND wrong "${depfile} names ${file}\n")
        endif()
    endforeach()
endforeach()
if(read EQUAL 0)
    message(FATAL_ERROR "${COMPILES} names no dependency file:\n${wrong}")
endif()
if(wrong)
    message(FATAL_ERROR "a dependency file leads its rule astray:\n${wrong}")
endif()
