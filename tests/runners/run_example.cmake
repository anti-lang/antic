# One project of examples/ passes `anti check`, `anti test` and
# `anti build`, as a reader runs them. It never starts the program, which
# may open a window. Run with cmake -P and these values:
#   ANTI     the anti executable
#   RUNTIME  the runtime archive
#   PROJECT  the directory of the example
#   WORK     a directory for a copy of it, since a build writes beside the
#            manifest

cmake_minimum_required(VERSION 3.21)

file(REMOVE_RECURSE "${WORK}")
file(COPY "${PROJECT}/" DESTINATION "${WORK}"
     PATTERN build EXCLUDE PATTERN dist EXCLUDE)

foreach(command check test build)
    execute_process(COMMAND "${ANTI}" ${command} --runtime "${RUNTIME}"
                    WORKING_DIRECTORY "${WORK}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "anti ${command} gave ${status}:\n${out}${err}")
    endif()
    if("${out}${err}" MATCHES "warning:")
        message(FATAL_ERROR "anti ${command} warns:\n${out}${err}")
    endif()
endforeach()

file(READ "${PROJECT}/anti.lock" kept)
file(READ "${WORK}/anti.lock" written)
if(NOT kept STREQUAL written)
    message(FATAL_ERROR "the build wrote another anti.lock:\n${written}")
endif()
