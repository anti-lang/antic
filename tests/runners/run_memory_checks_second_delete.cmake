# --memory-checks finds an object that is read or deleted after its
# `delete`, where the runtime makes the read. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    the program, tests/traps/memory_checks_<case>.anti
#   WORK      a directory for the files
#   HOST      the host target
#
# A second `delete` reads the table of the object to find its teardown and
# then frees the block again. `type_name`, `to_text` and `serialize` read the
# table as well. The report names the use after free or the double free,
# whichever comes first, with the place of the first `delete`, and ends the
# program with status 1. windows-arm64 has no runtime of AddressSanitizer,
# so the test reports itself skipped there.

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
# The first frame below `freed by` is the free of the checks, and the walk
# reaches the `main` of the program, which every case deletes from.
if(NOT program_stderr MATCHES
   "freed by thread[^\n]*\n +#0 [^\n]* in free[^\n]*\n( +#[0-9]+ [^\n]*\n)* +#[0-9]+ [^\n]* in anti[.]rt[.]main")
    message(FATAL_ERROR "the report does not name the first delete in "
                        "`main`:\n${program_stderr}")
endif()
