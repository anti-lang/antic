# The package alone builds and runs a program with --memory-checks. A
# program that frees what it allocates ends with status 0. One that asks a
# deleted object for its type ends with status 1 and the report of the read
# that the runtime made, which only the checked object of the runtime
# gives, anti_rt_object_checks beside the library. [B-7] [TOOL-14]
#
#   cmake -DROOT=<repository> -DHOST=<host> -DPACKAGE=<dir of package_pack>
#         -DWORK=<dir> -P tests/runners/run_package_memory_checks.cmake

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../package_tree.cmake")

set(antic "${package_bin}/antic${suffix}")
file(WRITE "${WORK}/clean.anti"
     "import anti.io;\n\nclass Node\n{\n    pub n: int = 0,\n}\n\n"
     "fn main() -> int\n{\n    let p = alloc Node { n: 7 };\n"
     "    io.println(p.type_name());\n    delete(p);\n    return 0;\n}\n")
run_alone("antic --memory-checks of a program without a fault" "${WORK}"
          "${antic}" --memory-checks -o "${WORK}/clean${suffix}" clean.anti)
run_alone("the program without a fault" "${WORK}" "${WORK}/clean${suffix}")
if(NOT alone_out MATCHES "Node\n$")
    message(FATAL_ERROR "the program without a fault prints '${alone_out}'")
endif()

run_alone("antic --memory-checks of a read after delete" "${WORK}"
          "${antic}" --memory-checks -o "${WORK}/freed${suffix}"
          "${ROOT}/tests/traps/memory_checks_freed_type_name.anti")
program_expect("the read after delete" COMMAND "${WORK}/freed${suffix}"
               STATUS 1 ANY_ERR)
if(NOT program_stderr MATCHES
   "ERROR: AddressSanitizer: heap-use-after-free.*\nREAD of size [0-9]+ [^\n]*\n +#0 [^\n]* in anti_lang_Object_type_name[^A-Za-z0-9_]")
    message(FATAL_ERROR "the report names no read of the runtime:\n"
                        "${program_stderr}")
endif()

file(REMOVE_RECURSE "${WORK}")
