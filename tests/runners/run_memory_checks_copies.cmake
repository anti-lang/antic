# --memory-checks finds a copy of a whole value out of freed memory or into
# it, in every form of a copy. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/memory_checks_copies.anti
#   WORK      a directory for the files, one for all cases
#   CASE      build, which makes the two programs, or the case to run
#   ACCESS    the access that the report names, READ or WRITE, or none for a
#             case without a mistake
#   SIZE      the bytes of that access
#   ERROR     heap-use-after-free or heap-buffer-overflow
#   OBJECT    the suffix of an object
#
# Each case runs in release mode, where the optimizer reads the copies
# together, and in dev mode, whose objects of the library carry the checks as
# well. The size is that of the whole value, so a check of its first word
# alone fails.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

if(CASE STREQUAL "build")
    file(REMOVE_RECURSE "${WORK}")
    file(MAKE_DIRECTORY "${WORK}")
    antic_build(--memory-checks --runtime "${RUNTIME}" -o "${WORK}/release"
                "${SOURCE}")
    set(objects "")
    foreach(module lang text os io)
        antic_build(--dev -g --memory-checks --runtime "${RUNTIME}"
                    -o "${WORK}/${module}"
                    "${RUNTIME}/std/anti/${module}.antl")
        list(APPEND objects "${WORK}/${module}${OBJECT}")
    endforeach()
    antic_build(--dev -g --memory-checks --runtime "${RUNTIME}"
                -o "${WORK}/dev" "${SOURCE}" ${objects})
    return()
endif()

foreach(mode release dev)
    if(ACCESS STREQUAL "none")
        program_expect("${mode} ${CASE}" COMMAND "${WORK}/${mode}" ${CASE}
                       STATUS 0 ANY_OUT ERR "")
        continue()
    endif()
    program_expect("${mode} ${CASE}" COMMAND "${WORK}/${mode}" ${CASE}
                   STATUS 1 ANY_OUT ANY_ERR)
    if(NOT program_stderr MATCHES "ERROR: AddressSanitizer: ${ERROR} [^\n]*\n${ACCESS} of size ${SIZE} ")
        message(FATAL_ERROR "the ${mode} program of ${CASE} reports no "
                            "${ACCESS} of ${SIZE} bytes, ${ERROR}:\n"
                            "${program_stderr}")
    endif()
endforeach()
