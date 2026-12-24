# The names of C that the runtime and the native libraries call, in lib/ of the
# runtime archive. tools/c-names.cmake writes the file from those libraries.
#
#   cmake -DROOT=<repository> -DRUNTIME=<runtime dir> -DREADOBJ=<llvm-readobj>
#         -DWORK=<dir> -P tests/runners/run_c_names.cmake
#
# The test writes the file again from the libraries in the other order and
# compares the bytes. The file holds a section for the runtime and one for each
# native library that antic links. The names of a section are sorted, stand once
# each and are words of C. That of the runtime holds names of each system and
# those that the back end calls. None holds `main` or a name of the runtime
# itself. [P-11]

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
set(sections "")
foreach(line IN LISTS lines)
    if(line MATCHES "^\\[([a-z0-9]+)\\]$")
        set(section "${CMAKE_MATCH_1}")
        list(APPEND sections "${section}")
        set(names_${section} "")
    elseif(NOT line MATCHES "^[A-Za-z_][A-Za-z0-9_]*$" OR
           line MATCHES "^anti" OR line STREQUAL "main")
        message(FATAL_ERROR "`${line}` is no name of the list")
    elseif(sections STREQUAL "")
        message(FATAL_ERROR "`${line}` stands in no section")
    else()
        list(APPEND names_${section} "${line}")
    endif()
endforeach()
if(NOT sections STREQUAL "runtime;miniaudio;pcre2;raylib")
    message(FATAL_ERROR "the sections are `${sections}`")
endif()
foreach(section IN LISTS sections)
    set(sorted ${names_${section}})
    list(REMOVE_DUPLICATES sorted)
    list(SORT sorted)
    if(NOT sorted STREQUAL names_${section})
        message(FATAL_ERROR
                "the names of [${section}] are not sorted or stand twice")
    endif()
endforeach()
# strlen of every system, Sleep of Windows, getrandom of Linux, _NSGetEnviron
# of macOS, and two of the back end. Then the names of the libraries that a
# program could take for its own, on every system or on Linux alone.
foreach(wanted runtime:strlen runtime:fclose runtime:Sleep runtime:getrandom
        runtime:_NSGetEnviron runtime:bzero runtime:memset_pattern16
        raylib:read raylib:write raylib:open raylib:time raylib:log raylib:exp
        raylib:sin raylib:dlopen miniaudio:dlopen miniaudio:eventfd
        miniaudio:pthread_create pcre2:toupper pcre2:pcre2_compile_8)
    string(REPLACE ":" ";" wanted "${wanted}")
    list(GET wanted 0 section)
    list(GET wanted 1 name)
    if(NOT name IN_LIST names_${section})
        message(FATAL_ERROR "[${section}] lacks `${name}`")
    endif()
endforeach()
# A program without the library keeps these names.
foreach(free read write open time log exp sin toupper dlopen)
    if(free IN_LIST names_runtime)
        message(FATAL_ERROR "[runtime] holds `${free}`")
    endif()
endforeach()
