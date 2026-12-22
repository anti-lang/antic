# Options of antic that the driver reads together, each beside the run
# without it. Run with cmake -P and these values:
#   ANTIC     the antic executable
#   CASE      the case to run, one of the list below
#   RUNTIME   the runtime archive
#   LLVM_AR   the archiver
#   READOBJ   llvm-readobj of the pinned release
#   OBJDUMP   llvm-objdump of the pinned release
#   SOURCES   tests/, which holds programs/, traps/ and errors/
#   TARGET    the target of the case target_cpu
#   EXE       the suffix of a program of this host
#   WORK      a directory this run writes into
#
# The cases:
#   target_cpu            --cpu with --target TARGET: each level of the
#                         architecture gives its attributes, the target
#                         alone gives its default level, and a level of the
#                         other architecture is refused
#   strict_library        --warnings-as-errors beside -c
#   strict_front_end      --warnings-as-errors beside --front-end
#   strict_dev            --warnings-as-errors beside --dev
#   output_assembly       -o beside -S
#   output_library        -o beside -c
#   output_program        -o of a program
#   keep_llvm             --keep-llvm of a program
#   output_static         -o beside --lib static, for Linux and Windows:
#                         the name of the archive without it, and a name
#                         without a directory
#   output_shared         -o beside --lib shared, for the targets this
#                         host links: the name of the library without it
#   output_dev_library    -o beside --dev with a library file as the input,
#                         and the library file of a module with main,
#                         whose dev build writes its object and links no
#                         program
#   output_native_library -o with the separators of the host, `\` on
#                         Windows: every file of a static library, of a
#                         Linux library and of a Windows DLL stands in the directory of the output
#   linker_lld            --linker lld beside the default
#   framework_static      --framework beside --lib static for macOS: the
#                         line that links a C program names the framework
#                         after the runtime
#   windows_library_reproducible
#                         two links of one Windows library write the same
#                         bytes
#
# DESIGN: a case reads the LLVM text of --dump-llvm where the option
# decides what the back end writes, so no case needs opt, llc and a link
# to show an option of the front half. The cases that name a file of the
# link build one.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../../tools/host.cmake")

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

foreach(value ANTIC CASE RUNTIME SOURCES WORK)
    if(NOT DEFINED ${value})
        message(FATAL_ERROR "${value} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# Run antic in WORK and give its status and its two outputs.
function(antic out_status out_stdout out_stderr)
    antic_run(status out err IN "${WORK}" COMMAND ${ARGN})
    set(${out_status} "${status}" PARENT_SCOPE)
    set(${out_stdout} "${out}" PARENT_SCOPE)
    set(${out_stderr} "${err}" PARENT_SCOPE)
endfunction()

# Run antic in WORK, stop unless it ends with 0 and writes no message, and
# give its standard output.
function(antic_output out)
    antic(status text err ${ARGN})
    if(NOT status STREQUAL "0" OR NOT err STREQUAL "")
        string(REPLACE ";" " " line "${ARGN}")
        message(FATAL_ERROR "antic ${line} ended with ${status}\n${err}")
    endif()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(holds text needle what)
    string(FIND "${text}" "${needle}" at)
    if(at LESS 0)
        message(FATAL_ERROR "${what} holds no `${needle}`:\n${text}")
    endif()
endfunction()

function(lacks text needle what)
    string(FIND "${text}" "${needle}" at)
    if(NOT at LESS 0)
        message(FATAL_ERROR "${what} holds `${needle}`:\n${text}")
    endif()
endfunction()

# The files of a directory, sorted, as one text with a space between them.
function(files_of directory out)
    file(GLOB found RELATIVE "${directory}" "${directory}/*")
    list(SORT found)
    list(JOIN found " " line)
    set(${out} "${line}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "target_cpu")
    set(source "${SOURCES}/programs/return42.anti")
    antic_output(levels --print-cpu-levels)
    antic_output(attributes --print-llvm-targets)
    if(NOT levels MATCHES "(^|\n)default ${TARGET} ([^ \n]+)\n")
        message(FATAL_ERROR "--print-cpu-levels names no default level of "
                            "${TARGET}:\n${levels}")
    endif()
    set(default_level "${CMAKE_MATCH_2}")
    if("${TARGET}" MATCHES "arm64$")
        set(arch arm64)
    else()
        set(arch x86_64)
    endif()
    string(REGEX MATCHALL "level [^ \n]+ [^ \n]+ [^ \n]+ [^ \n]+ [^ \n]+\n"
           rows "${attributes}")
    set(taken 0)
    set(refused 0)
    foreach(row IN LISTS rows)
        string(REGEX MATCH "^level ([^ ]+) ([^ ]+) [^ ]+ ([^ ]+) ([^ \n]+)\n$"
               whole "${row}")
        set(level "${CMAKE_MATCH_1}")
        set(level_arch "${CMAKE_MATCH_2}")
        set(cpu "${CMAKE_MATCH_3}")
        set(features "${CMAKE_MATCH_4}")
        antic(status text err --runtime "${RUNTIME}" --target ${TARGET}
              --cpu ${level} --dump-llvm "${source}")
        if(NOT level_arch STREQUAL arch)
            if(NOT status STREQUAL "2" OR NOT text STREQUAL "" OR NOT err
               STREQUAL "antic: ${level} is no processor level of ${TARGET}\n")
                message(FATAL_ERROR "--target ${TARGET} --cpu ${level} "
                                    "ended with ${status}\n${text}${err}")
            endif()
            math(EXPR refused "${refused} + 1")
            continue()
        endif()
        if(NOT status STREQUAL "0" OR NOT err STREQUAL "")
            message(FATAL_ERROR "--target ${TARGET} --cpu ${level} ended "
                                "with ${status}\n${err}")
        endif()
        holds("${text}"
              "\"target-cpu\"=\"${cpu}\" \"target-features\"=\"${features}\""
              "the LLVM text of --target ${TARGET} --cpu ${level}")
        if(level STREQUAL default_level)
            antic_output(plain --runtime "${RUNTIME}" --target ${TARGET}
                         --dump-llvm "${source}")
            if(NOT plain STREQUAL text)
                message(FATAL_ERROR "--target ${TARGET} alone and with "
                                    "--cpu ${level}, its default level, "
                                    "write different LLVM text")
            endif()
        endif()
        math(EXPR taken "${taken} + 1")
    endforeach()
    if(NOT taken EQUAL 3 OR NOT refused EQUAL 3)
        message(FATAL_ERROR "${TARGET} took ${taken} levels and refused "
                            "${refused}, and the test expects three of each")
    endif()
    return()
endif()

# A program with a warning under the options of one build, without
# --warnings-as-errors and with it. The build is not a release build, so
# it warns and goes on, and the option makes the same line an error.
function(strict)
    file(COPY "${SOURCES}/errors/never_fails.anti" DESTINATION "${WORK}")
    set(line "never_fails.anti:3:21: KIND: `close_it` may fail and never does [never-fails]\n")
    string(REPLACE "KIND" "warning" as_warning "${line}")
    string(REPLACE "KIND" "error" as_error "${line}")
    antic(status out err --runtime "${RUNTIME}" ${ARGN} never_fails.anti)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "the build without the option ended with "
                            "${status}\n${out}${err}")
    endif()
    holds("${err}" "${as_warning}" "the build without the option")
    antic(status out err --runtime "${RUNTIME}" ${ARGN} --warnings-as-errors
          never_fails.anti)
    if(NOT status STREQUAL "1")
        message(FATAL_ERROR "the build with --warnings-as-errors ended "
                            "with ${status}, and the test expects 1\n"
                            "${out}${err}")
    endif()
    holds("${err}" "${as_error}" "the build with --warnings-as-errors")
    lacks("${err}" "warning:" "the build with --warnings-as-errors")
endfunction()

if(CASE STREQUAL "strict_library")
    strict(-c -o "${WORK}/never_fails.antl")
    return()
endif()

if(CASE STREQUAL "strict_front_end")
    strict(--front-end)
    return()
endif()

if(CASE STREQUAL "strict_dev")
    strict(--dev -S -o "${WORK}/never_fails.s")
    return()
endif()

set(library_source "${SOURCES}/errors/modules_library_options.anti")
set(tools --runtime "${RUNTIME}" --llvm-ar "${LLVM_AR}")

# A framework is a library of the system, which no archive holds, so the
# line of a static library names it as the link of a program does, T446
# of docs/audit/tests-findings.md.
if(CASE STREQUAL "framework_static")
    antic_output(plain_said --lib static --target macos-arm64 ${tools}
                 -o "${WORK}/plain.a" "${library_source}")
    antic_output(framework_said --lib static --target macos-arm64
                 --framework CoreFoundation ${tools}
                 -o "${WORK}/framework.a" "${library_source}")
    lacks("${plain_said}" "-framework" "the line without --framework")
    holds("${framework_said}" "libanti_rt.a -framework CoreFoundation\n"
          "the line of --framework")
    return()
endif()

# A build of return42.anti twice, each in a directory of its own that
# holds the source: without -o in `plain` and with -o <file> in `option`.
# The two directories then hold what each build wrote beside the source.
# Each build ends with 0, prints nothing on its standard output and the
# text of said on its standard error.
function(output_beside_source named said)
    foreach(copy plain option)
        file(MAKE_DIRECTORY "${WORK}/${copy}" "${WORK}/out")
        file(COPY "${SOURCES}/programs/return42.anti"
             DESTINATION "${WORK}/${copy}")
    endforeach()
    foreach(copy plain option)
        set(output "")
        if(copy STREQUAL "option")
            set(output -o "${WORK}/out/${named}")
        endif()
        antic_run(status out err IN "${WORK}/${copy}"
                  COMMAND --runtime "${RUNTIME}" ${ARGN} ${output}
                          return42.anti)
        if(NOT status EQUAL 0 OR NOT out STREQUAL "")
            message(FATAL_ERROR "the build in ${copy} ended with ${status}\n"
                                "${out}${err}")
        endif()
        expect_same_text("the standard error of the build in ${copy}"
                         "${said}" "${err}")
    endforeach()
    files_of("${WORK}/plain" plain)
    files_of("${WORK}/option" option)
    files_of("${WORK}/out" out)
    set(plain "${plain}" PARENT_SCOPE)
    set(option "${option}" PARENT_SCOPE)
    set(out "${out}" PARENT_SCOPE)
endfunction()

function(expect_files what found expected)
    if(NOT found STREQUAL expected)
        message(FATAL_ERROR "${what} holds `${found}`, and the test expects "
                            "`${expected}`")
    endif()
endfunction()

if(CASE STREQUAL "output_assembly")
    output_beside_source(named.s "" -S)
    expect_files("the directory of the build without -o" "${plain}"
                 "return42.anti return42.s")
    expect_files("the directory of the build with -o" "${option}"
                 "return42.anti")
    expect_files("the directory -o names" "${out}" "named.s")
    return()
endif()

if(CASE STREQUAL "output_library")
    # A library file of a module whose path has one segment gets the
    # warning that such a path is for a program's own files.
    string(CONCAT said "return42.anti:1:1: warning: the module path "
                       "`return42` has one segment, which is for a program's "
                       "own files [single-segment-path]\n")
    output_beside_source(named.antl "${said}" -c)
    expect_files("the directory of the build without -o" "${plain}"
                 "return42.anti return42.antl")
    expect_files("the directory of the build with -o" "${option}"
                 "return42.anti")
    expect_files("the directory -o names" "${out}" "named.antl")
    return()
endif()

if(CASE STREQUAL "output_program")
    output_beside_source(named${EXE} "" --lto none)
    foreach(name plain option out)
        # The object of the program stays beside it, under a name of the
        # host.
        string(REGEX REPLACE "[^ ]+\\.(o|obj|pdb|lib|exp)( |$)" "" ${name}
               "${${name}}")
        string(STRIP "${${name}}" ${name})
    endforeach()
    # files_of sorts the names, and `.exe` sorts after `.anti`.
    set(expected "return42${EXE};return42.anti")
    list(SORT expected)
    list(JOIN expected " " expected)
    expect_files("the directory of the build without -o" "${plain}"
                 "${expected}")
    expect_files("the directory of the build with -o" "${option}"
                 "return42.anti")
    expect_files("the directory -o names" "${out}" "named${EXE}")
    return()
endif()

if(CASE STREQUAL "keep_llvm")
    foreach(copy plain option)
        file(MAKE_DIRECTORY "${WORK}/${copy}")
    endforeach()
    set(source "${SOURCES}/programs/return42.anti")
    antic_output(said ${tools} -o "${WORK}/plain/program${EXE}" "${source}")
    antic_output(said ${tools} --keep-llvm
                 -o "${WORK}/option/program${EXE}" "${source}")
    file(GLOB plain "${WORK}/plain/*.ll")
    file(GLOB option RELATIVE "${WORK}/option" "${WORK}/option/*.ll")
    if(NOT plain STREQUAL "")
        message(FATAL_ERROR "the build without --keep-llvm left ${plain}")
    endif()
    if(NOT option STREQUAL "program${EXE}.ll")
        message(FATAL_ERROR "--keep-llvm left `${option}`, and the test "
                            "expects program${EXE}.ll")
    endif()
    file(READ "${WORK}/option/program${EXE}.ll" text)
    holds("${text}" "target triple = " "the file --keep-llvm left")
    return()
endif()

# The library of the cases below, in a directory of its own under WORK.
# antic runs in that directory and names the source without a directory.
function(library_in directory)
    file(MAKE_DIRECTORY "${WORK}/${directory}")
    file(COPY_FILE "${library_source}" "${WORK}/${directory}/named.anti")
endfunction()

# Run antic in a directory under WORK. It must end with 0 and write no
# message. A library prints how to link it on the standard output.
function(antic_in directory)
    antic_build(IN "${WORK}/${directory}" OUTPUT printed
                COMMAND ${tools} ${ARGN})
endfunction()

# Stop unless the directory under WORK holds the file.
function(wrote directory file)
    if(NOT EXISTS "${WORK}/${directory}/${file}")
        files_of("${WORK}/${directory}" found)
        message(FATAL_ERROR "${directory} holds no ${file}: ${found}")
    endif()
endfunction()

if(CASE STREQUAL "output_static")
    foreach(pair "linux-x86_64|libnamed.a" "windows-x86_64|named.lib")
        string(REPLACE "|" ";" pair "${pair}")
        list(GET pair 0 target)
        list(GET pair 1 archive)
        library_in(plain-${target})
        library_in(option-${target})
        antic_in(plain-${target} --lib static --target ${target} named.anti)
        antic_in(option-${target} --lib static --target ${target} -o other.a
                 named.anti)
        wrote(plain-${target} ${archive})
        wrote(option-${target} other.a)
        if(EXISTS "${WORK}/option-${target}/${archive}")
            message(FATAL_ERROR "-o other.a left ${archive} for ${target}")
        endif()
    endforeach()
    return()
endif()

if(CASE STREQUAL "output_shared")
    set(pairs "")
    if(EXISTS "${RUNTIME}/sysroot/linux-x86_64")
        list(APPEND pairs "linux-x86_64|libnamed.so")
    endif()
    if(EXISTS "${RUNTIME}/sysroot/windows-x86_64")
        list(APPEND pairs "windows-x86_64|named.dll")
    endif()
    if(CMAKE_HOST_APPLE)
        list(APPEND pairs "macos-arm64|libnamed.dylib")
    endif()
    if(pairs STREQUAL "")
        message(FATAL_ERROR "this host links a shared library of no target")
    endif()
    foreach(pair IN LISTS pairs)
        string(REPLACE "|" ";" pair "${pair}")
        list(GET pair 0 target)
        list(GET pair 1 shared)
        library_in(plain-${target})
        library_in(option-${target})
        antic_in(plain-${target} --lib shared --target ${target} named.anti)
        antic_in(option-${target} --lib shared --target ${target}
                 -o other.so named.anti)
        wrote(plain-${target} ${shared})
        wrote(option-${target} other.so)
        if(EXISTS "${WORK}/option-${target}/${shared}")
            message(FATAL_ERROR "-o other.so left ${shared} for ${target}")
        endif()
    endforeach()
    return()
endif()

# R152 of "Rules of 2026-10-13" in docs/decisions.md: two links of one
# Windows library in one directory, a second apart, write the same DLL and
# the same import library.
if(CASE STREQUAL "windows_library_reproducible")
    library_in(twice)
    antic_in(twice --lib shared --target windows-x86_64 named.anti)
    foreach(file named.dll named.lib)
        file(SHA256 "${WORK}/twice/${file}" first_${file})
    endforeach()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
    antic_in(twice --lib shared --target windows-x86_64 named.anti)
    foreach(file named.dll named.lib)
        file(SHA256 "${WORK}/twice/${file}" second)
        if(NOT second STREQUAL first_${file})
            message(FATAL_ERROR "two links of one input wrote two ${file}")
        endif()
    endforeach()
    return()
endif()

if(CASE STREQUAL "output_dev_library")
    foreach(copy plain option)
        library_in(${copy})
        # The module path of named.anti has one segment, which a library
        # file warns of.
        antic_run(status out err IN "${WORK}/${copy}"
                  COMMAND ${tools} -c named.anti)
        string(CONCAT said "named.anti:1:1: warning: the module path `named` "
                           "has one segment, which is for a program's own "
                           "files [single-segment-path]\n")
        if(NOT status EQUAL 0 OR NOT out STREQUAL "")
            message(FATAL_ERROR "antic -c ended with ${status}\n${out}${err}")
        endif()
        expect_same_text("the standard error of antic -c" "${said}" "${err}")
        file(REMOVE "${WORK}/${copy}/named.anti")
    endforeach()
    antic_in(plain --dev named.antl)
    antic_in(option --dev -o other named.antl)
    files_of("${WORK}/plain" plain)
    files_of("${WORK}/option" option)
    string(REGEX REPLACE "\\.obj( |$)" ".o\\1" plain "${plain}")
    string(REGEX REPLACE "\\.obj( |$)" ".o\\1" option "${option}")
    expect_files("the directory of the build without -o" "${plain}"
                 "named.antl named.o")
    expect_files("the directory of the build with -o" "${option}"
                 "named.antl other.o")
    file(MAKE_DIRECTORY "${WORK}/program")
    file(COPY_FILE "${SOURCES}/programs/return42.anti"
         "${WORK}/program/named.anti")
    antic_run(status out err IN "${WORK}/program" COMMAND ${tools} -c named.anti)
    if(NOT status EQUAL 0 OR NOT out STREQUAL "")
        message(FATAL_ERROR "antic -c ended with ${status}\n${out}${err}")
    endif()
    expect_same_text("the standard error of antic -c" "${said}" "${err}")
    file(REMOVE "${WORK}/program/named.anti")
    antic_in(program --dev named.antl)
    files_of("${WORK}/program" program)
    string(REGEX REPLACE "\\.obj( |$)" ".o\\1" program "${program}")
    expect_files("the directory of the build of a module with main"
                 "${program}" "named.antl named.o")
    return()
endif()

# DESIGN: these two cases name the output as the host's own programs
# write a path, which on Windows separates with `\`. The driver split a
# path at `/` alone, so there the files of a library went to the working
# directory and the index and the .def file named the directories, M335.
if(CASE STREQUAL "output_native_library")
    library_in(native)
    file(MAKE_DIRECTORY "${WORK}/native/sub/dir.v2")
    file(TO_NATIVE_PATH "sub/other.a" static)
    antic_in(native --lib static --target linux-x86_64 -o "${static}"
             named.anti)
    wrote(native sub/other.a)
    wrote(native sub/other.h)
    if(EXISTS "${RUNTIME}/sysroot/linux-x86_64")
        file(TO_NATIVE_PATH "sub/libother.so" shared)
        antic_in(native --lib shared --target linux-x86_64 -o "${shared}"
                 named.anti)
        wrote(native sub/libother.so)
    endif()
    if(EXISTS "${RUNTIME}/sysroot/windows-x86_64")
        file(TO_NATIVE_PATH "sub/dir.v2/other" dll)
        antic_in(native --lib shared --target windows-x86_64 -o "${dll}"
                 named.anti)
        foreach(file other other.h other.lib other.pdb)
            wrote(native sub/dir.v2/${file})
        endforeach()
    endif()
    files_of("${WORK}/native" found)
    if(NOT found STREQUAL "named.anti sub")
        message(FATAL_ERROR "the libraries left files beside sub: ${found}")
    endif()
    return()
endif()
if(CASE STREQUAL "linker_lld")
    set(source "${SOURCES}/programs/return42.anti")
    foreach(copy plain option)
        file(MAKE_DIRECTORY "${WORK}/${copy}")
    endforeach()
    antic_output(said ${tools} -o "${WORK}/plain/program${EXE}" "${source}")
    antic_output(said ${tools} --linker lld
                 -o "${WORK}/option/program${EXE}" "${source}")
    file(SHA256 "${WORK}/plain/program${EXE}" plain)
    file(SHA256 "${WORK}/option/program${EXE}" option)
    if(NOT plain STREQUAL option)
        message(FATAL_ERROR "--linker lld wrote another program than the "
                            "default, which is lld")
    endif()
    return()
endif()

message(FATAL_ERROR "`${CASE}` is no case of this runner")
