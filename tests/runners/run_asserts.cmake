# `assert` in a release build and in a dev build, a part of `B-2` of
# docs/v2-spec.md. [B-1] [S-23] [B-3] Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    a program whose assertion fails
#   OBJECT    the suffix of an object file, .o or .obj
#   WORK      a directory for the files
#
# A release build runs the program to its end and carries no text of the
# assertion. A dev build prints the text and aborts.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(MAKE_DIRECTORY "${WORK}")

# Release is the default, so the assertion is gone.
antic_program("${WORK}/release" "${SOURCE}")
program_expect("release" COMMAND "${WORK}/release" STATUS 7)
file(STRINGS "${WORK}/release" text)
if(text MATCHES "assertion failed")
    message(FATAL_ERROR "the release build carries the text of an assertion")
endif()

# Dev mode keeps it, and the failure names file, line and the source of
# the condition.
antic_program("${WORK}/dev" "${SOURCE}" --dev)
program_expect("dev" COMMAND "${WORK}/dev" ABORTS
               ERR_MATCH "^trap: assertion failed: n > 0 at asserts\\.anti:[0-9]+:[0-9]+\n")

# A text of its own takes the place of the condition.
file(WRITE "${WORK}/text.anti"
     "fn main() -> int\n{\n\tlet n = 0;\n\tassert(n > 0, \"n is positive\");\n\treturn 0;\n}\n")
antic_program("${WORK}/text" "${WORK}/text.anti" --dev)
program_expect("text" COMMAND "${WORK}/text" ABORTS
               ERR_MATCH "^trap: assertion failed: n is positive at text\\.anti:4:9\n")

# The back end decides on an assertion, as the entry on assert in
# docs/decisions.md says, so the build that compiles the program decides.
# A library file carries the assertion, and the same library gives a
# release program without it and a dev program that traps.
get_filename_component(here "${SOURCE}" DIRECTORY)
file(MAKE_DIRECTORY "${WORK}/root/com/example" "${WORK}/lib/com/example")
file(WRITE "${WORK}/root/com/example/checked.anti"
     "pub fn halve(n: int) -> int\n{\n\tassert(n > 0);\n\treturn n / 2;\n}\n")
antic_build(-c -I "${WORK}/root" -o "${WORK}/lib/com/example/checked.antl"
            "${WORK}/root/com/example/checked.anti")
file(WRITE "${WORK}/consumer.anti"
     "import com.example.checked;\n\nfn main() -> int\n{\n\treturn checked.halve(0);\n}\n")
antic_program("${WORK}/quiet" "${WORK}/consumer.anti" -I "${WORK}/lib")
program_expect("quiet" COMMAND "${WORK}/quiet")
file(STRINGS "${WORK}/quiet" text)
if(text MATCHES "assertion failed")
    message(FATAL_ERROR "the library assertion reached a release program")
endif()
antic_build(--dev --runtime "${RUNTIME}" -o "${WORK}/checked"
            "${WORK}/lib/com/example/checked.antl")
antic_program("${WORK}/trap" "${WORK}/consumer.anti" --dev -I "${WORK}/lib"
              "${WORK}/checked${OBJECT}")
program_expect("trap" COMMAND "${WORK}/trap" ABORTS
               ERR_MATCH "^trap: assertion failed: n > 0 at com/example/checked\\.anti:3:9\n")
