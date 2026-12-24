# The names of C that the runtime calls, in lib/ of the runtime archive.
# tools/c-names.cmake writes the file from the libraries of the runtime.
#
#   cmake -DROOT=<repository> -DRUNTIME=<runtime dir> -DREADOBJ=<llvm-readobj>
#         -DWORK=<dir> -P tests/runners/run_c_names.cmake
#
# The test writes the file again from the libraries in the other order and
# compares the bytes. The file holds one section, whose names are sorted, stand
# once each and are words of C. It holds names of each system, those that the
# back end calls, no `main` and no name of the runtime itself. [P-11]

cmake_minimum_required(VERSION 3.21)

include("${ROOT}/tools/c-names.cmake")

antic_c_names_file(name)
set(file "${RUNTIME}/lib/${name}")
if(NOT EXISTS "${file}")
    message(FATAL_ERROR "the runtime archive holds no lib/${name}")
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

file(GLOB_RECURSE files "${RUNTIME}/lib/*")
antic_c_names_libraries(libraries ${files})
list(LENGTH libraries count)
if(count LESS 16)
    message(FATAL_ERROR "only ${count} libraries of the runtime")
endif()
list(REVERSE libraries)
list(JOIN libraries "\n" list)
file(WRITE "${WORK}/list.txt" "${list}\n")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DREADOBJ=${READOBJ}"
        "-DLIST=${WORK}/list.txt" "-DOUT=${WORK}/again.txt"
        -P "${ROOT}/tools/c-names.cmake"
    RESULT_VARIABLE status ERROR_VARIABLE err ENCODING NONE)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "tools/c-names.cmake failed:\n${err}")
endif()
file(READ "${file}" first)
file(READ "${WORK}/again.txt" again)
if(NOT first STREQUAL again)
    message(FATAL_ERROR "${file} and ${WORK}/again.txt differ")
endif()

file(STRINGS "${file}" lines)
list(FILTER lines EXCLUDE REGEX "^#")
list(POP_FRONT lines section)
if(NOT section STREQUAL "[runtime]")
    message(FATAL_ERROR "the first section is `${section}`")
endif()
set(sorted ${lines})
list(REMOVE_DUPLICATES sorted)
list(SORT sorted)
if(NOT sorted STREQUAL lines)
    message(FATAL_ERROR "the names are not sorted or stand twice")
endif()
foreach(line IN LISTS lines)
    if(NOT line MATCHES "^[A-Za-z_][A-Za-z0-9_]*$" OR line MATCHES "^anti" OR
       line STREQUAL "main")
        message(FATAL_ERROR "`${line}` is no name of the list")
    endif()
endforeach()
# strlen of every system, Sleep of Windows, getrandom of Linux, _NSGetEnviron
# of macOS, and two of the back end.
foreach(wanted strlen fclose Sleep getrandom _NSGetEnviron bzero
        memset_pattern16)
    if(NOT wanted IN_LIST lines)
        message(FATAL_ERROR "the list lacks `${wanted}`")
    endif()
endforeach()
