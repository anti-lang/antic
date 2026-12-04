# --memory-checks finds a second `delete` of an object, by `delete` or by
# the teardown of a second `own` field. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/traps/memory_checks_second_delete.anti or
#             tests/traps/memory_checks_two_owners.anti
#   WORK      a directory for the files
#   HOST      the host target
#
# The second `delete` reads the table of the object to find its teardown and
# then frees the block again. The report names the use after free or the
# double free, whichever comes first, and ends the program with status 1.
# windows-arm64 has no runtime of AddressSanitizer, so the test reports
# itself skipped there.

cmake_minimum_required(VERSION 3.21)

if(HOST STREQUAL "windows-arm64")
    message("SKIP: windows-arm64 has no runtime of AddressSanitizer")
    return()
endif()
file(MAKE_DIRECTORY "${WORK}")

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

get_filename_component(name "${SOURCE}" NAME_WE)
set(program "${WORK}/${name}")
antic_build(--memory-checks --runtime "${RUNTIME}" -o "${program}" "${SOURCE}")

program_expect("memory checks ${name}" COMMAND "${program}" STATUS 1
               ANY_ERR)
set(pattern "AddressSanitizer: (heap-use-after-free|attempting double-free)")
if(NOT program_stderr MATCHES "ERROR: ${pattern}")
    message(FATAL_ERROR "the report names neither a use after free nor a "
                        "double free:\n${program_stderr}")
endif()
