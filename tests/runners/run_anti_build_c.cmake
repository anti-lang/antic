# Drive `anti` over a project with C code of its own, the table [c] of its
# manifest [TOOL-17]. Run with cmake -P and these values:
#   ANTI     the anti executable
#   FAULTY   anti with the seam of src/rt/fault.h, or empty in a tree
#            without it
#   CASE     the case
#   RUNTIME  the runtime archive
#   CLANG    the pinned clang, the one C compiler that a case names
#   LLVM_AR  the pinned llvm-ar
#   HOST     the target name of this host
#   OTHER    a target name that is not this host's
#   GUIDE    the page of the guide on C
#   WORK     a directory this run writes into
#
# Each C source of a case holds a `#pragma message`, which clang prints
# when it compiles the file. So the output of anti says which files a build
# compiled, and that what the compiler prints reaches the user.
#
# The cases:
#   dev                   a program calls its C file, which calls an
#                         `export fn` of the program back
#   release               and so does a release build, with -g among the
#                         flags, whose debug information dsymutil reads
#   run                   and `anti run`, with the memory checks
#   test                  and a test of `anti test`
#   test_release          and one of `anti test --release`
#   lib_static            the archive of --lib static holds the object of the
#                         C file and the members of a given archive
#   lib_shared            --lib shared links them
#   unchanged             a build where nothing changed starts no process, in
#                         either mode
#   header_changed        a changed header compiles the file that includes it
#                         again, and no other, and the program follows
#   header_undone         and the old text of the header compiles it again
#   header_gone           a header that is gone compiles its file again
#   header_newer          a header with a later time than the compile gives an
#                         object without a key, so the next build compiles it
#   source_changed        a changed source is compiled again
#   deps_unreadable       a dep file that is empty compiles its file again
#   flags_changed         another flag compiles every file again
#   shadow_<how>          a new file compiles a source again when it stands
#                         where the compiler looks before the header that it
#                         took. <how> is the form of the flags: joined,
#                         separate, iquote, isystem, idirafter, long,
#                         after, prefix, long_prefix, sysroot, embed, or
#                         one that hands a flag on: preprocessor, xclang,
#                         xclang_joined and wp, or one where `-I` takes the
#                         word that hands a flag on: taken_linker,
#                         taken_clang and taken_preprocessor. The names from include to imacros_long are the
#                         flags of a file that the compiler reads first, and
#                         it looks for that in its own directory. The rest is
#                         quoted for the directory of the including file,
#                         nested for a header of a header, and own for a
#                         header of the compiler itself
#   shadow_unrelated      and a new file of another name compiles nothing
#   compiler_changed      and so does another file of the compiler
#   minimum               a [c] of a source and a compiler alone builds for the
#                         macOS that the program runs on, so the whole
#                         standard error is empty, in either mode
#   minimum_kept          MACOSX_DEPLOYMENT_TARGET of the user stays
#   minimum_changed       and another value of it compiles again
#   arch                  the table of the other macOS target that the guide
#                         shows gives the least version as well
#   database              `-MJ` writes a piece of compile_commands.json and is
#                         no flag of a dep file, in either form
#   linker_word           a word that `-Xlinker` hands on is none either
#   leading_dash          a source whose path starts with `-` is no flag
#   same_names            two util.c of two directories
#   object                an object of `objects`
#   archive               an archive of `objects`, through a symbolic link
#   object_changed        a changed object links the program again
#   target                a build for another target takes [c.<target>]
#   target_no_objects     whose empty list stands for no object
#   host_table            the table of the host replaces each key of [c]
#   no_compile            `anti check`, `anti doc` and `anti fmt` start no
#                         compiler
#   guide                 the example of the guide builds from an empty
#                         directory, with the pinned clang for `clang`
#   dependency            a path dependency with a [c] is refused before its
#                         compiler runs, by build, test and check

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/target-compile.cmake")

foreach(value ANTI CASE RUNTIME CLANG LLVM_AR HOST OTHER GUIDE WORK)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "${value} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
set(project "${WORK}/project")
set(tools --runtime "${RUNTIME}")
set(exe "")
if(HOST MATCHES "^windows-")
    set(exe ".exe")
endif()
antic_target_triple(triple "${HOST}")
set(package "[package]\nname = \"com.example.app\"\nversion = \"0.1.0\"\n")

# The program: main calls `twice` and `area` of C, and `area` calls `side`
# of the program.
set(app [[
//! A program that calls its C code.

import anti.c;
import anti.io;

extern fn twice(n: c.int) -> c.int;
extern fn area(n: c.int) -> c.int;

/// The side that C asks for.
export fn side(n: c.int) -> c.int
{
	return n + 1;
}

fn main() -> int
{
	io.println(f"twice {twice(4)}, area {area(2)}");
	return 0;
}

tests
{
	fn calls_c()
	{
		assert(twice(4) == 8);
		assert(area(2) == 9);
	}
}
]])
set(twice_c "#include \"twice.h\"\n#pragma message(\"compiled twice\")\nint twice(int n)\n{\n    return n * FACTOR;\n}\n")
set(area_c "#pragma message(\"compiled area\")\nint side(int n);\nint area(int n);\nint area(int n)\n{\n    return side(n) * side(n);\n}\n")
set(right "twice 8, area 9\n")

# The two C files with a [c] whose table is the text after it.
function(write_project)
    file(WRITE "${project}/anti.toml" "${package}\n${ARGN}")
    file(WRITE "${project}/src/com/example/app.anti" "${app}")
    file(WRITE "${project}/c/twice.h" "#define FACTOR 2\nint twice(int n);\n")
    file(WRITE "${project}/c/twice.c" "${twice_c}")
    file(WRITE "${project}/c/area.c" "${area_c}")
endfunction()
set(sources "sources = [\"c/twice.c\", \"c/area.c\"]\n")
set(flags "flags = [\"--target=${triple}\", \"-O1\", \"-g\"]\n")
set(table "[c]\n${sources}compiler = \"${CLANG}\"\n${flags}")

# Run anti in the project. It has to exit with status and to compile the
# files of COMPILED, and no other. RUN_OUT takes the standard output.
function(expect what status)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "COMPILED;ENV;ARGS")
    anti_run(code out err "${project}" ENV ${arg_ENV}
             COMMAND ${arg_ARGS} ${tools})
    if(NOT code STREQUAL status)
        message(FATAL_ERROR "${what}: anti exited with ${code}, expected "
                            "${status}\n${out}${err}")
    endif()
    # clang names the pragma in the line it prints of the source as well.
    string(REGEX MATCHALL "warning: compiled [a-z_]+" lines "${out}${err}")
    list(TRANSFORM lines REPLACE "warning: compiled " "")
    if(NOT "${lines}" STREQUAL "${arg_COMPILED}")
        message(FATAL_ERROR "${what}: anti compiled `${lines}`, expected "
                            "`${arg_COMPILED}`\n${out}${err}")
    endif()
    set(RUN_OUT "${out}" PARENT_SCOPE)
    set(RUN_ERR "${err}" PARENT_SCOPE)
endfunction()

# The program of mode prints text.
function(expect_program what mode text)
    execute_process(COMMAND "${project}/dist/${HOST}/${mode}/app${exe}"
                    RESULT_VARIABLE code OUTPUT_FILE "${WORK}/program.out"
                    ERROR_FILE "${WORK}/program.err")
    file(READ "${WORK}/program.out" bytes HEX)
    string(HEX "${text}" expected)
    file(READ "${WORK}/program.out" out)
    file(READ "${WORK}/program.err" err)
    if(NOT code STREQUAL "0" OR NOT bytes STREQUAL expected)
        message(FATAL_ERROR "${what}: the program exited with ${code} and "
                            "printed\n${out}${err}")
    endif()
endfunction()

# Compile text with the pinned clang to the object name of the project.
function(compile_object name text)
    file(WRITE "${WORK}/given.c" "${text}")
    get_filename_component(directory "${project}/${name}" DIRECTORY)
    file(MAKE_DIRECTORY "${directory}")
    execute_process(COMMAND "${CLANG}" "--target=${triple}" -c
                            "${WORK}/given.c" -o "${project}/${name}"
                    COMMAND_ERROR_IS_FATAL ANY)
endfunction()

if(CASE STREQUAL "dev")
    write_project("${table}")
    expect("a dev build" 0 COMPILED twice area ARGS build)
    expect_program("the dev program" dev "${right}")
elseif(CASE STREQUAL "release")
    write_project("${table}")
    expect("a release build" 0 COMPILED twice area ARGS build --release)
    expect_program("the release program" release "${right}")
elseif(CASE STREQUAL "run")
    write_project("${table}")
    expect("anti run" 0 COMPILED twice area ARGS run)
    if(NOT RUN_OUT STREQUAL right)
        message(FATAL_ERROR "anti run printed\n${RUN_OUT}")
    endif()
elseif(CASE STREQUAL "test" OR CASE STREQUAL "test_release")
    write_project("${table}")
    set(mode "")
    if(CASE STREQUAL "test_release")
        set(mode --release)
    endif()
    expect("anti test" 0 COMPILED twice area ARGS test ${mode})
    if(NOT RUN_OUT MATCHES "^ok com\\.example\\.app\\.calls_c\n")
        message(FATAL_ERROR "anti test printed\n${RUN_OUT}")
    endif()
    expect("a second run" 0 ARGS test ${mode})
elseif(CASE STREQUAL "lib_static" OR CASE STREQUAL "lib_shared")
    write_project("${table}objects = [\"lib/libgiven.a\"]\n")
    file(WRITE "${project}/src/com/example/app.anti" [[
//! A library for C over C code.

import anti.c;

extern fn twice(n: c.int) -> c.int;
extern fn given() -> c.int;

/// The side that C asks for.
export fn side(n: c.int) -> c.int
{
	return n + 1;
}

/// Four times n, and what the archive gives.
export fn four_times(n: c.int) -> c.int
{
	return twice(twice(n)) + given();
}
]])
    compile_object("lib/given.o" "int given(void);\nint given(void)\n{\n    return 5;\n}\n")
    execute_process(COMMAND "${LLVM_AR}" rcs "${project}/lib/libgiven.a"
                            "${project}/lib/given.o"
                    COMMAND_ERROR_IS_FATAL ANY)
    string(REPLACE "lib_" "" kind "${CASE}")
    expect("--lib ${kind}" 0 COMPILED twice area ARGS build --lib ${kind})
    if(kind STREQUAL "static")
        file(GLOB library "${project}/dist/${HOST}/dev/*.a"
             "${project}/dist/${HOST}/dev/*.lib")
        execute_process(COMMAND "${LLVM_AR}" t "${library}"
                        OUTPUT_VARIABLE members ENCODING NONE
                        COMMAND_ERROR_IS_FATAL ANY)
        foreach(member "twice-[0-9a-f]+\\.o" "area-[0-9a-f]+\\.o" "given\\.o")
            if(NOT members MATCHES "(^|\n)${member}")
                message(FATAL_ERROR "the library has no member ${member}:\n"
                                    "${members}")
            endif()
        endforeach()
        if(members MATCHES "libgiven")
            message(FATAL_ERROR "the library holds an archive:\n${members}")
        endif()
    endif()
elseif(CASE STREQUAL "unchanged")
    write_project("${table}")
    expect("the dev build" 0 COMPILED twice area ARGS build)
    expect("the release build" 0 COMPILED twice area ARGS build --release)
    if(NOT FAULTY)
        message("SKIP: this tree holds no anti with the seam of the faults")
        return()
    endif()
    # The first process that anti starts fails, so a build that ends well
    # starts none: no compiler and no linker.
    set(ANTI "${FAULTY}")
    foreach(mode "" --release)
        expect("an unchanged build ${mode}" 0 ENV ANTI_FAULT=run:1:ENOENT
               ARGS build ${mode})
    endforeach()
    expect_program("the dev program" dev "${right}")
elseif(CASE STREQUAL "header_changed" OR CASE STREQUAL "header_undone")
    write_project("${table}")
    expect("the first build" 0 COMPILED twice area ARGS build)
    file(WRITE "${project}/c/twice.h" "#define FACTOR 3\nint twice(int n);\n")
    expect("a changed header" 0 COMPILED twice ARGS build)
    expect_program("the changed program" dev "twice 12, area 9\n")
    if(CASE STREQUAL "header_undone")
        file(WRITE "${project}/c/twice.h"
             "#define FACTOR 2\nint twice(int n);\n")
        expect("the old header" 0 COMPILED twice ARGS build)
        expect_program("the first program" dev "${right}")
    endif()
elseif(CASE STREQUAL "header_gone")
    write_project("${table}")
    file(WRITE "${project}/c/twice.c" "#if __has_include(\"twice.h\")\n#include \"twice.h\"\n#endif\n#ifndef FACTOR\n#define FACTOR 5\n#endif\n#pragma message(\"compiled twice\")\nint twice(int n)\n{\n    return n * FACTOR;\n}\n")
    expect("the first build" 0 COMPILED twice area ARGS build)
    file(REMOVE "${project}/c/twice.h")
    expect("a header that is gone" 0 COMPILED twice ARGS build)
    expect_program("the program without it" dev "twice 20, area 9\n")
elseif(CASE STREQUAL "header_newer")
    if(CMAKE_HOST_WIN32)
        message("SKIP: touch sets the time")
        return()
    endif()
    write_project("${table}")
    execute_process(COMMAND touch -t 203801010000 "${project}/c/twice.h"
                    COMMAND_ERROR_IS_FATAL ANY)
    expect("the first build" 0 COMPILED twice area ARGS build)
    expect("the second build" 0 COMPILED twice ARGS build)
    expect_program("the program" dev "${right}")
elseif(CASE STREQUAL "source_changed")
    write_project("${table}")
    expect("the first build" 0 COMPILED twice area ARGS build)
    string(REPLACE "* side(n)" "+ side(n)" area_c "${area_c}")
    file(WRITE "${project}/c/area.c" "${area_c}")
    expect("a changed source" 0 COMPILED area ARGS build)
    expect_program("the changed program" dev "twice 8, area 6\n")
elseif(CASE STREQUAL "deps_unreadable")
    write_project("${table}")
    expect("the first build" 0 COMPILED twice area ARGS build)
    file(GLOB deps "${project}/build/${HOST}/dev/obj/c-files/area-*.d")
    list(LENGTH deps count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR "the dep files of area.c are `${deps}`")
    endif()
    file(WRITE "${deps}" "")
    expect("an empty dep file" 0 COMPILED area ARGS build)
elseif(CASE STREQUAL "flags_changed")
    write_project("${table}")
    expect("the first build" 0 COMPILED twice area ARGS build)
    string(REPLACE "-O1" "-O2" table "${table}")
    file(WRITE "${project}/anti.toml" "${package}\n${table}")
    expect("another flag" 0 COMPILED twice area ARGS build)
    expect("the second build" 0 ARGS build)
elseif(CASE MATCHES "^shadow_(.*)$")
    set(how "${CMAKE_MATCH_1}")
    set(include "<f.h>")
    set(found "inc2/f.h")
    set(new "inc1/f.h")
    set(again twice)
    set(given "\"-Iinc1\", \"-Iinc2\"")
    if(how STREQUAL "separate")
        set(given "\"-I\", \"inc1\", \"-I\", \"inc2/\"")
    elseif(how STREQUAL "iquote")
        set(include "\"f.h\"")
        set(given "\"-iquote\", \"inc1\", \"-iquoteinc2\"")
    elseif(how STREQUAL "isystem")
        set(given "\"-isystem\", \"inc1\", \"-isysteminc2\"")
    elseif(how STREQUAL "idirafter")
        set(given "\"-idirafter\", \"inc1\", \"-idirafterinc2\"")
    elseif(how STREQUAL "long")
        set(given "\"--include-directory\", \"inc1\", \"--include-directory=inc2\"")
    elseif(how STREQUAL "after")
        set(given "\"--include-directory-after\", \"inc1\", \"--include-directory-after=inc2\"")
    elseif(how STREQUAL "prefix")
        set(given "\"-iprefix\", \"in\", \"-iwithprefixbefore\", \"c1\", \"-iwithprefixc2\"")
    elseif(how STREQUAL "long_prefix")
        set(given "\"--include-prefix=in\", \"--include-with-prefix-before=c1\", \"--include-with-prefix-after\", \"c1\", \"--include-with-prefix=c2\"")
    elseif(how STREQUAL "sysroot")
        set(given "\"-iwithsysroot\", \"inc1\", \"-iwithsysrootinc2\"")
    elseif(how STREQUAL "preprocessor")
        set(given "\"-Xpreprocessor\", \"-isystem\", \"-Xpreprocessor\", \"inc1\", \"-Xpreprocessor\", \"-isysteminc2\"")
    elseif(how STREQUAL "xclang")
        set(given "\"-Xclang\", \"-internal-isystem\", \"-Xclang\", \"inc1\", \"-idirafterinc2\"")
    elseif(how STREQUAL "xclang_joined")
        set(given "\"-Xclang=-c-isystem\", \"-Xclang=inc1\", \"-idirafterinc2\"")
    elseif(how MATCHES "^taken_(.*)$")
        # `-I` takes the word that hands the next one on, so that one is a
        # flag of its own.
        set(given "\"-I\", \"-X${CMAKE_MATCH_1}\", \"-Iinc1\", \"-Iinc2\"")
    elseif(how STREQUAL "wp")
        set(given "\"-Wp,-isystem,inc1,-DX,-isysteminc2\"")
    elseif(how MATCHES "^(include|imacros)(_long|_long_apart)?$")
        set(include "<stdbool.h>")
        set(new "f.h")
        set(again twice area)
        set(flag "-${CMAKE_MATCH_1}")
        if(CMAKE_MATCH_2 STREQUAL "_long")
            set(given "\"-${flag}=f.h\", \"-Iinc2\"")
        elseif(CMAKE_MATCH_2 STREQUAL "_long_apart")
            set(given "\"-${flag}\", \"f.h\", \"-Iinc2\"")
        else()
            set(given "\"${flag}\", \"f.h\", \"-Iinc2\"")
        endif()
    elseif(how STREQUAL "quoted")
        set(include "\"f.h\"")
        set(new "c/f.h")
    elseif(how STREQUAL "nested")
        # The header h/g.h finds sub/f.h through -I, and h/ comes before.
        set(include "\"../h/g.h\"")
        file(WRITE "${project}/h/g.h" "#include \"sub/f.h\"\n")
        set(found "inc2/sub/f.h")
        set(new "h/sub/f.h")
    elseif(how STREQUAL "own")
        set(include "<stdbool.h>")
        set(found "")
        set(new "inc1/stdbool.h")
    endif()
    write_project("[c]\n${sources}compiler = \"${CLANG}\"\nflags = [\"--target=${triple}\", ${given}]\n")
    file(MAKE_DIRECTORY "${project}/inc1" "${project}/inc2")
    file(WRITE "${project}/c/twice.c" "#include ${include}\n#ifndef FACTOR\n#define FACTOR 2\n#endif\n#pragma message(\"compiled twice\")\nint twice(int n);\nint twice(int n)\n{\n    return n * FACTOR;\n}\n")
    set(text "#define FACTOR ")
    if(how STREQUAL "embed")
        # The number of the bytes is the factor.
        set(found "inc2/f.bin")
        set(new "inc1/f.bin")
        set(text "12345678")
        file(WRITE "${project}/anti.toml" "${package}\n[c]\n${sources}compiler = \"${CLANG}\"\nflags = [\"--target=${triple}\", \"-std=c23\", \"--embed-dir=inc1\", \"--embed-dir=inc2\"]\n")
        file(WRITE "${project}/c/twice.c" "#pragma message(\"compiled twice\")\nstatic const char bytes[] = {\n#embed <f.bin>\n};\nint twice(int n);\nint twice(int n)\n{\n    return n * ((int)sizeof bytes - 8);\n}\n")
    endif()
    if(NOT found STREQUAL "")
        file(WRITE "${project}/${found}" "${text}2\n")
    endif()
    if(how STREQUAL "embed")
        string(APPEND text "9")
    endif()
    expect("the first build" 0 COMPILED twice area ARGS build)
    expect_program("the first program" dev "${right}")
    if(how STREQUAL "unrelated")
        file(WRITE "${project}/inc1/g.h" "#define FACTOR 3\n")
        expect("a file of another name" 0 ARGS build)
        return()
    endif()
    file(WRITE "${project}/${new}" "${text}3\n")
    expect("a header before the one it took" 0 COMPILED ${again} ARGS build)
    expect_program("the changed program" dev "twice 12, area 9\n")
    # A header with a time of now may give no key, so its time goes back.
    if(NOT CMAKE_HOST_WIN32)
        execute_process(COMMAND touch -t 200001010000 "${project}/${new}"
                        COMMAND_ERROR_IS_FATAL ANY)
        anti_run(code out err "${project}" COMMAND build ${tools})
        expect("nothing changed" 0 ARGS build)
    endif()
elseif(CASE MATCHES "^(database|linker_word)$")
    if(CASE STREQUAL "database")
        set(given "\"-MJ\", \"apart.json\", \"-MJjoined.json\"")
    else()
        set(given "\"-Xlinker\", \"-Map\"")
    endif()
    write_project("[c]\n${sources}compiler = \"${CLANG}\"\nflags = [\"--target=${triple}\", ${given}]\n")
    expect("the first build" 0 COMPILED twice area ARGS build)
    if(CASE STREQUAL "database" AND NOT EXISTS "${project}/joined.json")
        message(FATAL_ERROR "the compiler wrote no joined.json")
    endif()
    expect("nothing changed" 0 ARGS build)
elseif(CASE STREQUAL "leading_dash")
    write_project("[c]\nsources = [\"-twice.c\", \"c/area.c\"]\ncompiler = \"${CLANG}\"\n${flags}")
    string(REPLACE "twice.h" "c/twice.h" twice_c "${twice_c}")
    file(WRITE "${project}/-twice.c" "${twice_c}")
    expect("a source with a dash" 0 COMPILED twice area ARGS build)
    expect_program("the program" dev "${right}")
    expect("nothing changed" 0 ARGS build)
elseif(CASE STREQUAL "arch")
    if(NOT HOST MATCHES "^macos-")
        message("SKIP: -arch is a flag of macOS")
        return()
    endif()
    set(other macos-x86_64)
    set(arch x86_64)
    if(HOST STREQUAL "macos-x86_64")
        set(other macos-arm64)
        set(arch arm64)
    endif()
    write_project("[c]\n${sources}compiler = \"${CLANG}\"\n\n[c.${other}]\ncompiler = \"${CLANG}\"\nflags = [\"-arch\", \"${arch}\"]\n")
    file(WRITE "${project}/c/twice.h" "#define FACTOR 2\n#if __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ != 110000\n#error another least version\n#endif\nint twice(int n);\n")
    expect("the other target" 0 COMPILED twice area
           ENV --unset=MACOSX_DEPLOYMENT_TARGET ARGS build --target ${other})
    if(RUN_ERR MATCHES "ld64")
        message(FATAL_ERROR "the linker printed\n${RUN_ERR}")
    endif()
elseif(CASE STREQUAL "compiler_changed")
    if(CMAKE_HOST_WIN32)
        message("SKIP: the compiler of this case is a script of sh")
        return()
    endif()
    # A path of the manifest starts from the project.
    string(REPLACE "${CLANG}" "tools/cc" table "${table}")
    write_project("${table}")
    foreach(run 1 2)
        file(WRITE "${project}/tools/cc"
             "#!/bin/sh\n# Release ${run}.\nexec '${CLANG}' \"$@\"\n")
        file(CHMOD "${project}/tools/cc"
             PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
        expect("release ${run} of the compiler" 0 COMPILED twice area
               ARGS build)
        expect("the build after it" 0 ARGS build)
    endforeach()
elseif(CASE MATCHES "^minimum")
    if(NOT HOST MATCHES "^macos-")
        message("SKIP: the least version is one of macOS")
        return()
    endif()
    # The least version stands in tools/target-compile.cmake as well, whose
    # triple ends in it.
    string(REGEX MATCH "[0-9.]+$" least "${triple}")
    string(REGEX REPLACE "\\..*" "" least "${least}")
    write_project("[c]\nsources = [\"c/least.c\"]\ncompiler = \"${CLANG}\"\n")
    file(WRITE "${project}/src/com/example/app.anti" [[
//! A program that prints the least macOS that its C code was built for.

import anti.c;
import anti.io;

extern fn least() -> c.int;

fn main() -> int
{
	io.println(f"least {least() / 10000}");
	return 0;
}
]])
    file(WRITE "${project}/c/least.c" "int least(void);\nint least(void)\n{\n    return __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__;\n}\n")
    set(name MACOSX_DEPLOYMENT_TARGET)
    if(CASE STREQUAL "minimum")
        foreach(mode dev release)
            set(option "")
            if(mode STREQUAL "release")
                set(option --release)
            endif()
            expect("a ${mode} build" 0 ENV --unset=${name}
                   ARGS build ${option})
            if(NOT RUN_ERR STREQUAL "")
                message(FATAL_ERROR "a ${mode} build printed\n${RUN_ERR}")
            endif()
            expect_program("the ${mode} program" ${mode} "least ${least}\n")
        endforeach()
    elseif(CASE STREQUAL "minimum_kept")
        expect("the variable of the user" 0 ENV ${name}=13.0 ARGS build)
        expect_program("the program" dev "least 13\n")
    else()
        expect("no variable" 0 ENV --unset=${name} ARGS build)
        expect_program("the first program" dev "least ${least}\n")
        expect("the variable of the user" 0 ENV ${name}=13.0 ARGS build)
        expect_program("the second program" dev "least 13\n")
        expect("no variable again" 0 ENV --unset=${name} ARGS build)
        expect_program("the third program" dev "least ${least}\n")
    endif()
elseif(CASE STREQUAL "same_names")
    write_project("[c]\nsources = [\"a/util.c\", \"b/util.c\"]\ncompiler = \"${CLANG}\"\n${flags}")
    file(WRITE "${project}/a/util.c" "#include \"../c/twice.h\"\n${twice_c}")
    file(WRITE "${project}/b/util.c" "${area_c}")
    file(COPY "${project}/c/twice.h" DESTINATION "${project}/a")
    expect("two files of one name" 0 COMPILED twice area ARGS build)
    expect_program("the program" dev "${right}")
elseif(CASE MATCHES "^(object|archive|object_changed)$")
    set(given "int side(int n);\nint area(int n);\nint area(int n)\n{\n    return side(n) * side(n);\n}\n")
    set(name "lib/area.o")
    if(CASE STREQUAL "archive")
        set(name "lib/libarea.a")
    endif()
    write_project("[c]\nsources = [\"c/twice.c\"]\nobjects = [\"${name}\"]\ncompiler = \"${CLANG}\"\n${flags}")
    compile_object("lib/area.o" "${given}")
    if(CASE STREQUAL "archive")
        execute_process(COMMAND "${LLVM_AR}" rcs
                                "${project}/lib/libarea.1.a"
                                "${project}/lib/area.o"
                        COMMAND_ERROR_IS_FATAL ANY)
        if(CMAKE_HOST_WIN32)
            file(COPY_FILE "${project}/lib/libarea.1.a" "${project}/${name}")
        else()
            file(CREATE_LINK libarea.1.a "${project}/${name}" SYMBOLIC)
        endif()
    endif()
    expect("a given file" 0 COMPILED twice ARGS build)
    expect_program("the program" dev "${right}")
    if(CASE STREQUAL "object_changed")
        string(REPLACE "* side(n)" "+ side(n)" given "${given}")
        compile_object("lib/area.o" "${given}")
        expect("a changed object" 0 ARGS build)
        expect_program("the changed program" dev "twice 8, area 6\n")
    endif()
elseif(CASE STREQUAL "target" OR CASE STREQUAL "target_no_objects")
    if(NOT EXISTS "${RUNTIME}/sysroot/${OTHER}")
        message("SKIP: the runtime archive has no sysroot for ${OTHER}")
        return()
    endif()
    antic_target_triple(other_triple "${OTHER}")
    set(given "")
    if(CASE STREQUAL "target_no_objects")
        # The object defines what area.c defines, and only the build for
        # the host fails for it.
        set(given "objects = []\n")
        string(REPLACE "[c]\n" "[c]\nobjects = [\"lib/area.o\"]\n" table
               "${table}")
    endif()
    write_project("${table}\n[c.${OTHER}]\ncompiler = \"${CLANG}\"\nflags = [\"--target=${other_triple}\", \"-g\"]\n${given}")
    compile_object("lib/area.o" "${area_c}")
    foreach(mode "" --release)
        expect("a build for ${OTHER} ${mode}" 0 COMPILED twice area
               ARGS build --target ${OTHER} ${mode})
    endforeach()
elseif(CASE STREQUAL "host_table")
    # No program has the name of [c], and clang refuses its flags.
    write_project("[c]\n${sources}compiler = \"no-such-compiler\"\nobjects = [\"lib/missing.o\"]\nflags = [\"-DFACTOR=1\", \"--no-such-flag\"]\n\n[c.${HOST}]\ncompiler = \"${CLANG}\"\nobjects = []\n${flags}")
    expect("the table of the host" 0 COMPILED twice area ARGS build)
    expect_program("the program" dev "${right}")
elseif(CASE STREQUAL "no_compile")
    write_project("[c]\n${sources}compiler = \"no-such-compiler\"\n")
    # The three end well, and `anti build` would not.
    execute_process(COMMAND "${ANTI}" fmt --check
                    WORKING_DIRECTORY "${project}" RESULT_VARIABLE code
                    ERROR_VARIABLE err OUTPUT_VARIABLE out ENCODING NONE)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "anti fmt exited with ${code}\n${out}${err}")
    endif()
    expect("anti check" 0 ARGS check)
    expect("anti doc" 0 ARGS doc)
    expect("anti build" 1 ARGS build)
elseif(CASE STREQUAL "guide")
    # The page names each file before the block that holds it. The files, the
    # command and what it prints are those of the section "C code of your own
    # project".
    file(READ "${GUIDE}" page)
    string(FIND "${page}" "\n## C code of your own project\n" start)
    if(start EQUAL -1)
        message(FATAL_ERROR "${GUIDE} has no section on C code")
    endif()
    string(SUBSTRING "${page}" ${start} -1 page)
    foreach(name anti.toml c/soften.h c/soften.c src/com/example/photo.anti)
        string(FIND "${page}" "`${name}`" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "the section names no `${name}`")
        endif()
        string(SUBSTRING "${page}" ${at} -1 rest)
        string(FIND "${rest}" "\n```" fence)
        math(EXPR fence "${fence} + 4")
        string(SUBSTRING "${rest}" ${fence} -1 rest)
        string(FIND "${rest}" "\n" line)
        math(EXPR line "${line} + 1")
        string(SUBSTRING "${rest}" ${line} -1 rest)
        string(FIND "${rest}" "\n```" fence)
        math(EXPR fence "${fence} + 1")
        string(SUBSTRING "${rest}" 0 ${fence} text)
        if(name STREQUAL "anti.toml")
            string(REPLACE "compiler = \"clang\"" "compiler = \"${CLANG}\""
                   text "${text}")
        endif()
        file(WRITE "${project}/${name}" "${text}")
    endforeach()
    if(NOT page MATCHES "`anti run` prints `([^`]+)`")
        message(FATAL_ERROR "the section says not what `anti run` prints")
    endif()
    set(printed "${CMAKE_MATCH_1}\n")
    expect("anti run" 0 ARGS run)
    if(NOT RUN_OUT STREQUAL printed)
        message(FATAL_ERROR "the example printed\n${RUN_OUT}${RUN_ERR}")
    endif()
elseif(CASE STREQUAL "dependency")
    if(CMAKE_HOST_WIN32)
        message("SKIP: the compiler of this case is a script of sh")
        return()
    endif()
    write_project("\n[dependencies]\n\"com.example.geo\" = { path = \"../geo\" }\n")
    file(WRITE "${project}/src/com/example/app.anti" "//! A program.\n\nfn main() -> int\n{\n\treturn 0;\n}\n")
    # The compiler of the dependency would leave a file.
    file(WRITE "${WORK}/geo/cc" "#!/bin/sh\ntouch '${WORK}/ran'\n")
    file(CHMOD "${WORK}/geo/cc" PERMISSIONS OWNER_READ OWNER_WRITE
         OWNER_EXECUTE)
    file(WRITE "${WORK}/geo/anti.toml" "[package]\nname = \"com.example.geo\"\nversion = \"0.1.0\"\n\n[c]\nsources = [\"geo.c\"]\ncompiler = \"${WORK}/geo/cc\"\n")
    file(WRITE "${WORK}/geo/geo.c" "int geo;\n")
    file(WRITE "${WORK}/geo/src/com/example/geo.anti" "//! A library.\n\n/// One.\npub fn one() -> int\n{\n\treturn 1;\n}\n")
    foreach(command build test check)
        expect("anti ${command}" 1 ARGS ${command})
        if(NOT RUN_ERR MATCHES "the dependency com\\.example\\.geo has a \\[c\\] table")
            message(FATAL_ERROR "anti ${command} printed\n${RUN_ERR}")
        endif()
    endforeach()
    if(EXISTS "${WORK}/ran")
        message(FATAL_ERROR "the compiler of the dependency ran")
    endif()
else()
    message(FATAL_ERROR "no case ${CASE}")
endif()
