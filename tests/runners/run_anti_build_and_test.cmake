# Run `anti build`, `anti run` and `anti test` in one project. Run with
# cmake -P and these values:
#   ANTI      the anti executable
#   RUNTIME   the runtime archive
#   WORK      a directory for the project
#   CASE      turns     the second turn of the three writes no file of
#                       build/, since the memory checks of `anti run` and
#                       `anti test` have a directory of their own
#             at_once   two builds beside a test and beside a run end with 0
#                       and name no changed file, from nothing and over a
#                       build that stands
#             any_name  a program with the name `memory-checks` builds and
#                       runs in turns, and lies in the directory of its mode
#             lib_name  a program with the name `lib`, which is also the
#                       directory of the library files, builds in each mode
#             obj_name  the same with `OBJ`, another case of the directory of
#                       the objects
#             held_copy `anti run` with and without the memory checks starts
#                       the program it built, where a build of the other
#                       kind puts its own into dist/ before the start. FAULTS
#                       is anti_faults, whose seam runs a command before a
#                       call
#             stopped   a build removes the object of `main` that a stopped
#                       build left beside its place

cmake_minimum_required(VERSION 3.21)

set(here "${WORK}/app")
set(tools --runtime "${RUNTIME}")
file(REMOVE_RECURSE "${WORK}")
file(WRITE "${here}/anti.toml" "[package]\nname = \"com.example.app\"\n")
file(WRITE "${here}/src/com/example/app.anti"
     "//! The program.\n\nimport com.example.app.half;\n\n"
     "fn main() -> int\n{\n\treturn half.half(0);\n}\n")
file(WRITE "${here}/src/com/example/app/half.anti"
     "//! Halving.\n\n/// Half n.\npub fn half(n: int) -> int\n{\n"
     "\treturn n / 2;\n}\n\n"
     "tests\n{\n\tfn halves()\n\t{\n\t\tlet n = half(4);\n\t\tassert(n == 2);\n\t}\n}\n")

# Run the commands in ARGN, one after the other.
function(turn)
    foreach(command IN LISTS ARGN)
        execute_process(COMMAND "${ANTI}" ${command} ${tools}
                        WORKING_DIRECTORY "${here}" RESULT_VARIABLE status
                        OUTPUT_VARIABLE text ERROR_VARIABLE text ENCODING NONE)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "anti ${command}: status ${status}\n${text}")
        endif()
    endforeach()
endfunction()

# Each file of build/ but the work directory of `anti test`, with its time.
function(snapshot out)
    file(GLOB_RECURSE files "${here}/build/*")
    list(FILTER files EXCLUDE REGEX "/build/tests/")
    set(list "")
    foreach(file IN LISTS files)
        file(TIMESTAMP "${file}" time "%Y%m%d%H%M%S")
        list(APPEND list "${file}=${time}")
    endforeach()
    set(${out} "${list}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "turns")
    turn(build run test)
    snapshot(before)
    # CMake reads the time in seconds.
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
    turn(build run test)
    snapshot(after)
    list(REMOVE_ITEM after ${before})
    if(after)
        list(JOIN after "\n  " after)
        message(FATAL_ERROR "the second turn wrote\n  ${after}")
    endif()
elseif(CASE STREQUAL "at_once")
    foreach(round test run test run)
        # The commands of one call run at the same time. The output of each
        # goes to the next one, so the one that prints stands last.
        execute_process(
            COMMAND "${ANTI}" build ${tools}
            COMMAND "${ANTI}" build ${tools}
            COMMAND "${ANTI}" ${round} ${tools}
            WORKING_DIRECTORY "${here}" RESULTS_VARIABLE statuses
            OUTPUT_VARIABLE out ERROR_VARIABLE err ENCODING NONE)
        if(NOT "${statuses}" STREQUAL "0;0;0" OR NOT err STREQUAL "")
            message(FATAL_ERROR "beside ${round}: the statuses ${statuses} "
                                "and the messages\n${err}")
        endif()
    endforeach()
elseif(CASE MATCHES "^(any|lib|obj)_name$")
    set(name memory-checks)
    if(CASE STREQUAL "lib_name")
        set(name lib)
    elseif(CASE STREQUAL "obj_name")
        set(name OBJ)
    endif()
    file(APPEND "${here}/anti.toml" "program = \"${name}\"\n")
    turn(build run build)
    execute_process(COMMAND "${ANTI}" build --release ${tools}
                    WORKING_DIRECTORY "${here}" COMMAND_ERROR_IS_FATAL ANY)
    foreach(mode dev release)
        file(GLOB program "${here}/dist/*/${mode}/${name}"
                          "${here}/dist/*/${mode}/${name}.exe")
        if(program STREQUAL "")
            message(FATAL_ERROR "dist/ holds no program ${name} of ${mode}")
        endif()
    endforeach()
    if(CASE STREQUAL "any_name")
        file(GLOB program "${here}/build/*/dev/${name}"
                          "${here}/build/*/dev/${name}.exe")
        if(program STREQUAL "")
            message(FATAL_ERROR "the program left the directory of its mode")
        endif()
    endif()
elseif(CASE STREQUAL "held_copy")
    set(checked "build;--memory-checks")
    set(plain build)
    set(run_checked run)
    set(run_plain "run;--no-memory-checks")
    foreach(kind checked plain)
        execute_process(COMMAND "${ANTI}" ${${kind}} ${tools}
                        WORKING_DIRECTORY "${here}" COMMAND_ERROR_IS_FATAL ANY)
        file(GLOB program "${here}/dist/*/dev/app" "${here}/dist/*/dev/app.exe")
        file(COPY_FILE "${program}" "${WORK}/${kind}")
    endforeach()
    foreach(kind checked plain)
        set(other plain)
        if(kind STREQUAL "plain")
            set(other checked)
        endif()
        file(REMOVE_RECURSE "${here}/dist")
        file(REMOVE "${WORK}/ran")
        # The build is up to date, so the renames are those of the program
        # and of the notice into dist/. The seam refuses the start, and
        # dist/ holds the program it would have started.
        set(ENV{ANTI_FAULT_RUN}
            "\"${CMAKE_COMMAND}\" -E copy \"${WORK}/${other}\" \"${program}\" && \"${CMAKE_COMMAND}\" -E touch \"${WORK}/ran\"")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E env
                                ANTI_FAULT=rename:2:RUN,run:1:EACCES
                                "${FAULTS}" ${run_${kind}} ${tools}
                        WORKING_DIRECTORY "${here}" RESULT_VARIABLE status
                        OUTPUT_VARIABLE text ERROR_VARIABLE text ENCODING NONE)
        if(NOT EXISTS "${WORK}/ran")
            message(FATAL_ERROR "the run made no second rename\n${text}")
        endif()
        file(SHA256 "${WORK}/${kind}" built)
        file(SHA256 "${program}" started)
        if(NOT started STREQUAL built OR NOT text MATCHES "Permission denied")
            message(FATAL_ERROR "`${run_${kind}}` starts the other program: "
                                "status ${status}\n${text}")
        endif()
    endforeach()
elseif(CASE STREQUAL "stopped")
    turn(build)
    file(GLOB_RECURSE objects "${here}/build/*/app.o" "${here}/build/*/app.obj")
    if(NOT objects)
        message(FATAL_ERROR "no object of `main` under build/")
    endif()
    # A number that no process has.
    foreach(object IN LISTS objects)
        file(WRITE "${object}.2000000000.new" "left")
    endforeach()
    file(APPEND "${here}/src/com/example/app.anti" "\nfn more()\n{\n}\n")
    turn(build)
    file(GLOB_RECURSE left "${here}/build/*.new")
    if(left)
        message(FATAL_ERROR "the builds left ${left}")
    endif()
else()
    message(FATAL_ERROR "`${CASE}` is no case of this runner")
endif()
