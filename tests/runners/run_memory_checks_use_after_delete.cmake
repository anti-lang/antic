# --memory-checks finds an object that is read or deleted after its
# `delete`, where the runtime makes the read. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    the program, tests/traps/memory_checks_<case>.anti
#   WORK      a directory for the files
#   HOST      the host target
#   READER    the function of the runtime that makes the read
#   FRAME     the frames of the read that READER may stand in, a pattern of
#             their number: 0 where it reads itself, and [0-9]+ where a
#             static function that it calls reads
#
# A second `delete` reads the table of the object to find its teardown.
# `type_name` and `to_text` read the table as well, and `json.write` reads the
# table of an object and the elements of a slice. The report names a use after
# free with that read and the place of the first `delete`, and ends the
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
# The two stacks of a report. Each holds one frame per line, and `main` of
# the program, which every case reads and deletes from, ends both.
set(frames "( +#[0-9]+ [^\n]*\n)*")
set(main " +#[0-9]+ [^\n]* in anti[.]rt[.]main[^A-Za-z0-9_]")
if(NOT program_stderr MATCHES "ERROR: AddressSanitizer: heap-use-after-free")
    message(FATAL_ERROR "the report names no use after free:\n${program_stderr}")
endif()
if(NOT program_stderr MATCHES
   "\nREAD of size [0-9]+ [^\n]*\n${frames} +#${FRAME} [^\n]* in ${READER}[^A-Za-z0-9_][^\n]*\n${frames}${main}")
    message(FATAL_ERROR "the report names no read of ${READER} below `main`:\n"
                        "${program_stderr}")
endif()
# The first frame below `freed by` is the free of the checks.
if(NOT program_stderr MATCHES
   "freed by thread[^\n]*\n +#0 [^\n]* in free[^\n]*\n${frames}${main}")
    message(FATAL_ERROR "the report does not name the first delete in "
                        "`main`:\n${program_stderr}")
endif()
