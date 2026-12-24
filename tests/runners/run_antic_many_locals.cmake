# Check a function of 1000 locals, each with a call that gets a way to it and a
# block that ends, within a time that a walk over all locals for each pair of
# them does not meet [M-11]. antic took 9.8 GB for 500 such locals, and eight
# times that for twice as many. Run with cmake -P and these values:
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
        "\tlet b${n} = Last { };\n\tb${n}.set(h);\n"
        "\t{\n\t\tlet k = &b${n};\n\t}\n")
endforeach()
file(WRITE "${WORK}/many.anti"
    "struct Holder\n{\n\tp: *int,\n}\n\n"
    "class Last\n{\n\tpub seen: ?*int = none,\n\n"
    "\tpub fn set(self, h: *Holder)\n\t{\n\t\tself.seen = h.p;\n\t}\n}\n\n"
    "fn all(h: *Holder)\n{\n${body}}\n\n"
    "fn main() -> int\n{\n\treturn 0;\n}\n")

antic_build(TIMEOUT 15
            COMMAND --front-end --runtime "${RUNTIME}" "${WORK}/many.anti")
