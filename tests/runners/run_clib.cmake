# The tests of libraries for C. Build the libraries geo and other with
# antic --lib, then compile and run C programs against them. Run with
# cmake -P and these values:
#   ANTIC     the antic executable
#   LLVM_AR   the llvm-ar executable
#   RUNTIME   the runtime directory
#   SOURCES   tests/clib
#   HEADERS   tests/clib/headers, with the headers antic must write
#   WORK      a directory for the output
#   CASE      static, shared, exports, two, loader, header,
#             failing, names,
#             optional, forms, views, members_shared,
#             keyword_members, keyword_members_shared,
#             imported, imported_shared,
#             never, never_cpp, ctypes, ctypes_shared,
#             tight, tight_aligned, wide, callbacks, forged_notice,
#             doc_close, constant_names, keyword_names, later_words,
#             joined_names,
#             near_names, guard_taken, guard_digit, out_names,
#             type_order, error_in_field, error_in_pointer,
#             error_in_optional,
#             levels, notice_static, options_static or
#             memory_checks_static
#   CC        the C compiler of the build, with its options
#   HOST_LINK the options of a link of a program of this host
#   CXX       the same compiler for C++, which checks the headers
#   TARGET    the target of this host, or with CROSS the Windows target
#   LLVM_OBJDUMP  llvm-objdump, which lists the symbols of the runtime
#   CROSS     ON for a target of another host. The case builds and links
#             the programs and runs none, and only static has one.
#   SYSROOT   ON for a macOS target whose C programs compile and link
#             against the sysroot of the runtime archive, on every host
#   OPTIONS   further options of antic, with | between them

# The file names of a library and a program on this host, and what the
# library driver prints as the compiler of C.

cmake_minimum_required(VERSION 3.21)

set(PREFIX lib)
set(STATIC_SUFFIX ".a")
set(HOST_SHARED_SUFFIX ".so")
set(EXE "")
set(LEAD "cc main.c ")
set(LINK ${HOST_LINK})
set(TARGET_OPTION "")
if("${TARGET}" MATCHES "^windows-")
    set(PREFIX "")
    set(STATIC_SUFFIX ".lib")
    set(HOST_SHARED_SUFFIX ".dll")
    set(EXE ".exe")
    # LEAD is the text the link line of link_line in src/antic/linker.c
    # starts with, which the cases compare. A line of Windows names the
    # libraries alone, by Q8 of "Answers of 2026-10-24". The C programs of
    # the cases compile with the pinned clang, as the DESIGN below says.
    set(LEAD "")
elseif(APPLE)
    set(HOST_SHARED_SUFFIX ".dylib")
endif()
if(CROSS OR SYSROOT)
    if(NOT EXISTS "${RUNTIME}/sysroot/${TARGET}")
        message("SKIP: the runtime archive has no sysroot for ${TARGET}")
        return()
    endif()
    set(TARGET_OPTION --target "${TARGET}")
endif()
string(REPLACE "|" ";" options "${OPTIONS}")
list(APPEND TARGET_OPTION ${options})
set(RUNTIME_LIBRARY "${PREFIX}anti_rt${STATIC_SUFFIX}")

# DESIGN: on Windows the pinned clang compiles each C program against the
# mingw-w64 sysroot of the runtime archive, with the triple and the flags
# of tools/target-compile.cmake, and lld-link links it against the
# sysroot as antic links an Anti program, never against the Build Tools
# of the machine. The pinned archive ships no C++ library, so a C++17
# check compiles the header with -x c++ and -fsyntax-only and links
# nothing.
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/target-compile.cmake")
if("${TARGET}" MATCHES "^windows-")
    set(win "${RUNTIME}/sysroot/${TARGET}")
    list(GET CC 0 compiler)
    execute_process(COMMAND "${compiler}" -print-resource-dir
                    OUTPUT_VARIABLE resource OUTPUT_STRIP_TRAILING_WHITESPACE
                    ENCODING NONE)
    antic_target_triple(triple "${TARGET}")
    antic_target_c_options(windows_options "${TARGET}" "${win}" "${resource}")
    list(APPEND CC "--target=${triple}" ${windows_options})
    set(CXX ${CC} -x c++)
    set(LLD_LINK "${RUNTIME}/bin/lld-link")
    if(CMAKE_HOST_WIN32)
        set(LLD_LINK "${RUNTIME}/bin/lld-link.exe")
    endif()
    antic_windows_link_options(WINDOWS_LINK "${TARGET}" "${win}")
endif()

# DESIGN: with SYSROOT the pinned clang compiles each C program of a macOS
# target against the sysroot of the runtime archive, and ld64.lld of the
# archive links it against the stubs of that sysroot, as antic links an
# Anti program. Every host then builds the programs of both macOS targets,
# and no driver of C stands between the test and what ld64.lld reports.
# The triple and the versions are the ones of the cross build of the
# runtime and of macos_start in src/antic/linker.c.
set(MACOS_LINK "")
if(SYSROOT AND "${TARGET}" MATCHES "^macos-(.+)$")
    set(arch "${CMAKE_MATCH_1}")
    set(macos "${RUNTIME}/sysroot/${TARGET}")
    file(STRINGS "${macos}/sdk-version" sdk_version LIMIT_COUNT 1)
    list(GET CC 0 compiler)
    antic_target_triple(triple "${TARGET}")
    set(CC "${compiler}" "--target=${triple}" -isysroot "${macos}")
    set(CXX ${CC} -x c++)
    set(LD64 "${RUNTIME}/bin/ld64.lld")
    if(CMAKE_HOST_WIN32)
        set(LD64 "${RUNTIME}/bin/ld64.lld.exe")
    endif()
    set(MACOS_LINK -arch "${arch}" -platform_version macos 11.0
        "${sdk_version}" -syslibroot "${macos}" -lSystem)
endif()

# Every C and C++ file of the tests compiles under the warnings of the
# repository, and a warning is an error.
include("${CMAKE_CURRENT_LIST_DIR}/../../tools/warnings.cmake")
list(APPEND CXX ${ANTIC_CXX_WARNINGS})
list(APPEND CC ${ANTIC_C_WARNINGS})

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

# Compile the C sources of SOURCES with the options of OPTIONS, and link
# them with the inputs of INPUTS into output. On Windows the pinned clang
# compiles each source for the target and lld-link links the objects
# against the sysroot, with the libraries every Windows program links.
# With SYSROOT the same holds for a macOS target and ld64.lld.
# A program whose inputs name no runtime of Anti takes the one of the
# lowest level of the target, for the start of a program it holds.
# A library of macOS has the install name @rpath/<file name>, by R151 of
# "Rules of 2026-10-13", so the program takes the directory of each as an
# rpath.
function(program output)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "OPTIONS;SOURCES;INPUTS")
    set(objects "")
    set(rpaths "")
    set(cc_rpaths "")
    foreach(input IN LISTS arg_INPUTS)
        if(input MATCHES "\\.dylib$")
            get_filename_component(where "${input}" DIRECTORY)
            list(APPEND rpaths -rpath "${where}")
            list(APPEND cc_rpaths "-Wl,-rpath,${where}")
        endif()
    endforeach()
    if("${TARGET}" MATCHES "^windows-" OR MACOS_LINK)
        foreach(source IN LISTS arg_SOURCES)
            get_filename_component(name "${source}" NAME_WE)
            set(object "${output}-${name}.o")
            tool_run("" ${CC} ${arg_OPTIONS} -c "${source}" -o "${object}")
            list(APPEND objects "${object}")
        endforeach()
    endif()
    if("${TARGET}" MATCHES "^windows-")
        set(inputs ${arg_INPUTS})
        if(NOT "${inputs}" MATCHES "anti_rt\\.lib")
            file(GLOB runtimes "${RUNTIME}/lib/${TARGET}/*/anti_rt.lib")
            list(SORT runtimes)
            list(GET runtimes 0 lowest)
            list(APPEND inputs "${lowest}")
        endif()
        tool_run("" "${LLD_LINK}" ${WINDOWS_LINK} "/OUT:${output}" ${objects}
                    ${inputs} ${ANTIC_WINDOWS_LIBRARIES})
    elseif(MACOS_LINK)
        tool_run("" "${LD64}" ${MACOS_LINK} ${objects} ${arg_INPUTS} ${rpaths}
                    -o "${output}")
    else()
        tool_run("" ${CC} ${arg_OPTIONS} ${arg_SOURCES} ${arg_INPUTS} ${cc_rpaths}
                    ${LINK} -o "${output}")
    endif()
endfunction()

# Build library name as kind, static or shared, into dir. Set
# library_file to the file and library_link to what a program links: the
# library itself, or the import library of a DLL.
function(library name kind dir)
    file(MAKE_DIRECTORY "${dir}")
    if(kind STREQUAL "shared")
        set(file "${dir}/${PREFIX}${name}${HOST_SHARED_SUFFIX}")
    else()
        set(file "${dir}/${PREFIX}${name}${STATIC_SUFFIX}")
    endif()
    set(link "${file}")
    if(kind STREQUAL "shared" AND CMAKE_HOST_WIN32)
        set(link "${dir}/${name}.lib")
    endif()
    antic_build(OUTPUT tool_stdout COMMAND --lib ${kind} ${ARGN} ${TARGET_OPTION}
                --llvm-ar "${LLVM_AR}" --runtime
                "${RUNTIME}" -I "${SOURCES}" -o "${file}"
                "${SOURCES}/com/example/${name}.anti")
    set(tool_stdout "${tool_stdout}" PARENT_SCOPE)
    set(library_file "${file}" PARENT_SCOPE)
    set(library_link "${link}" PARENT_SCOPE)
endfunction()

# Compare the generated header with the one of tests/clib/headers.
function(expect_header header expected)
    file(READ "${header}" got)
    file(READ "${HEADERS}/${expected}" wanted)
    expect_same_text("${header}, against ${HEADERS}/${expected}," "${wanted}"
                     "${got}")
endfunction()

# Fail unless the program of ARGN exits with 0 and prints <wanted>, byte
# for byte.
function(expect_printed wanted)
    program_output(got status "${dir}/printed.stdout" ${ARGN})
    string(HEX "${wanted}" want)
    if(NOT status EQUAL 0 OR NOT got STREQUAL want)
        file(READ "${dir}/printed.stdout" text)
        message(FATAL_ERROR "${ARGN} exited with ${status} and printed\n${text}"
                            "expected\n${wanted}")
    endif()
endfunction()

function(expect_output program expected)
    file(READ "${expected}" wanted)
    expect_printed("${wanted}" "${program}")
endfunction()

set(dir "${WORK}/${CASE}")
file(REMOVE_RECURSE "${dir}")

if(CASE STREQUAL "static")
    library(geo static "${dir}")
    # The printed line links main.c with the archive, the licence stub and
    # the runtime.
    string(STRIP "${tool_stdout}" line)
    set(level_dir "${RUNTIME}/lib/[a-z0-9_-]+/[a-z0-9.]+")
    if(NOT line MATCHES "^${LEAD}${library_file} ${level_dir}/anti_rt_license_stub[.a-z]+ ${level_dir}/${RUNTIME_LIBRARY}")
        message(FATAL_ERROR "unexpected link line: ${line}")
    endif()
    # The archive keeps the copy of the package header in an object.
    tool_run("" "${LLVM_AR}" t "${library_file}")
    if(NOT tool_stdout MATCHES "geo.package.o")
        message(FATAL_ERROR "the archive holds no package header\n${tool_stdout}")
    endif()
    string(REPLACE "${LEAD}" "" inputs "${line}")
    separate_arguments(inputs UNIX_COMMAND "${inputs}")
    program("${dir}/roundtrip${EXE}" OPTIONS -I "${dir}"
            SOURCES "${SOURCES}/roundtrip.c" INPUTS ${inputs})
    if(NOT CROSS)
        expect_output("${dir}/roundtrip${EXE}" "${SOURCES}/roundtrip.expected")
    endif()
elseif(CASE STREQUAL "failing")
    # Two `may fail` functions cross to C as `?*Error f(args, R *out)`, and
    # the header says in a comment that each may fail.
    library(failing static "${dir}")
    expect_header("${dir}/failing.h" failing.h)
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/failing${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/failing.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/failing${EXE}" "${SOURCES}/failing.expected")
elseif(CASE STREQUAL "optional")
    # A `?T` of an exported signature crosses as the struct of the value
    # and a bool that the header writes for it, one per T.
    library(optional static "${dir}")
    expect_header("${dir}/optional.h" optional.h)
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/optional${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/optional.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/optional${EXE}" "${SOURCES}/optional.expected")
elseif(CASE STREQUAL "forms")
    # The forms of a header that no other library holds: a constant of
    # bool, a text with a control character and one with a quote, a
    # backslash and a byte outside ASCII, a union, a pointer that may be
    # null, and a parameter that is a function with its context.
    # The header compiles as C++17 as well.
    library(forms static "${dir}")
    expect_header("${dir}/forms.h" forms.h)
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/forms${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/forms.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/forms${EXE}" "${SOURCES}/forms.expected")
    tool_run("" ${CXX} -std=c++17 -I "${dir}" -fsyntax-only "${SOURCES}/forms.cpp")
elseif(CASE STREQUAL "views")
    # More forms of a header that no other library holds: an enum, an
    # optional result, types that name themselves, a field named as a
    # macro of <stdint.h>, a pointer parameter, the error in a signature and
    # a packed struct inside another. The header compiles as C++17 as well.
    library(views static "${dir}")
    expect_header("${dir}/views.h" views.h)
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/views${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/views.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/views${EXE}" "${SOURCES}/views.expected")
    tool_run("" ${CXX} -std=c++17 -I "${dir}" -fsyntax-only "${SOURCES}/views.cpp")
elseif(CASE STREQUAL "never" OR CASE STREQUAL "never_cpp")
    # An export function that never returns. The header declares it so,
    # and a C program ends inside the call. never_cpp compiles the header
    # as C++17.
    library(never static "${dir}")
    expect_header("${dir}/never.h" never.h)
    if(CASE STREQUAL "never")
        string(STRIP "${tool_stdout}" line)
        string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library
               "${line}")
        program("${dir}/never${EXE}" OPTIONS -std=c11 -I "${dir}"
                SOURCES "${SOURCES}/never.c"
                INPUTS "${library_file}" "${runtime_library}")
        expect_output("${dir}/never${EXE}" "${SOURCES}/never.expected")
    else()
        tool_run("" ${CXX} -std=c++17 -I "${dir}" -fsyntax-only
                    "${SOURCES}/never.cpp")
    endif()
elseif(CASE STREQUAL "tight")
    # The struct the header writes for a packed struct has the size Anti
    # gives it.
    library(tight static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/tight${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/tight.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/tight${EXE}" "${SOURCES}/tight.expected")
elseif(CASE STREQUAL "tight_aligned")
    # The struct the header writes for a packed struct with align(16) has
    # the size and the alignment Anti gives the struct.
    library(tight static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/tight_aligned${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/tight_aligned.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/tight_aligned${EXE}"
                  "${SOURCES}/tight_aligned.expected")
elseif(CASE STREQUAL "wide")
    # The struct the header writes for a struct with align(32) that is not
    # packed has the size and the alignment Anti gives the struct, and a
    # field of a function crosses as one C function pointer.
    library(wide static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/wide${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/wide.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/wide${EXE}" "${SOURCES}/wide.expected")
elseif(CASE STREQUAL "levels")
    # An enum over a signed integer of 8 and of 16 bits crosses as that
    # integer, as a parameter and as a result. C passes a value below
    # zero and reads one back.
    library(levels static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/levels${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/levels.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/levels${EXE}" "${SOURCES}/levels.expected")
elseif(CASE STREQUAL "callbacks")
    # A callback whose parameters are a struct, an enum, a function
    # and a context, each written without a name.
    library(callbacks static "${dir}")
    expect_header("${dir}/callbacks.h" callbacks.h)
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/callbacks${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/callbacks.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/callbacks${EXE}" "${SOURCES}/callbacks.expected")
elseif(CASE STREQUAL "doc_close" OR CASE STREQUAL "constant_names" OR
       CASE MATCHES "^(keyword_names|later_words|type_order)$" OR
       CASE MATCHES "^(joined_names|near_names|guard_taken|out_names)$" OR
       CASE MATCHES "^error_in_")
    # The header of a library compiles as C11, C23, C++17 and C++20.
    # doc_close
    # holds a doc text with `/*` and `*/`, constant_names a constant whose
    # name a parameter and a field carry, and keyword_names export items named
    # after keywords of C and C++. type_order holds types that name each
    # other, and each error_in_* one place that names the error class.
    # The C++ check reads a file of its own suffix, since clang deprecates
    # a `.c` file read as C++ and the warning is an error here.
    # The header of keyword_names writes each such name with a `_` after
    # it. near_names imports a library, and its names are near each other and
    # no two are one name of C. out_names imports one too, and its parameters
    # have the name of the pointer of a result. [P-11]
    set(imports "")
    if(CASE MATCHES "^(near|out)_names$")
        set(imports "${dir}/${CASE}_lib.antl")
        file(MAKE_DIRECTORY "${dir}")
        antic_build(-c --runtime "${RUNTIME}" -I "${SOURCES}"
                    -o "${imports}"
                    "${SOURCES}/com/example/${CASE}_lib.anti")
    endif()
    library(${CASE} static "${dir}" ${imports})
    set(include_text
        "#include \"${CASE}.h\"\n\nint main(void)\n{\n    return 0;\n}\n")
    file(WRITE "${dir}/${CASE}_include.c" "${include_text}")
    file(WRITE "${dir}/${CASE}_include.cpp" "${include_text}")
    foreach(standard c11 c23)
        tool_run("" ${CC} -std=${standard} -fsyntax-only -I "${dir}"
                    "${dir}/${CASE}_include.c")
    endforeach()
    foreach(standard c++17 c++20)
        tool_run("" ${CXX} -std=${standard} -fsyntax-only -I "${dir}"
                    "${dir}/${CASE}_include.cpp")
    endforeach()
    if(CASE STREQUAL "joined_names")
        # `thread` and `local` join to `thread_local`, so the value gets a
        # `_`, and `shared` gets none. [P-11]
        file(READ "${dir}/joined_names.h" header)
        foreach(line "    thread_local_ = 0," "    thread_shared = 1")
            string(FIND "${header}" "${line}" at)
            if(at EQUAL -1)
                message(FATAL_ERROR
                    "joined_names.h holds no `${line}`:\n${header}")
            endif()
        endforeach()
    endif()
    if(CASE MATCHES "^(near_names|guard_taken)$")
        # The include guard is the name of the library in capitals with `_H`,
        # and it gives way to an item, a field or a parameter of that name.
        # A doc text with the name changes nothing. [P-11]
        set(guard NEAR_NAMES_H)
        if(CASE STREQUAL "guard_taken")
            set(guard GUARD_TAKEN_H__)
        endif()
        file(READ "${dir}/${CASE}.h" header)
        string(FIND "${header}" "\n#ifndef ${guard}\n#define ${guard}\n" at)
        if(at EQUAL -1)
            message(FATAL_ERROR
                "${CASE}.h has no include guard ${guard}:\n${header}")
        endif()
    endif()
    if(CASE STREQUAL "keyword_names")
        file(READ "${dir}/keyword_names.h" header)
        foreach(line "typedef struct new_ {" "typedef union template_ {"
                "enum namespace_ {" "#define volatile_ ")
            string(FIND "${header}" "${line}" at)
            if(at EQUAL -1)
                message(FATAL_ERROR
                    "keyword_names.h holds no `${line}`:\n${header}")
            endif()
        endforeach()
    endif()
elseif(CASE STREQUAL "guard_digit")
    # The name of the file gives the include guard, and no macro starts with
    # a digit. [P-11]
    file(MAKE_DIRECTORY "${dir}")
    antic_build(OUTPUT tool_stdout COMMAND --lib static
                --llvm-ar "${LLVM_AR}" --runtime "${RUNTIME}"
                -I "${SOURCES}" -o "${dir}/${PREFIX}3d${STATIC_SUFFIX}"
                "${SOURCES}/com/example/joined_names.anti")
    file(READ "${dir}/3d.h" header)
    string(FIND "${header}" "\n#ifndef LIB3D_H\n#define LIB3D_H\n" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "3d.h has no include guard LIB3D_H:\n${header}")
    endif()
    file(WRITE "${dir}/include.c"
         "#include \"3d.h\"\n\nint main(void)\n{\n    return 0;\n}\n")
    tool_run("" ${CC} -std=c11 -fsyntax-only -I "${dir}" "${dir}/include.c")
elseif(CASE STREQUAL "forged_notice")
    # A trace reads the build id of a module from its notice
    # anti_licenses, here the one a C program carries. A notice in the
    # form antic writes gives its id, and one without the begin marker or
    # without the line feed after its build line gives none.
    library(witness shared "${dir}")
    foreach(form 1 2 3)
        program("${dir}/forged_notice_${form}${EXE}"
                OPTIONS -std=c11 -I "${dir}" -DFORM=${form}
                SOURCES "${SOURCES}/forged_notice.c" INPUTS "${library_link}")
    endforeach()
    expect_printed("[1234]\n" "${dir}/forged_notice_1${EXE}")
    expect_printed("[]\n" "${dir}/forged_notice_2${EXE}")
    expect_printed("[]\n" "${dir}/forged_notice_3${EXE}")
elseif(CASE STREQUAL "names")
    # The header gives two fields whose names share a long prefix one C
    # name each, writes a whole float constant as a float of its type, and
    # declares what a struct holds and what its functions name.
    library(names static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
    program("${dir}/names${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/names.c"
            INPUTS "${library_file}" "${runtime_library}")
    expect_output("${dir}/names${EXE}" "${SOURCES}/names.expected")
elseif(CASE MATCHES "^ctypes")
    # Every C type Anti names, in a library built two ways: as an
    # archive beside the runtime and as a shared library. One C program calls each build and prints
    # the same lines.
    if(CASE STREQUAL "ctypes_shared")
        library(ctypes shared "${dir}")
        set(inputs "${library_link}")
    else()
        library(ctypes static "${dir}")
        string(STRIP "${tool_stdout}" line)
        string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
        set(inputs "${library_file}" "${runtime_library}")
    endif()
    program("${dir}/ctypes${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/ctypes.c" INPUTS ${inputs})
    expect_output("${dir}/ctypes${EXE}" "${SOURCES}/ctypes.expected")
elseif(CASE STREQUAL "members_shared")
    # A C program calls the functions in the bodies of an exported struct
    # and enum through the shared library, under the names of the header. [P-11]
    library(members shared "${dir}")
    program("${dir}/members${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/members.c" INPUTS "${library_link}")
    expect_output("${dir}/members${EXE}" "${SOURCES}/members.expected")
elseif(CASE MATCHES "^keyword_members")
    # A function in the body of a type named after a keyword has one name in
    # the header and in the library, static and shared. [P-11]
    if(CASE STREQUAL "keyword_members_shared")
        library(keyword_members shared "${dir}")
        set(inputs "${library_link}")
    else()
        library(keyword_members static "${dir}")
        string(STRIP "${tool_stdout}" line)
        string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
        set(inputs "${library_file}" "${runtime_library}")
    endif()
    program("${dir}/keyword_members${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/keyword_members.c" INPUTS ${inputs})
    expect_output("${dir}/keyword_members${EXE}"
                  "${SOURCES}/keyword_members.expected")
elseif(CASE MATCHES "^imported")
    # The header declares the functions in the bodies of the exported types
    # of a module that the root module imports, and C calls them in the
    # library, static and shared. [P-11]
    file(MAKE_DIRECTORY "${dir}")
    antic_build(-c --runtime "${RUNTIME}" -I "${SOURCES}"
                -o "${dir}/imported_lib.antl"
                "${SOURCES}/com/example/imported_lib.anti")
    if(CASE STREQUAL "imported_shared")
        library(imported shared "${dir}" "${dir}/imported_lib.antl")
        set(inputs "${library_link}")
    else()
        library(imported static "${dir}" "${dir}/imported_lib.antl")
        string(STRIP "${tool_stdout}" line)
        string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${line}")
        set(inputs "${library_file}" "${runtime_library}")
    endif()
    program("${dir}/imported${EXE}" OPTIONS -std=c11 -I "${dir}"
            SOURCES "${SOURCES}/imported.c" INPUTS ${inputs})
    expect_output("${dir}/imported${EXE}" "${SOURCES}/imported.expected")
elseif(CASE STREQUAL "shared")
    library(geo shared "${dir}")
    program("${dir}/roundtrip${EXE}" OPTIONS -I "${dir}"
            SOURCES "${SOURCES}/roundtrip.c" INPUTS "${library_link}")
    expect_output("${dir}/roundtrip${EXE}" "${SOURCES}/roundtrip.expected")
elseif(CASE STREQUAL "exports")
    library(geo shared "${dir}")
    # The names a library exports, read with the LLVM tools of the runtime
    # archive. A dylib lists them in its exports trie, one per line after
    # its address.
    if(APPLE)
        tool_run("" "${LLVM_OBJDUMP}" --macho --exports-trie "${library_file}")
    elseif(CMAKE_HOST_WIN32)
        tool_run("" "${RUNTIME}/bin/llvm-readobj" --coff-exports "${library_file}")
        string(REGEX MATCHALL "Name: [A-Za-z_][A-Za-z0-9_.]*" names
               "${tool_stdout}")
        string(REPLACE "Name: " "" tool_stdout "${names}")
        string(REPLACE ";" "\n" tool_stdout "${tool_stdout}\n")
    else()
        # A global or a weak name of the dynamic symbol table that is not
        # undefined is an export of a shared object.
        tool_run("" "${LLVM_OBJDUMP}" --dynamic-syms "${library_file}")
        string(REGEX MATCHALL "[^\n]*\n" lines "${tool_stdout}")
        set(tool_stdout "")
        foreach(line IN LISTS lines)
            if(line MATCHES "^[0-9a-f]+ (g | w)" AND NOT line MATCHES "\\*UND\\*")
                string(APPEND tool_stdout "${line}")
            endif()
        endforeach()
    endif()
    string(REGEX MATCHALL "[A-Za-z_][A-Za-z0-9_.]*\n" symbols "${tool_stdout}")
    set(names "")
    foreach(symbol IN LISTS symbols)
        string(STRIP "${symbol}" symbol)
        string(REGEX REPLACE "^_" "" symbol "${symbol}")
        list(APPEND names "${symbol}")
    endforeach()
    list(SORT names)
    set(wanted anti_licenses geo_apply geo_dot geo_half geo_layer geo_ready
        geo_scale geo_sum_by)
    if(NOT names STREQUAL wanted)
        message(FATAL_ERROR "exports: ${names}\nexpected: ${wanted}")
    endif()
elseif(CASE STREQUAL "two")
    library(geo shared "${dir}/shared")
    set(geo "${library_link}")
    library(other shared "${dir}/shared")
    # Windows finds a DLL in the directory of the program.
    set(two_shared "${dir}/two_shared${EXE}")
    if(CMAKE_HOST_WIN32)
        set(two_shared "${dir}/shared/two_shared${EXE}")
    endif()
    program("${two_shared}" OPTIONS -I "${dir}/shared"
            SOURCES "${SOURCES}/twolibs.c" INPUTS "${geo}" "${library_link}")
    expect_printed("10\n" "${two_shared}")
    library(geo static "${dir}/static")
    set(geo "${library_file}")
    library(other static "${dir}/static")
    # The printed link line names the runtime library of the host.
    string(REGEX MATCH "[^ ]*${RUNTIME_LIBRARY}" runtime_library "${tool_stdout}")
    program("${dir}/two_static${EXE}" OPTIONS -I "${dir}/static"
            SOURCES "${SOURCES}/twolibs.c"
            INPUTS "${geo}" "${library_file}" ${runtime_library})
    expect_printed("10\n" "${dir}/two_static${EXE}")
elseif(CASE STREQUAL "loader")
    library(geo shared "${dir}")
    program("${dir}/loader${EXE}" SOURCES "${SOURCES}/loader.c")
    expect_printed("1\n" "${dir}/loader${EXE}" "${library_file}")
elseif(CASE STREQUAL "header")
    # The whole header, with the three includes, a function under its own
    # name and a struct as C declares it. The case callbacks holds the
    # enum. [P-11]
    library(geo static "${dir}")
    expect_header("${dir}/geo.h" geo.h)
    library(shapes static "${dir}")
    expect_header("${dir}/shapes.h" shapes.h)
    tool_run("" ${CC} -std=c11 -I "${dir}" -fsyntax-only
                "${SOURCES}/header.c")
    tool_run("" ${CXX} -std=c++17 -I "${dir}" -fsyntax-only
                "${SOURCES}/header.cpp")
    tool_run("" ${CC} -std=c11 -I "${dir}" -fsyntax-only
                "${SOURCES}/shapes.c")
    tool_run("" ${CXX} -std=c++17 -I "${dir}" -fsyntax-only
                "${SOURCES}/shapes.cpp")
elseif(CASE STREQUAL "notice_static")
    # A library that reads the notice links with the line antic prints for
    # it, and reports an empty notice.
    library(notice static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REPLACE "${LEAD}" "" inputs "${line}")
    separate_arguments(inputs UNIX_COMMAND "${inputs}")
    program("${dir}/notice${EXE}" OPTIONS -I "${dir}"
            SOURCES "${SOURCES}/notice.c" INPUTS ${inputs})
    expect_printed("0\n" "${dir}/notice${EXE}")
elseif(CASE STREQUAL "options_static")
    # A library that asks the options of the runtime for the count of the
    # worker pool links with the line antic prints for it, and gets
    # 0, since no command line of Anti names one.
    library(options static "${dir}")
    string(STRIP "${tool_stdout}" line)
    string(REPLACE "${LEAD}" "" inputs "${line}")
    separate_arguments(inputs UNIX_COMMAND "${inputs}")
    program("${dir}/options${EXE}" OPTIONS -I "${dir}"
            SOURCES "${SOURCES}/options.c" INPUTS ${inputs})
    expect_printed("0\n" "${dir}/options${EXE}")
elseif(CASE STREQUAL "memory_checks_static")
    # The line antic prints for a static library of --memory-checks names
    # the checked object of the runtime and AddressSanitizer. A C program
    # linked with it alone reports the read that the runtime makes.
    library(shelf static "${dir}" --memory-checks)
    string(STRIP "${tool_stdout}" line)
    string(REPLACE "${LEAD}" "" inputs "${line}")
    separate_arguments(inputs UNIX_COMMAND "${inputs}")
    tool_run("" ${CC} -I "${dir}" "${SOURCES}/shelf.c" ${inputs} ${LINK}
             -o "${dir}/shelf")
    program_expect("the C program of the memory checks"
        COMMAND "${CMAKE_COMMAND}" -E env
                "ASAN_OPTIONS=abort_on_error=0:exitcode=1" "${dir}/shelf"
        STATUS 1
        ERR_MATCH "heap-use-after-free[^\n]*\nREAD of size [^\n]*\n +#0 [^\n]* in anti_rt_delete")
else()
    message(FATAL_ERROR "unknown CASE ${CASE}")
endif()
