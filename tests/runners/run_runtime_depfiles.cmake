# The dependency file of every compile of the runtime names the object that
# its rule makes and files that stand where it says. A relative path is looked
# up in the build directory, where no source stands, and the rule then runs in
# every build. A rule whose file names another object misses each change of a
# header. COMPILES holds the command of every compile, one per line, whose
# `-MF` names the file.
#
#   cmake -DCOMPILES=<file> -P tests/runners/run_runtime_depfiles.cmake

cmake_minimum_required(VERSION 3.21)

file(STRINGS "${COMPILES}" lines REGEX " -MF ")
if(lines STREQUAL "")
    message(FATAL_ERROR "${COMPILES} holds no compile with a dependency file")
endif()
set(wrong "")
foreach(line IN LISTS lines)
    string(REGEX MATCH " -MF (.+) -c (.+) -o (.+)$" found "${line}")
    set(depfile "${CMAKE_MATCH_1}")
    # The object of the step that rewrites the bitcode for the msvc triple.
    string(REGEX REPLACE "\\.gnu\\.o$" ".o" output "${CMAKE_MATCH_3}")
    if(NOT found OR NOT EXISTS "${depfile}")
        message(FATAL_ERROR "no dependency file `${depfile}` of:\n${line}")
    endif()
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
if(wrong)
    message(FATAL_ERROR "a dependency file leads its rule astray:\n${wrong}")
endif()
