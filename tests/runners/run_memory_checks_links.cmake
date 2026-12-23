# A program of --memory-checks links with JSON, with a pattern and with
# neither, for each target that has the runtime of AddressSanitizer. The
# writer of JSON reads a symbol that antic writes for a program of JSON
# alone, so its checked object must stay out of every other program. The
# checked file of the patterns calls PCRE2, which a program with a pattern
# alone links. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   PLAIN     a program that names no JSON
#   JSON      a program that writes JSON
#   PATTERN   a program with a pattern
#   WORK      a directory for the files
#   TARGET    the target
#
# The tests memory_checks_freed_<case> run the programs on the host.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
foreach(source IN ITEMS "${PLAIN}" "${JSON}" "${PATTERN}")
    get_filename_component(name "${source}" NAME_WE)
    antic_build(--target "${TARGET}" --memory-checks --runtime "${RUNTIME}"
                -o "${WORK}/${name}.exe" "${source}")
    if(NOT EXISTS "${WORK}/${name}.exe")
        message(FATAL_ERROR "antic wrote no program of ${name}")
    endif()
endforeach()
