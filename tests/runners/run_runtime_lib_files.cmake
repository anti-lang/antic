# lib/ of the runtime archive of a build tree holds the files the build
# makes and nothing else.
#
#   cmake -DROOT=<repository> -DRUNTIME=<runtime dir> -DFILES=<list>
#         -DWORK=<dir> -P tests/runners/run_runtime_lib_files.cmake
#
# FILES names the file with one path below lib/ per line that the configure
# step writes, the files the build makes.
#
# The test puts files into a lib/ of its own and calls
# antic_lib_remove_stale of tools/runtime-lib.cmake, as the configure step
# does. A file the build makes stays, with its bytes. An object that no rule
# builds any more goes, with its dependency file, and so does a directory
# that holds no file the build makes. Last it compares lib/ of the runtime
# archive of this tree with FILES, both ways. [TOOL-14]

cmake_minimum_required(VERSION 3.21)

include("${ROOT}/tools/runtime-lib.cmake")

set(lib "${WORK}/lib")
file(REMOVE_RECURSE "${WORK}")
set(present macos-arm64/armv8.5/libanti_rt.a
    macos-arm64/armv8.5/bitcode/full/libanti_rt.a macos-arm64/libraylib.a)
# anti_rt_tables_stub.o left the build with the plugins and stayed in every
# tree that was built before.
set(stale macos-arm64/armv8.5/anti_rt_tables_stub.o
    macos-arm64/armv8.5/anti_rt_tables_stub.o.d
    macos-arm64/armv8.5/bitcode/thin/libanti_rt.a
    macos-arm64/libgone.a gone-arm64/armv8.5/libanti_rt.a)
foreach(file IN LISTS present stale)
    file(WRITE "${lib}/${file}" "${file}\n")
endforeach()
set(made "")
foreach(file IN LISTS present)
    list(APPEND made "${lib}/${file}")
endforeach()
antic_lib_remove_stale("${lib}" ${made} "${lib}/macos-arm64/libunbuilt.a")

foreach(file IN LISTS present)
    if(NOT EXISTS "${lib}/${file}")
        message(FATAL_ERROR "`${file}`, which the build makes, is gone")
    endif()
    file(READ "${lib}/${file}" text)
    if(NOT text STREQUAL "${file}\n")
        message(FATAL_ERROR "`${file}`, which the build makes, changed: ${text}")
    endif()
endforeach()
foreach(file IN LISTS stale)
    if(EXISTS "${lib}/${file}")
        message(FATAL_ERROR "`${file}`, which no rule builds, stays")
    endif()
endforeach()
foreach(directory gone-arm64 macos-arm64/armv8.5/bitcode/thin)
    if(EXISTS "${lib}/${directory}")
        message(FATAL_ERROR "`${directory}`, a directory of no file the build "
                            "makes, stays")
    endif()
endforeach()

# A tree that is configured for the first time has no lib/ yet.
antic_lib_remove_stale("${WORK}/none/lib" "${WORK}/none/lib/libone.a")
if(EXISTS "${WORK}/none")
    message(FATAL_ERROR "a missing directory was made")
endif()

# The runtime archive of this tree.
file(STRINGS "${FILES}" made)
if(made STREQUAL "")
    message(FATAL_ERROR "${FILES} names no file")
endif()
file(GLOB_RECURSE found RELATIVE "${RUNTIME}/lib" "${RUNTIME}/lib/*")
set(wrong "")
foreach(file IN LISTS found)
    if(NOT file IN_LIST made)
        string(APPEND wrong "lib/${file} is there, and no rule builds it\n")
    endif()
endforeach()
foreach(file IN LISTS made)
    if(NOT file IN_LIST found)
        string(APPEND wrong "lib/${file} is missing\n")
    endif()
endforeach()
if(NOT wrong STREQUAL "")
    message(FATAL_ERROR "${wrong}")
endif()
