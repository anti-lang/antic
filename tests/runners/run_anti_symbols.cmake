# Drive `anti symbols inventory`, `check` and `resolve` over a deployment
# of the release program of tests/anti-symbols/tracer. Run with cmake -P
# and these values:
#   ANTI     the anti executable
#   ANTIC    the antic executable
#   RUNTIME  the runtime archive
#   FIXTURE  tests/anti-symbols
#   HOST     the target name of this host
#   WORK     a directory this run writes into
#
# The deployment is the program, its symbols archive and a runtime
# configuration. It also holds a second program, with an archive of its
# own.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

set(project "${WORK}/tracer")
set(deploy "${WORK}/deploy")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${deploy}")
file(COPY "${FIXTURE}/tracer" DESTINATION "${WORK}")

# Run `anti symbols` in the deployment, and give its status and output.
function(symbols out_status out_text)
    execute_process(COMMAND "${ANTI}" symbols ${ARGN}
                    WORKING_DIRECTORY "${deploy}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err ENCODING NONE)
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_text} "${out}${err}" PARENT_SCOPE)
endfunction()

# The build id in the notice of a binary.
function(build_id file out)
    file(STRINGS "${file}" lines REGEX "^build [0-9a-f]+$")
    list(GET lines 0 line)
    string(SUBSTRING "${line}" 6 -1 id)
    set(${out} "${id}" PARENT_SCOPE)
endfunction()

function(release)
    anti_run(status out err "${project}" build --release --runtime "${RUNTIME}")
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the release build failed with ${status}\n"
                            "${out}${err}")
    endif()
endfunction()

release()
set(dist "${project}/dist/${HOST}/release")
file(COPY "${dist}/tracer" "${dist}/tracer-symbols.zip"
     DESTINATION "${deploy}")
build_id("${deploy}/tracer" program_id)

file(WRITE "${deploy}/app.toml" "[runtime]\nthreads = 2\n")
# The second program and its debug twin, which carry one build id. Its
# archive is packed by another tool, which compresses what it holds.
file(WRITE "${WORK}/second.anti" "fn main() -> int\n{\n\treturn 0;\n}\n")
antic_build(--runtime "${RUNTIME}" -o "${deploy}/second"
            "${WORK}/second.anti")
file(MAKE_DIRECTORY "${WORK}/twin")
antic_build(-g --runtime "${RUNTIME}" -o "${WORK}/twin/second.debug"
            "${WORK}/second.anti")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf
                        "${deploy}/second-symbols.zip" --format=zip
                        second.debug
                WORKING_DIRECTORY "${WORK}/twin" RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "the archive of the second program was not written")
endif()
build_id("${deploy}/second" second_id)

# The inventory folds each archive into one, keyed by build id.
symbols(status text inventory --conf app.toml --out "${WORK}/all.zip")
if(NOT status EQUAL 0 OR NOT text MATCHES "present [^\n]*tracer ${program_id}\n"
   OR NOT text MATCHES "present [^\n]*second ${second_id}\n"
   OR NOT text MATCHES "with 2 of 2 modules")
    message(FATAL_ERROR "the inventory gave ${status}\n${text}")
endif()
file(ARCHIVE_EXTRACT INPUT "${WORK}/all.zip" DESTINATION "${WORK}/all")
if(NOT EXISTS "${WORK}/all/${program_id}/tracer.debug" OR
   NOT EXISTS "${WORK}/all/${program_id}/tracer.map")
    message(FATAL_ERROR "the inventory holds no symbols of the program")
endif()
file(READ "${WORK}/all/index.toml" index)
if(NOT index MATCHES "module = 'tracer'\nid = '${program_id}'\nversion = '1.2.0'\nsource = '[^\n]*tracer-symbols.zip'")
    message(FATAL_ERROR "the index names the program wrongly\n${index}")
endif()
if(NOT EXISTS "${WORK}/all/${second_id}/second.debug")
    message(FATAL_ERROR "the inventory holds no symbols of the second program")
endif()

# Every module has its symbols, beside it and in the inventory.
symbols(status text check --conf app.toml)
if(NOT status EQUAL 0 OR text MATCHES "stale|missing")
    message(FATAL_ERROR "the check beside the binaries gave ${status}\n${text}")
endif()
symbols(status text check --conf app.toml --symbols "${WORK}/all.zip")
if(NOT status EQUAL 0 OR text MATCHES "stale|missing")
    message(FATAL_ERROR "the check of the inventory gave ${status}\n${text}")
endif()

# A release trace comes out with the function and the file and line of
# every frame of the program. The frame outside it stays raw, and so
# does every frame when no archive holds its module.
program_expect("trace" COMMAND "${deploy}/tracer" ANY_OUT)
set(trace "${program_stdout}")
symbols(status text resolve "${WORK}/trace.stdout" --symbols
        "${WORK}/all.zip" --symbols "${deploy}/second-symbols.zip")
set(frame "0x[0-9a-f]+ 0\\+0x[0-9a-f]+")
# Release mode inlines inner, the copy and outer into main, as the entry
# on inlined frames in docs/decisions.md says. The one frame of the
# program is main, at the line of the capture in inner, and the map holds
# no copy to name.
set(frames "main tracer\\.anti:11")
foreach(wanted IN LISTS frames)
    if(NOT text MATCHES "\n${frame} com\\.example\\.tracer\\.${wanted}\n")
        message(FATAL_ERROR "the resolved trace names no ${wanted}\n${text}")
    endif()
endforeach()
string(REGEX MATCHALL "\n[^\n]*" raw_lines "\n${trace}")
string(REGEX MATCHALL "\n[^\n]*" resolved_lines "\n${text}")
list(LENGTH raw_lines raw_count)
list(LENGTH resolved_lines resolved_count)
if(NOT status EQUAL 0 OR NOT raw_count EQUAL resolved_count)
    message(FATAL_ERROR "resolve gave ${status} and other lines\n${trace}\n"
                        "became\n${text}")
endif()
foreach(line IN LISTS raw_lines)
    if(line MATCHES "^\nmodule " OR line MATCHES " [1-9][0-9]*\\+0x")
        string(FIND "\n${text}" "${line}\n" at)
        if(at LESS 0)
            message(FATAL_ERROR "resolve changed the line '${line}'\n${text}")
        endif()
    endif()
endforeach()
symbols(status text resolve "${WORK}/trace.stdout" --symbols
        "${deploy}/second-symbols.zip")
if(NOT status EQUAL 0 OR NOT text STREQUAL trace)
    message(FATAL_ERROR "an archive that matches no frame changed the trace\n"
                        "${text}")
endif()

# A rebuilt program leaves both archives stale, and a program without an
# archive is missing. Either stops a rollout.
file(READ "${project}/src/com/example/tracer.anti" source)
string(REPLACE "return outer(1) - 3;" "return outer(2) - 4;" source
       "${source}")
file(WRITE "${project}/src/com/example/tracer.anti" "${source}")
release()
file(COPY_FILE "${dist}/tracer" "${deploy}/tracer")
build_id("${deploy}/tracer" rebuilt_id)
if(rebuilt_id STREQUAL program_id)
    message(FATAL_ERROR "the changed program kept its build id")
endif()
symbols(status text check --conf app.toml)
if(status EQUAL 0 OR NOT text MATCHES "stale [^\n]*tracer ${rebuilt_id}\n")
    message(FATAL_ERROR "the check beside a rebuilt program gave ${status}\n"
                        "${text}")
endif()
symbols(status text check --conf app.toml --symbols "${WORK}/all.zip")
if(status EQUAL 0 OR NOT text MATCHES "stale [^\n]*tracer ${rebuilt_id}\n")
    message(FATAL_ERROR "the check of an old inventory gave ${status}\n"
                        "${text}")
endif()
file(REMOVE "${deploy}/tracer-symbols.zip")
symbols(status text check --conf app.toml)
if(status EQUAL 0 OR NOT text MATCHES "missing [^\n]*tracer ${rebuilt_id}\n")
    message(FATAL_ERROR "the check without an archive gave ${status}\n"
                        "${text}")
endif()
