# The reducer of tools/fuzz shrinks a find to a small program that still
# shows it. The test writes the program of one seed with the generator,
# adds a line that the checker refuses, saves the two as a find of the
# kind `refused` and runs the reducer on it. The reduced program must be
# at most MOST lines, hold the line and give the one message of the
# original.
#
# CASE=differs saves a program whose dev build stops at a call of `agree`
# that fails and that runs to its end in the other modes. The reducer must
# keep that call with its block, and take the object beside it with its
# `delete`: a reducer that takes the `delete` alone keeps a leak of its own
# making, which ends the modes differently as well.
# Run with cmake -P and these values:
#   CASE     refused or differs
#   ROOT     the repository
#   ANTIC    the antic executable
#   RUNTIME  the runtime directory
#   WORK     a scratch directory
#
# DESIGN: a refusal stands in for a defect, so the test needs no defect of
# antic and takes one front end run per check, a few seconds in all.

cmake_minimum_required(VERSION 3.21)

include("${ROOT}/tests/program_output.cmake")
include("${ROOT}/tools/fuzz/generate.cmake")

set(find "${WORK}/find")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${find}")

# Reduce the find and set <out> to the text of the reduced program.
function(reduce out)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DFIND=${find}"
                            "-DWORK=${WORK}/reduce" "-DANTIC=${ANTIC}"
                            "-DRUNTIME=${RUNTIME}"
                            -P "${ROOT}/tools/fuzz/reduce.cmake"
                    RESULT_VARIABLE status OUTPUT_VARIABLE output
                    ERROR_VARIABLE err ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the reducer failed with ${status}:\n${output}${err}")
    endif()
    file(READ "${find}/${FUZZ_REDUCED_NAME}" text)
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "differs")
    set(checked [=[
fn agree(ok: bool)
{
	assert(ok, "agree");
}

fn main() -> int
{
]=])
    set(block [=[
	{
		let v3 = 1;
		v3 = v3 +% 1;
		agree(v3 == 1);
	}
	return 0;
}
]=])
    file(WRITE "${find}/${FUZZ_PROGRAM_NAME}"
         "${checked}\tlet r1 = alloc [3]int;\n\tdefer delete(r1);\n${block}")
    file(WRITE "${find}/${FUZZ_KIND_NAME}" "differs\n")
    file(WRITE "${find}/${FUZZ_DETAIL_NAME}" "dev and release differ\n")
    reduce(text)
    if(NOT text STREQUAL "${checked}${block}")
        message(FATAL_ERROR "the reduced program is\n${text}and not\n${checked}${block}")
    endif()
    return()
endif()

set(MOST 10)
set(LINE "\tlet zz: int = no_such_name;")
set(MESSAGE "error: unknown name `no_such_name`")

fuzz_generate(program 7 2)
string(FIND "${program}" "\tlet acc: int = " at)
if(at EQUAL -1)
    message(FATAL_ERROR "the program of seed 7 declares no accumulator")
endif()
string(SUBSTRING "${program}" ${at} -1 rest)
string(FIND "${rest}" "\n" end)
math(EXPR end "${at} + ${end} + 1")
string(SUBSTRING "${program}" 0 ${end} head)
string(SUBSTRING "${program}" ${end} -1 tail)
file(WRITE "${find}/${FUZZ_PROGRAM_NAME}" "${head}${LINE}\n${tail}")
file(WRITE "${find}/${FUZZ_KIND_NAME}" "refused\n")
file(WRITE "${find}/${FUZZ_DETAIL_NAME}" "antic exited with 1 in mode dev\n")

reduce(text)
set(reduced "${find}/${FUZZ_REDUCED_NAME}")
file(STRINGS "${reduced}" lines)
list(LENGTH lines count)
if(count GREATER MOST)
    message(FATAL_ERROR "the reduced program holds ${count} lines, more than ${MOST}:\n${text}")
endif()
string(FIND "${text}" "${LINE}" kept)
if(kept EQUAL -1)
    message(FATAL_ERROR "the reduced program lost the line it shows:\n${text}")
endif()
antic_run(status out err COMMAND --runtime "${RUNTIME}" --front-end "${reduced}")
string(REGEX REPLACE "^[^\n]*\\.anti:[0-9]+:[0-9]+: " "" err "${err}")
if(NOT status EQUAL 1 OR NOT err STREQUAL "${MESSAGE}\n")
    message(FATAL_ERROR "antic gives ${status} and `${err}` for the reduced program, "
                        "where the find gives 1 and `${MESSAGE}`")
endif()
