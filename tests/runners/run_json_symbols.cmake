# What a linked program holds of anti.json. One that reads and writes no JSON
# holds neither the reader nor the writer of the runtime, no function of the
# module, no `write_json` or `read_json` of a collection and no shape of a type.
# A collection implements json.Custom, so its table could keep them all alive.
# Run with cmake -P and these values:
#   ANTIC    the antic executable
#   RUNTIME  its runtime directory
#   OBJDUMP  llvm-objdump of the runtime archive
#   SOURCE   the program
#   OPTIONS  options of antic, separated by commas
#   OBJECTS  the dev objects to link, separated by commas
#   EXPECT   `none`, or `some` for a program that reads and writes JSON
#   WORK     the directory of the executable

cmake_minimum_required(VERSION 3.21)

set(NAMES "json|anti_rt_reader_|anti_rt_writer_|anti_rt_shape|[.]shape")

get_filename_component(name "${SOURCE}" NAME_WE)
string(REPLACE "," ";" options "${OPTIONS}")
string(REPLACE "," ";" objects "${OBJECTS}")
file(MAKE_DIRECTORY "${WORK}")
set(exe "${WORK}/${name}")
execute_process(COMMAND "${ANTIC}" -g --runtime "${RUNTIME}" ${options}
                        -o "${exe}" "${SOURCE}" ${objects}
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "antic failed with ${status}\n${out}${err}")
endif()
if(NOT EXISTS "${exe}")
    set(exe "${exe}.exe")
endif()
execute_process(COMMAND "${OBJDUMP}" -t "${exe}"
    RESULT_VARIABLE status OUTPUT_VARIABLE table ERROR_VARIABLE err)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "llvm-objdump -t failed with ${status}\n${err}")
endif()
string(REGEX REPLACE "[][;]" "_" table "${table}")
string(REPLACE "\n" ";" lines "${table}")
set(found "")
set(count 0)
foreach(line IN LISTS lines)
    # The name of a symbol stands last. The path of a source file that a debug
    # line names is none.
    if(line MATCHES "[*]DEBUG[*]| d +[*]" OR NOT line MATCHES "([^ ]+)$")
        continue()
    endif()
    set(symbol "${CMAKE_MATCH_1}")
    math(EXPR count "${count} + 1")
    if(symbol MATCHES "${NAMES}")
        string(APPEND found "\n  ${symbol}")
    endif()
endforeach()
if(count LESS 20)
    message(FATAL_ERROR "the table of ${exe} holds ${count} symbols")
endif()
if(EXPECT STREQUAL "none" AND NOT found STREQUAL "")
    message(FATAL_ERROR "${name} uses no JSON and holds:${found}")
endif()
if(EXPECT STREQUAL "some" AND NOT found MATCHES "anti_rt_reader_value")
    message(FATAL_ERROR "${name} reads JSON, and no symbol says so:${found}")
endif()
