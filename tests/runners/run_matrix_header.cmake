# The context "C header" of the matrix. Write the C header of a library
# module of tests/matrix with antic --lib static, compare it byte for byte
# with <name>_lib.h beside the source, and compile a C file that includes
# it under the warnings of the repository. Run with cmake -P and these
# values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime directory
#   LLVM_AR   the llvm-ar executable, which writes the archive
#   LIBRARY   the source tests/matrix/<name>_lib.anti
#   ROOT      the search root tests, which gives the module path
#             matrix.<name>_lib
#   CC        the C compiler of the build, with its options
#   TIMEOUT   the seconds antic may take
#   WORK      a directory for the archive, the header and the C file

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/warnings.cmake")

get_filename_component(name "${LIBRARY}" NAME_WE)
get_filename_component(dir "${LIBRARY}" DIRECTORY)
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
# antic prints the C link line of the library, which is no output a
# header test reads.
antic_build(TIMEOUT "${TIMEOUT}" OUTPUT link_line
            COMMAND --lib static --llvm-ar "${LLVM_AR}" --runtime "${RUNTIME}"
            -I "${ROOT}" -o "${WORK}/lib${name}.a" "${LIBRARY}")
file(READ "${WORK}/${name}.h" got)
file(READ "${dir}/${name}.h" wanted)
expect_same_text("${WORK}/${name}.h, against ${dir}/${name}.h," "${wanted}"
                 "${got}")
file(WRITE "${WORK}/${name}_include.c"
     "#include \"${name}.h\"\n\nint main(void)\n{\n    return 0;\n}\n")
tool_run("" ${CC} ${ANTIC_C_WARNINGS} -std=c11 -fsyntax-only -I "${WORK}"
         "${WORK}/${name}_include.c")
