# `antic --dev` links the dev objects of the standard library that a
# package holds beside the library files. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   ANTI      the anti executable
#   ROOT      the repository
#   CASE      the case to run, one of the list below
#   TARGET    the target of this host
#   OBJECT    the suffix of an object of this host
#   EXE       the suffix of a program of this host
#   WORK      a directory this run writes into
#
# The cases, each in an archive laid out as a package is, with antic in its
# bin/ and no --runtime:
#   imports          a program of anti.collection, whose module imports others
#   trap             an index past the end of a list names the file and the
#                    line of the library, without -g
#   named            an object of anti.io on the command line stands in place
#                    of the one of the package, beside those of the others
#   named_platform   the same through --linker platform, where a command line
#                    with an object names every one
#   platform         --linker platform without an object
#   missing          a package without one object: the message names the module
#                    and its command makes the object
#   own_library      a library file of a module of the user's own under `anti.`,
#                    found through -I, takes no object that lies beside it
#   own_module       a module of the user with its own object on the command
#                    line, beside those of the library
#   missing_two, missing_three
#                    the same without two objects and without three
#   memory_checks    the package holds no object with the checks: the command
#                    of each module makes one, and the link takes them
#   level            the same for a --cpu below the default
#   level_checks     the same for both
#   unused           a program that needs no object of a module links where
#                    the package has none
#   anti             anti build, run and test make the objects themselves, so
#                    they need none of the package, and the trap names the
#                    file and the line of the library there as well
#
# Checks: [B-1] [B-2] [TOOL-12]

cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0205)
    cmake_policy(SET CMP0205 NEW)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

foreach(value ANTIC ANTI RUNTIME ROOT CASE TARGET OBJECT WORK)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "${value} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
set(package "${WORK}/anti")
if(CASE STREQUAL "missing")
    # A shell takes the unquoted path apart.
    set(package "${WORK}/q$x (1)/it's/anti")
endif()
file(MAKE_DIRECTORY "${package}/bin")
file(GLOB tools RELATIVE "${RUNTIME}/bin" "${RUNTIME}/bin/*")
foreach(tool IN LISTS tools)
    file(CREATE_LINK "${RUNTIME}/bin/${tool}" "${package}/bin/${tool}"
         COPY_ON_ERROR SYMBOLIC)
endforeach()
foreach(dir lib licenses sysroot)
    file(CREATE_LINK "${RUNTIME}/${dir}" "${package}/${dir}"
         COPY_ON_ERROR SYMBOLIC)
endforeach()
file(COPY "${RUNTIME}/std" DESTINATION "${package}")
file(COPY "${ANTIC}" DESTINATION "${package}/bin")
get_filename_component(antic "${ANTIC}" NAME)
set(antic "${package}/bin/${antic}")

# Run antic in WORK and set status, out and err.
function(run)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${WORK}"
                    RESULT_VARIABLE status OUTPUT_VARIABLE out
                    ERROR_VARIABLE err TIMEOUT 60 ENCODING NONE)
    set(status "${status}" PARENT_SCOPE)
    set(out "${out}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
endfunction()

# Build main.anti with the options after it and expect no message.
macro(build)
    run("${antic}" --dev ${ARGN} -o main main.anti)
    if(NOT status EQUAL 0 OR NOT "${out}${err}" STREQUAL "")
        message(FATAL_ERROR "the build ended with ${status}:\n${out}${err}")
    endif()
endmacro()

# The standard error ends with the line text and then commands, each indented
# by two spaces on a line of its own. Run each, as a user types it, and set
# modules to the modules whose objects they make.
function(type_commands text)
    set(modules "")
    string(FIND "${err}" "\n${text}\n" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "no line is\n${text}\nin\n${err}")
    endif()
    string(LENGTH "\n${text}\n" length)
    math(EXPR at "${at} + ${length}")
    string(SUBSTRING "${err}" ${at} -1 lines)
    string(REGEX REPLACE "\n$" "" lines "${lines}")
    string(REPLACE "\n" ";" lines "${lines}")
    foreach(line IN LISTS lines)
        if(NOT line MATCHES "^  antic (--dev .*/std/anti/([a-z]+)\\.antl['\"]?)$")
            message(FATAL_ERROR "the line\n${line}\nis no command")
        endif()
        set(command "${CMAKE_MATCH_1}")
        list(APPEND modules "anti.${CMAKE_MATCH_2}")
        if(CMAKE_HOST_WIN32)
            separate_arguments(command WINDOWS_COMMAND "${command}")
            run("${antic}" ${command})
        else()
            run(sh -c "\"$0\" ${command}" "${antic}")
        endif()
        if(NOT status EQUAL 0 OR NOT "${out}${err}" STREQUAL "")
            message(FATAL_ERROR "the command\n${line}\nended with "
                                "${status}:\n${out}${err}")
        endif()
    endforeach()
    set(modules "${modules}" PARENT_SCOPE)
endfunction()

# The text holds the trap of l[3] at the line of the index of List.
function(expect_trap text)
    if(NOT text MATCHES "trap: index out of bounds: index 3, length 1 at anti/collection\\.anti:([0-9]+):[0-9]+\n")
        message(FATAL_ERROR "the trap says\n${text}")
    endif()
    set(number "${CMAKE_MATCH_1}")
    math(EXPR at "${number} - 1")
    file(READ "${ROOT}/src/std/anti/collection.anti" text)
    string(REGEX REPLACE "[][;]" "." text "${text}")
    string(REPLACE "\n" ";" text "${text};")
    list(GET text ${at} line)
    if(NOT line MATCHES "return self\\.items\\(\\)")
        message(FATAL_ERROR "line ${number} of anti/collection.anti is no "
                            "index: ${line}")
    endif()
endfunction()

set(source "import anti.collection.{List};
import anti.io;

fn main() -> int
{
	let l = List<int> { };
	l.push(4);
	io.println(f\"first {l[0]}\");
	return 0;
}
")
set(needed anti.collection anti.io anti.json anti.lang anti.mem anti.os anti.text)

# Compile a copy of anti.io whose `println` ends its line with another text,
# as a user does who changes the module, and set own to its object.
macro(own_io)
    file(READ "${ROOT}/src/std/anti/io.anti" text)
    string(REPLACE "	line.write(b\"\\n\");" "	line.write(b\" own\\n\");" changed
           "${text}")
    if(changed STREQUAL text)
        message(FATAL_ERROR "println of anti.io ends its line another way")
    endif()
    file(WRITE "${WORK}/own/anti/io.anti" "${changed}")
    run("${antic}" -c --anti-internal -I own -o own/anti/io.antl
        own/anti/io.anti)
    if(status EQUAL 0)
        run("${antic}" --dev -o own/io own/anti/io.antl)
    endif()
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "anti.io did not compile:\n${out}${err}")
    endif()
    set(own "own/io${OBJECT}")
endmacro()

file(WRITE "${WORK}/main.anti" "${source}")
if(CASE STREQUAL "imports")
    build()
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4\n")
elseif(CASE STREQUAL "trap")
    string(REPLACE "l[0]" "l[3]" source "${source}")
    file(WRITE "${WORK}/main.anti" "${source}")
    build()
    program_expect(main COMMAND "${WORK}/main${EXE}" ABORTS ANY_ERR)
    expect_trap("${program_stderr}")
elseif(CASE STREQUAL "named")
    own_io()
    build(${own})
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4 own\n")
elseif(CASE STREQUAL "named_platform")
    own_io()
    set(objects ${own})
    foreach(module IN LISTS needed)
        if(NOT module STREQUAL "anti.io")
            string(REPLACE "." "/" path "${module}")
            list(APPEND objects "anti/std/${path}.${TARGET}${OBJECT}")
        endif()
    endforeach()
    build(--linker platform ${objects})
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4 own\n")
elseif(CASE STREQUAL "platform")
    build(--linker platform)
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4\n")
elseif(CASE MATCHES "^missing")
    if(CASE STREQUAL "missing")
        set(gone anti.io)
        set(text "antic: the package lacks the dev object of `anti.io`. If the linker misses a name of that module, this command makes it:")
    elseif(CASE STREQUAL "missing_two")
        set(gone anti.io anti.text)
        set(text "antic: the package lacks the dev objects of `anti.text` and `anti.io`. If the linker misses a name of those modules, these commands make them:")
    else()
        set(gone anti.io anti.os anti.text)
        set(text "antic: the package lacks the dev objects of `anti.text`, `anti.os` and `anti.io`. If the linker misses a name of those modules, these commands make them:")
    endif()
    foreach(module IN LISTS gone)
        string(REPLACE "." "/" path "${module}")
        file(REMOVE "${package}/std/${path}.${TARGET}${OBJECT}")
    endforeach()
    run("${antic}" --dev -o main main.anti)
    if(NOT status EQUAL 1)
        message(FATAL_ERROR "the build ended with ${status}:\n${out}${err}")
    endif()
    type_commands("${text}")
    list(SORT modules)
    if(NOT modules STREQUAL gone)
        message(FATAL_ERROR "the commands make `${modules}`")
    endif()
    build()
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4\n")
elseif(CASE STREQUAL "memory_checks" OR CASE MATCHES "^level")
    if(CASE STREQUAL "memory_checks")
        set(options --memory-checks)
    elseif("${TARGET}" MATCHES "x86_64$")
        set(options --cpu v1)
    else()
        set(options --cpu armv8.0)
    endif()
    if(CASE STREQUAL "level_checks")
        list(PREPEND options --memory-checks)
    endif()
    string(REPLACE ";" " " shown "${options}")
    string(REPLACE "--memory-checks --cpu" "--memory-checks` and `--cpu" shown
           "${shown}")
    run("${antic}" --dev ${options} -o main main.anti)
    if(NOT status EQUAL 1)
        message(FATAL_ERROR "the build ended with ${status}:\n${out}${err}")
    endif()
    type_commands("antic: the package holds no dev objects for `${shown}`. If the linker misses a name that starts with `anti.`, make the object of that module and name it on the command line:")
    list(SORT modules)
    if(NOT modules STREQUAL needed)
        message(FATAL_ERROR "the commands make `${modules}`")
    endif()
    list(TRANSFORM modules APPEND "${OBJECT}")
    build(${options} ${modules})
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4\n")
elseif(CASE STREQUAL "own_library")
    own_io()
    file(COPY_FILE "${WORK}/${own}" "${WORK}/own/anti/io.${TARGET}${OBJECT}")
    run("${antic}" --dev -I own -o main main.anti)
    if(NOT status EQUAL 1 OR NOT err MATCHES "anti\\.io\\.println" OR
       err MATCHES "misses a name")
        message(FATAL_ERROR "the build ended with ${status}:\n${out}${err}")
    endif()
    build(-I own ${own})
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "first 4 own\n")
elseif(CASE STREQUAL "own_module")
    file(WRITE "${WORK}/own/com/example/numbers.anti"
         "import anti.collection.{List};
import anti.io;

pub fn show(n: int)
{
	let l = List<int> { };
	l.push(n);
	io.println(f\"number {l[0]}\");
}
")
    file(WRITE "${WORK}/main.anti" "import com.example.numbers;
${source}")
    file(READ "${WORK}/main.anti" text)
    string(REPLACE "	return 0;" "	numbers.show(7);\n	return 0;" text "${text}")
    file(WRITE "${WORK}/main.anti" "${text}")
    run("${antic}" -c -I own -o own/com/example/numbers.antl
        own/com/example/numbers.anti)
    if(status EQUAL 0)
        run("${antic}" --dev -I own -o own/numbers
            own/com/example/numbers.antl)
    endif()
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "the module did not compile:\n${out}${err}")
    endif()
    build(-I own "own/numbers${OBJECT}")
    program_expect(main COMMAND "${WORK}/main${EXE}"
                   OUT "first 4\nnumber 7\n")
elseif(CASE STREQUAL "unused")
    file(GLOB objects "${package}/std/anti/*${OBJECT}")
    if(objects)
        file(REMOVE ${objects})
    endif()
    file(WRITE "${WORK}/main.anti" "import anti.math;

fn main() -> int
{
	return math.abs(-3.0) as int - 3;
}
")
    build()
    program_expect(main COMMAND "${WORK}/main${EXE}" OUT "")
elseif(CASE STREQUAL "anti")
    file(GLOB objects "${package}/std/anti/*${OBJECT}")
    file(REMOVE ${objects})
    string(REPLACE "l[0]" "l[3]" source "${source}")
    file(WRITE "${WORK}/app/anti.toml" "[package]
name = \"com.example.app\"
version = \"0.1.0\"
")
    file(WRITE "${WORK}/app/src/com/example/app.anti" "${source}
tests
{
	fn reads_past_the_end()
	{
		let l = List<int> { };
		l.push(4);
		assert(l[3] == 4);
	}
}
")
    foreach(command run test)
        anti_run(status out err "${WORK}/app" ${command}
                 --runtime "${package}")
        if(status EQUAL 0)
            message(FATAL_ERROR "anti ${command} ended with 0:\n${out}${err}")
        endif()
        expect_trap("${out}${err}")
    endforeach()
else()
    message(FATAL_ERROR "no case ${CASE}")
endif()
