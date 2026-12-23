# No file the build wrote into the package holds the path of the checkout
# that built it. The test reads every file of the package but those of
# bin/: the LLVM tools come from their own release, and the antic and the
# anti that package_pack takes on this host are a Debug build, whose debug
# map the test no_paths leaves out. [TOOL-14]
#
#   cmake -DROOT=<repository> -DHOST=<host> -DPACKAGE=<dir of package_pack>
#         -DWORK=<dir> -P tests/runners/run_package_paths.cmake

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../package_tree.cmake")

get_filename_component(root "${ROOT}" ABSOLUTE)
string(REGEX REPLACE "([][+.*()^$?|\\])" "\\\\\\1" pattern "${root}")
file(GLOB_RECURSE files RELATIVE "${package_dir}" "${package_dir}/*")
list(FILTER files EXCLUDE REGEX "^bin/")
if(files STREQUAL "")
    message(FATAL_ERROR "${package_dir} holds no file")
endif()
set(found "")
foreach(file IN LISTS files)
    file(STRINGS "${package_dir}/${file}" line LIMIT_COUNT 1
         REGEX "${pattern}")
    if(NOT line STREQUAL "")
        string(APPEND found "${file} holds ${root}\n")
    endif()
endforeach()
if(NOT found STREQUAL "")
    message(FATAL_ERROR "${found}")
endif()

file(REMOVE_RECURSE "${WORK}")
