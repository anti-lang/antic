# A library whose checks follow the build that links it, a part of `B-1`
# and `B-3` of docs/v2-spec.md. tests/runners/run_check.cmake runs each check.
# Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   OBJECT    the suffix of an object file, .o or .obj
#   WORK      a directory for the files

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(MAKE_DIRECTORY "${WORK}")

# The back end drops the dev-mode checks, as the entry on them in
# docs/decisions.md says, so the build that compiles the program decides.
# A library file carries every check, and the same library gives a
# release program without them and a dev program that stops on one.
file(MAKE_DIRECTORY "${WORK}/root/com/example" "${WORK}/lib/com/example")
file(WRITE "${WORK}/root/com/example/nth.anti"
     "pub fn nth(a: []int, i: int) -> int\n{\n\treturn a[i];\n}\n")
antic_build(-c -I "${WORK}/root" -o "${WORK}/lib/com/example/nth.antl"
            "${WORK}/root/com/example/nth.anti")
file(WRITE "${WORK}/consumer.anti"
     "import com.example.nth;\n\nfn main() -> int\n{\n\tlet a = [1, 2];\n\treturn nth.nth(a[0..2], 5);\n}\n")
# The release program reads past the slice, so it is not run: what it
# returns is whatever lies there.
antic_program("${WORK}/quiet" "${WORK}/consumer.anti" -I "${WORK}/lib")
file(STRINGS "${WORK}/quiet" text)
if(text MATCHES "index out of bounds")
    message(FATAL_ERROR "a library check reached a release program")
endif()
antic_build(--dev --runtime "${RUNTIME}" -o "${WORK}/nth"
            "${WORK}/lib/com/example/nth.antl")
antic_program("${WORK}/trap" "${WORK}/consumer.anti" --dev -I "${WORK}/lib"
              "${WORK}/nth${OBJECT}")
program_expect("trap" COMMAND "${WORK}/trap" ABORTS
               ERR_MATCH "trap: index out of bounds: index 5, length 2 at com/example/nth\\.anti:3:11\n")
