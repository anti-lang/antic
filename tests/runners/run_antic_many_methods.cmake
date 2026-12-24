# Refuse a generic class of 1000 functions whose copies grow, within a time that a
# copy of every function at each step of the chain does not meet [G-8]. antic
# took 40 MB for each function, by the names of the copies. Run with cmake -P
# and these values:
#   ANTIC    the antic executable
#   RUNTIME  the runtime directory
#   WORK     a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

set(body "")
foreach(n RANGE 1 1000)
    string(APPEND body
        "\n\tpub fn a${n}(self, x: int) -> int\n\t{\n\t\treturn x;\n\t}\n")
endforeach()
file(WRITE "${WORK}/many.anti"
    "class Grow<T>\n{\n\tn: int = 0,\n\n"
    "\tpub fn next(self) -> ?*Grow<(T, T)>\n\t{\n\t\treturn none;\n\t}\n${body}}\n\n"
    "fn main() -> int\n{\n\tlet g = Grow<int> { };\n\treturn g.n;\n}\n")

antic_run(status out text IN "${WORK}" TIMEOUT 5
          COMMAND --front-end --runtime "${RUNTIME}" many.anti)
set(wanted "many.anti:1:12: error: a copy of `Grow` has a name longer than 65536 \
bytes, since its copies name ever deeper copies of it\n")
if(NOT status EQUAL 1 OR NOT text STREQUAL wanted)
    message(FATAL_ERROR "antic exits with ${status} and prints:\n${text}")
endif()
