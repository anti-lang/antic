# M7 of the first audit: the IR of a library file that antic --dev compiles
# passes ir_verify. The copy of scale.antl returns i32 from a function that
# returns i64, which the reader accepts and the verifier refuses. A
# program that imports the copy is refused as well. Run with cmake -P and
# these values:
#   ANTIC     the antic executable
#   POKE      the poke_byte executable
#   LIBS      the directory of the library files
#   WORK      a scratch directory

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(scale "${LIBS}/com/example/scale.antl")
file(READ "${scale}" hex HEX)
# ret i64 on line 4, with no result.
string(FIND "${hex}" "3f0404000000ffffffff" at)
if(at LESS 0)
    message(FATAL_ERROR "no ret i64 in ${scale}")
endif()
math(EXPR type_byte "${at} / 2 + 1")
execute_process(
    COMMAND "${POKE}" "${scale}" "${WORK}/scale.antl" "${type_byte}" 3
    RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "poke_byte failed with ${status}")
endif()
antic_run(status out err COMMAND --dev -I "${LIBS}" -o
          "${WORK}/scale_antl" "${WORK}/scale.antl")
if(status EQUAL 0)
    message(FATAL_ERROR "antic --dev compiled a library file that fails "
                        "verification\n${out}${err}")
endif()
# The message names the module of the file, T1685. [TOOL-12]
string(FIND "${err}" "antic: the library file of module `com.example.scale` is damaged, since its IR fails verification\n" found)
if(found LESS 0)
    message(FATAL_ERROR "antic --dev names no damaged library file\n${err}")
endif()
string(FIND "${err}" "ret i32 in a function that returns i64" found)
if(found LESS 0)
    message(FATAL_ERROR "antic --dev failed with ${status} without the "
                        "verifier's message\n${out}${err}")
endif()
# A program that imports the file is refused with the module of the damaged
# function, as a file that the reader refuses.
file(WRITE "${WORK}/app.anti" "import com.example.scale;\nfn main() -> int\n{\n\treturn 0;\n}\n")
antic_run(status out err COMMAND -S -I "${LIBS}" -o "${WORK}/app.s"
          "${WORK}/app.anti" "${WORK}/scale.antl")
if(NOT status EQUAL 1)
    message(FATAL_ERROR "antic took a library file that fails verification\n${out}${err}")
endif()
string(FIND "${err}" "antic: the library file of module `com.example.scale` is damaged, since its IR fails verification\n" found)
if(found LESS 0)
    message(FATAL_ERROR "the message names no damaged library file\n${err}")
endif()
