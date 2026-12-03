# What a dev build reports on standard error before it aborts, where the
# release build compiles the program and may hang, so it is not run. Run
# with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    the program
#   WORK      a directory for the files
#   TIMEOUT   the seconds a run may take. A program that hangs is stopped
#             and fails the test, where a time limit of ctest fails it
#             whatever WILL_FAIL says
#   PATTERN   the pattern of the message

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

get_filename_component(name "${SOURCE}" NAME_WE)
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/${name}.dev" "${SOURCE}" --dev)
antic_program("${WORK}/${name}.release" "${SOURCE}")
program_expect("${name} dev" COMMAND "${WORK}/${name}.dev" ABORTS
               ERR_MATCH "${PATTERN}" TIMEOUT "${TIMEOUT}")
