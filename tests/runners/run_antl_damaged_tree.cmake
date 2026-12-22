# antic refuses a library file whose generic has one damaged byte in its
# checked tree. Each case changes a byte that the reader takes and lowering
# meets, and antic says that the file is damaged. Run with cmake -P and
# these values:
#   ANTIC     the antic executable
#   POKE      the poke_byte executable
#   RUNTIME   the runtime archive
#   WORK      a scratch directory

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/good/lib")
file(WRITE "${WORK}/good/lib/generic.anti"
     "//! A generic whose tree a case damages.\n\n"
     "/** A copy of the value, through a local. */\n"
     "pub fn same<T>(x: T) -> T\n{\n\tlet y = dup(x);\n\treturn y;\n}\n")
file(WRITE "${WORK}/user.anti"
     "import lib.generic;\n\nfn main() -> int\n{\n\treturn generic.same(0);\n}\n")
antic_build(-c --runtime "${RUNTIME}" -I "${WORK}/good" -o "${WORK}/good/lib/generic.antl"
            "${WORK}/good/lib/generic.anti")
file(READ "${WORK}/good/lib/generic.antl" hex HEX)

# A case is the bytes before the changed one, the changed one, the bytes
# after it and the value that takes its place.
set(faults "")
foreach(case IN ITEMS
        "00000000|01|01000000780400|2"
        "0200000001000000|02|0000000006000000020000|0"
        "0600000000000000|01|0000000200000000000000|0")
    string(REPLACE "|" ";" case "${case}")
    list(GET case 0 before)
    list(GET case 1 old)
    list(GET case 2 after)
    list(GET case 3 value)
    string(FIND "${hex}" "${before}${old}${after}" at)
    if(at LESS 0)
        message(FATAL_ERROR "no ${before}${old}${after} in the library file")
    endif()
    string(LENGTH "${before}" n)
    math(EXPR byte "(${at} + ${n}) / 2")
    set(dir "${WORK}/${byte}")
    file(MAKE_DIRECTORY "${dir}/lib")
    execute_process(
        COMMAND "${POKE}" "${WORK}/good/lib/generic.antl" "${dir}/lib/generic.antl"
                "${byte}" "${value}"
        RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "poke_byte failed with ${status}")
    endif()
    antic_run(status out err COMMAND -S --runtime "${RUNTIME}" -I "${dir}"
              -o "${dir}/user.s" "${WORK}/user.anti")
    if(NOT status EQUAL 1 OR NOT err MATCHES "is damaged")
        string(APPEND faults "byte ${byte} set to ${value}: antic gave "
                             "`${status}`\n${err}")
    endif()
endforeach()
if(faults)
    message(FATAL_ERROR "antic does not refuse a damaged tree\n${faults}")
endif()
