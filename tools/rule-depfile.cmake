# Writes the dependency file of a compile that ran in ROOT with relative paths
# as the build tool needs it: with OBJECT, the output of the rule, as its
# object and with the full path of every file. CMake looks up a relative path
# in the build directory, finds no file and runs the rule in every build. A
# file that names another object than the output of the rule has no effect.
#
#   cmake -DDEPFILE=<file> -DOBJECT=<output> -DROOT=<directory>
#         -P tools/rule-depfile.cmake

cmake_minimum_required(VERSION 3.21)

file(READ "${DEPFILE}" text)
# The object ends at the first colon before a space, since a path of Windows
# holds a colon as well.
string(REGEX MATCH ":[ \t\\\\\r\n]" colon "${text}")
if(colon STREQUAL "")
    message(FATAL_ERROR "${DEPFILE} names no object")
endif()
string(FIND "${text}" "${colon}" at)
math(EXPR at "${at} + 1")
string(SUBSTRING "${text}" ${at} -1 files)
string(REPLACE " " "\\ " root "${ROOT}")
string(REPLACE " " "\\ " object "${OBJECT}")
# A space that clang escapes belongs to a path and starts none.
string(REPLACE "\\ " "<space>" files "${files}")
string(REGEX REPLACE "\\\\\r?\n" " " files "${files}")
string(REGEX REPLACE "[ \t\r\n]+" ";" files "${files}")
list(REMOVE_ITEM files "")
set(lines "${object}:")
foreach(file IN LISTS files)
    if(NOT IS_ABSOLUTE "${file}")
        set(file "${root}/${file}")
    endif()
    string(APPEND lines " \\\n  ${file}")
endforeach()
string(REPLACE "<space>" "\\ " lines "${lines}")
file(WRITE "${DEPFILE}" "${lines}\n")
