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
#   checks_by_mode        --checks and --no-checks beside --dev and
#                         without it
#   checks_last_decides   --checks and --no-checks in one command: the
#                         last of the two decides, in both modes
#   asserts_by_mode       --asserts and --no-asserts beside --dev and
#                         without it
#   asserts_text_dropped  --no-asserts beside --dev: the text of the
#                         assertion goes with the call
#   trace_before_the_source
#                         bare --trace as the last word before the
#                         source and as the last word after it
#   trace_before_the_source_and_a_library
#                         bare --trace before the source and a library
#                         file, as the usage writes them
#   trace_before_the_source_and_an_object
#                         bare --trace before the source, a library file
#                         and an object, as the usage writes them
#   trace_before_the_source_and_an_output
#                         bare --trace before the source, -o after it and
#                         a library file
#   trace_before_the_source_dev
#                         bare --trace before the source and a library
#                         file beside --dev, which takes a library file
#                         as its input when no source is given
#   warn_undocumented     --warn-undocumented beside --doc-warnings and
#                         without it
#   strict_library        --warnings-as-errors beside -c
#   strict_front_end      --warnings-as-errors beside --front-end
#   strict_dev            --warnings-as-errors beside --dev
#   bundle_static         --bundle-runtime beside --lib static
#   bundle_static_linux   --bundle-runtime beside --lib static, for
#                         Linux: lld joins the runtime into one object
#   bundle_shared         --bundle-runtime beside --lib shared, which
#                         R132 of "Rules of 2026-10-13" refuses
#   soname_linux          --soname beside --lib shared and
#                         --package-version, for Linux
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
#   output_plugin         -o of a plugin without a directory: the index
#                         stands beside the library and names it
#   output_native_library -o with the separators of the host, `\` on
#                         Windows: every file of a static library, of a
#                         Linux library of --soname and of a Windows DLL
#                         stands in the directory of the output
#   output_native_plugin  -o of a plugin and, on Windows, of its host with
#                         the separators of the host: the index names the
#                         plugin by its file name, and the .def file of
#                         the host names the program alone
#   linker_lld            --linker lld beside the default
#   bundle_package_name   --package-name beside --bundle-runtime for
#                         macOS: the marker of the archive names the
#                         package, with `_` for each byte that is no
#                         letter and no digit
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

# The names an object or an archive defines, each on a line of its own
# and without the underscore Mach-O puts before a name of C. llvm-objdump
# writes `*UND*` in the line of an undefined name of ELF and Mach-O and
# `(sec  0)` in that of COFF.
function(defined_symbols out file)
    execute_process(COMMAND "${OBJDUMP}" --syms "${file}"
                    OUTPUT_VARIABLE table RESULT_VARIABLE status
                    ENCODING NONE)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "llvm-objdump read no symbols of ${file}")
    endif()
    string(REPLACE "\r" "" table "${table}")
    string(REPLACE ";" "," table "${table}")
    string(REPLACE "\n" ";" lines "${table}")
    set(names "\n")
    foreach(line IN LISTS lines)
        if(line MATCHES "[*]UND[*]" OR line MATCHES "[(]sec +0[)]")
            continue()
        endif()
        if(line MATCHES "[ \t]_?([A-Za-z_][A-Za-z0-9_]*)$")
            string(APPEND names "${CMAKE_MATCH_1}\n")
        endif()
    endforeach()
    set(${out} "${names}" PARENT_SCOPE)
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

# A mark of the LLVM text beside --dev and without it. NEEDLE is the mark,
# ON the option that asks for it and OFF the one that drops it. Release
# mode writes none and dev mode writes it, and each option overrides both.
function(by_mode source needle on off)
    foreach(cell "release||OFF" "release|${on}|ON" "release|${off}|OFF"
            "dev||ON" "dev|${on}|ON" "dev|${off}|OFF")
        string(REPLACE "|" ";" parts "${cell}")
        list(GET parts 0 mode)
        list(GET parts 1 option)
        list(GET parts 2 expected)
        set(arguments "")
        if(mode STREQUAL "dev")
            list(APPEND arguments --dev)
        endif()
        if(NOT option STREQUAL "")
            list(APPEND arguments ${option})
        endif()
        antic_output(text --runtime "${RUNTIME}" ${arguments} --dump-llvm
                     "${source}")
        string(REPLACE ";" " " line "${mode} ${option}")
        if(expected)
            holds("${text}" "${needle}" "the LLVM text of ${line}")
        else()
            lacks("${text}" "${needle}" "the LLVM text of ${line}")
        endif()
    endforeach()
endfunction()

if(CASE STREQUAL "checks_by_mode")
    by_mode("${SOURCES}/traps/bounds_array.anti"
            "call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed("
            --checks --no-checks)
    return()
endif()

# R144 of "Rules of 2026-10-13" in docs/decisions.md: of --checks and
# --no-checks the last one decides, whatever the mode says.
if(CASE STREQUAL "checks_last_decides")
    set(source "${SOURCES}/traps/bounds_array.anti")
    set(needle "call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed(")
    foreach(mode release dev)
        set(arguments "")
        if(mode STREQUAL "dev")
            set(arguments --dev)
        endif()
        antic_output(text --runtime "${RUNTIME}" ${arguments} --checks
                     --no-checks --dump-llvm "${source}")
        lacks("${text}" "${needle}"
              "the LLVM text of ${mode} --checks --no-checks")
        antic_output(text --runtime "${RUNTIME}" ${arguments} --no-checks
                     --checks --dump-llvm "${source}")
        holds("${text}" "${needle}"
              "the LLVM text of ${mode} --no-checks --checks")
    endforeach()
    return()
endif()

if(CASE STREQUAL "asserts_by_mode")
    by_mode("${SOURCES}/programs/asserts.anti"
            "call void (ptr, i64) @anti_rt_assert_failed("
            --asserts --no-asserts)
    return()
endif()

# R145 of "Rules of 2026-10-13" in docs/decisions.md: --dev --no-asserts
# drops the text of an assertion with its call.
if(CASE STREQUAL "asserts_text_dropped")
    set(source "${SOURCES}/programs/asserts.anti")
    set(needle "assertion failed: n > 0")
    antic_output(text --runtime "${RUNTIME}" --dev --dump-llvm "${source}")
    holds("${text}" "${needle}" "the LLVM text of --dev")
    antic_output(text --runtime "${RUNTIME}" --dev --no-asserts --dump-llvm
                 "${source}")
    lacks("${text}" "${needle}" "the LLVM text of --dev --no-asserts")
    return()
endif()

# The DESIGN of `--trace` in src/antic/main.c: the word after it is no
# pattern when it is the last argument. Bare `--trace` turns the code
# marked `trace` on, so the call hooks of `Store` stand in the LLVM text.
# The option before the source as the last two words, and after it as
# the last word, gives the text of the option before another option.
if(CASE STREQUAL "trace_before_the_source")
    set(source "${SOURCES}/programs/hook_trace.anti")
    set(needle "@anti_rt_hook_call(")
    antic_output(plain --runtime "${RUNTIME}" --dump-llvm "${source}")
    lacks("${plain}" "${needle}" "the LLVM text without --trace")
    antic_output(expected --runtime "${RUNTIME}" --trace --dump-llvm
                 "${source}")
    holds("${expected}" "${needle}" "the LLVM text of --trace --dump-llvm")
    antic_output(before --runtime "${RUNTIME}" --dump-llvm --trace
                 "${source}")
    antic_output(after --runtime "${RUNTIME}" --dump-llvm "${source}"
                 --trace)
    if(NOT before STREQUAL expected)
        message(FATAL_ERROR "--trace before the source as the last two "
                            "words gave another LLVM text")
    endif()
    if(NOT after STREQUAL expected)
        message(FATAL_ERROR "--trace after the source as the last word "
                            "gave another LLVM text")
    endif()
    return()
endif()

# The usage of antic: `antic [options] <file.anti> [<library.antl>...]
# [<object.o> <archive.a>...]`. The four cases below put bare `--trace`
# before the source of a program, with the library file of the module it
# imports after the source. Each gives the LLVM text of the option before
# another option. T469 of docs/audit/tests-findings.md.
#
# The program app.anti, which imports tally.counter and holds a class
# marked `trace`, and the library file counter.antl of tally.counter.
function(write_traced_program)
    file(MAKE_DIRECTORY "${WORK}/tally")
    file(WRITE "${WORK}/tally/counter.anti"
         "/// The count the program starts from.\n"
         "pub fn start() -> int\n{\n\treturn 41;\n}\n")
    file(WRITE "${WORK}/app.anti"
         "import tally.counter;\n\n"
         "/// A class that asks for the call hooks.\n"
         "trace class Store\n{\n\tpub n: int = 0,\n\n"
         "\tpub fn put(self, v: int) -> int\n\t{\n\t\tself.n = v;\n"
         "\t\treturn self.n;\n\t}\n}\n\n"
         "fn main() -> int\n{\n\tlet s = Store {};\n"
         "\treturn s.put(counter.start() + 1);\n}\n")
    antic_output(said --runtime "${RUNTIME}" -I . -c tally/counter.anti
                 -o counter.antl)
endfunction()

# The LLVM text of `--trace --dump-llvm` between the words after BEFORE
# and those after AFTER, which must hold the call hooks of `Store`, equals
# that of `--dump-llvm --trace` between the same words.
function(trace_before_another_option what)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "BEFORE;AFTER")
    set(needle "@anti_rt_hook_call(")
    antic_output(expected --runtime "${RUNTIME}" ${arg_BEFORE} --trace
                 --dump-llvm ${arg_AFTER})
    holds("${expected}" "${needle}" "the LLVM text of --trace --dump-llvm")
    antic_output(text --runtime "${RUNTIME}" ${arg_BEFORE} --dump-llvm
                 --trace ${arg_AFTER})
    if(NOT text STREQUAL expected)
        message(FATAL_ERROR "--trace before ${what} gave another LLVM text")
    endif()
endfunction()

if(CASE STREQUAL "trace_before_the_source_and_a_library")
    write_traced_program()
    trace_before_another_option("the source and a library file"
                                AFTER app.anti counter.antl)
    return()
endif()

# The object is the dev object of tally.counter. --dump-llvm stops before
# the link, so the library file and the object of one module stand
# together.
if(CASE STREQUAL "trace_before_the_source_and_an_object")
    write_traced_program()
    antic_output(said --runtime "${RUNTIME}" --dev -I . tally/counter.anti
                 -o counter)
    trace_before_another_option("the source, a library file and an object"
                                AFTER app.anti counter.antl counter.o)
    return()
endif()

if(CASE STREQUAL "trace_before_the_source_and_an_output")
    write_traced_program()
    trace_before_another_option("the source, -o and a library file"
                                AFTER app.anti -o app counter.antl)
    return()
endif()

# The DESIGN of --dev in src/antic/main.c takes the first library file as
# the input when no source is given, so a source taken as the pattern
# compiles counter.antl in its place.
if(CASE STREQUAL "trace_before_the_source_dev")
    write_traced_program()
    trace_before_another_option("the source and a library file beside --dev"
                                BEFORE --dev AFTER app.anti counter.antl)
    return()
endif()

if(CASE STREQUAL "warn_undocumented")
    file(WRITE "${WORK}/bare.anti"
         "//! A module with one public item that has no comment.\n\npub fn bare() -> int\n{\n\treturn 1;\n}\n")
    set(warning "bare.anti:3:8: warning: the pub item `bare` has no `///` comment [undocumented]\n")
    # The front end with the options after the text it must write.
    function(front_end expected)
        antic(status out err --runtime "${RUNTIME}" --front-end ${ARGN}
              bare.anti)
        if(NOT status STREQUAL "0" OR NOT out STREQUAL "" OR
           NOT err STREQUAL expected)
            string(REPLACE ";" " " line "${ARGN}")
            message(FATAL_ERROR "--front-end ${line} ended with ${status} "
                                "and wrote:\n${out}${err}\nThe test expects "
                                "0 and:\n${expected}")
        endif()
    endfunction()
    front_end("")
    front_end("" --doc-warnings)
    front_end("" --warn-undocumented)
    front_end("${warning}" --doc-warnings --warn-undocumented)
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

if(CASE STREQUAL "bundle_static")
    antic_output(plain_said --lib static ${tools} -o "${WORK}/plain.a"
                 "${library_source}")
    antic_output(bundle_said --lib static --bundle-runtime ${tools}
                 -o "${WORK}/bundle.a" "${library_source}")
    # anti_rt_check_failed is a function of every runtime. The archive
    # of --bundle-runtime defines it in a member of the runtime on
    # Mach-O and in the one joined object on ELF and COFF, by the entry
    # on --bundle-runtime in docs/decisions.md.
    defined_symbols(plain "${WORK}/plain.a")
    defined_symbols(bundle "${WORK}/bundle.a")
    lacks("${plain}" "\nanti_rt_check_failed\n"
          "the archive without --bundle-runtime")
    holds("${bundle}" "\nanti_rt_check_failed\n"
          "the archive of --bundle-runtime")
    # The line antic prints names what the C program links beside the
    # archive: the runtime of the host, unless the archive holds it.
    antic_machine_host(machine)
    antic_static_library(runtime_file anti_rt "${machine}")
    holds("${plain_said}" "${runtime_file}"
          "the line of the build without --bundle-runtime")
    lacks("${bundle_said}" "${runtime_file}"
          "the line of the build with --bundle-runtime")
    return()
endif()

# A bundled archive of Mach-O holds a marker member that defines
# anti_rt_bundle_<package>, driver_bundle_marker of driver_library.c.
if(CASE STREQUAL "bundle_package_name")
    antic_output(plain_said --lib static --bundle-runtime --target macos-arm64
                 ${tools} -o "${WORK}/plain.a" "${library_source}")
    antic_output(named_said --lib static --bundle-runtime --target macos-arm64
                 --package-name "Geo2.x~y" ${tools} -o "${WORK}/named.a"
                 "${library_source}")
    defined_symbols(plain "${WORK}/plain.a")
    defined_symbols(named "${WORK}/named.a")
    lacks("${plain}" "\nanti_rt_bundle_Geo2_x_y\n"
          "the archive without --package-name")
    holds("${named}" "\nanti_rt_bundle_Geo2_x_y\n"
          "the archive of --package-name")
    return()
endif()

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

# An ELF target joins the library object and the members of the runtime
# into one object with ld.lld -r, join_bundle of driver_library.c, where
# the Mac lists the members in the archive.
if(CASE STREQUAL "bundle_static_linux")
    antic_output(plain_said --lib static --target linux-x86_64 ${tools}
                 -o "${WORK}/plain.a" "${library_source}")
    antic_output(bundle_said --lib static --bundle-runtime
                 --target linux-x86_64 ${tools}
                 -o "${WORK}/bundle.a" "${library_source}")
    defined_symbols(plain "${WORK}/plain.a")
    defined_symbols(bundle "${WORK}/bundle.a")
    lacks("${plain}" "\nanti_rt_check_failed\n"
          "the archive without --bundle-runtime")
    holds("${bundle}" "\nanti_rt_check_failed\n"
          "the archive of --bundle-runtime")
    holds("${plain_said}" "/lib/linux-x86_64/"
          "the line of the build without --bundle-runtime")
    lacks("${bundle_said}" "/lib/linux-x86_64/"
          "the line of the build with --bundle-runtime")
    return()
endif()

if(CASE STREQUAL "bundle_shared")
    antic_output(said --lib shared ${tools} -o "${WORK}/plain.so"
                 "${library_source}")
    antic(status said err --lib shared --bundle-runtime ${tools}
          -o "${WORK}/bundle.so" "${library_source}")
    if(NOT status STREQUAL "2" OR EXISTS "${WORK}/bundle.h")
        message(FATAL_ERROR "--bundle-runtime beside --lib shared ended "
                            "with ${status}, and must be refused\n${err}")
    endif()
    holds("${err}" "--bundle-runtime" "the refusal")
    return()
endif()

if(CASE STREQUAL "soname_linux")
    file(MAKE_DIRECTORY "${WORK}/plain" "${WORK}/option")
    antic_output(said --lib shared --target linux-x86_64
                 --package-version 3.4.5 ${tools}
                 -o "${WORK}/plain/libtwo.so" "${library_source}")
    antic_output(said --lib shared --soname --target linux-x86_64
                 --package-version 3.4.5 ${tools}
                 -o "${WORK}/option/libtwo.so" "${library_source}")
    if(EXISTS "${WORK}/plain/libtwo.so.3" OR
       IS_SYMLINK "${WORK}/plain/libtwo.so")
        message(FATAL_ERROR "the build without --soname wrote a versioned "
                            "library")
    endif()
    if(NOT EXISTS "${WORK}/option/libtwo.so.3" OR
       IS_SYMLINK "${WORK}/option/libtwo.so.3")
        message(FATAL_ERROR "--soname wrote no library libtwo.so.3")
    endif()
    if(NOT IS_SYMLINK "${WORK}/option/libtwo.so")
        message(FATAL_ERROR "libtwo.so of --soname is no link")
    endif()
    file(READ_SYMLINK "${WORK}/option/libtwo.so" target)
    if(NOT target STREQUAL "libtwo.so.3")
        message(FATAL_ERROR "libtwo.so of --soname links to ${target}")
    endif()
    foreach(pair "plain/libtwo.so|without" "option/libtwo.so.3|with")
        string(REPLACE "|" ";" parts "${pair}")
        list(GET parts 0 file)
        list(GET parts 1 name)
        execute_process(COMMAND "${READOBJ}" --dynamic-table "${WORK}/${file}"
                        OUTPUT_VARIABLE ${name} RESULT_VARIABLE status
                        ENCODING NONE)
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "llvm-readobj read no ${file}")
        endif()
    endforeach()
    lacks("${without}" "SONAME" "the library without --soname")
    holds("${with}" "Library soname: [libtwo.so.3]" "the library of --soname")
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
        antic_in(native --lib shared --soname --package-version 2.0.1
                 --target linux-x86_64 -o "${shared}" named.anti)
        wrote(native sub/libother.so.2)
        if(NOT IS_SYMLINK "${WORK}/native/sub/libother.so")
            message(FATAL_ERROR "sub/libother.so of --soname is no link")
        endif()
        file(READ_SYMLINK "${WORK}/native/sub/libother.so" target)
        if(NOT target STREQUAL "libother.so.2")
            message(FATAL_ERROR "sub/libother.so links to ${target}")
        endif()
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
if(CASE STREQUAL "output_native_plugin")
    set(plugins "${SOURCES}/plugin")
    file(MAKE_DIRECTORY "${WORK}/plugin/sub" "${WORK}/net/example")
    antic_in(plugin -c -I "${plugins}" -o "${WORK}/net/example/greet.antl"
             "${plugins}/net/example/greet.anti")
    set(host "")
    if(CMAKE_HOST_WIN32)
        file(MAKE_DIRECTORY "${WORK}/plugin/host")
        file(TO_NATIVE_PATH "host/host.exe" program)
        antic_in(plugin -I "${plugins}" -I "${WORK}" -o "${program}"
                 "${plugins}/host.anti" "${WORK}/net/example/greet.antl")
        file(STRINGS "${WORK}/plugin/host/host.def" def LIMIT_COUNT 1)
        if(NOT def STREQUAL "NAME host.exe")
            message(FATAL_ERROR "the .def file of the host starts with "
                                "`${def}`")
        endif()
        set(host "${WORK}/plugin/host/host.lib")
    endif()
    file(TO_NATIVE_PATH "sub/bare.so" plugin)
    antic_in(plugin --lib shared --no-runtime -I "${plugins}" -I "${WORK}"
             -o "${plugin}" "${plugins}/net/example/fancy.anti" ${host})
    wrote(plugin sub/bare.so)
    wrote(plugin sub/anti-plugins.toml)
    file(READ "${WORK}/plugin/sub/anti-plugins.toml" index)
    holds("${index}" "path = 'bare.so'" "the index beside the plugin")
    return()
endif()
if(CASE STREQUAL "output_plugin")
    set(plugins "${SOURCES}/plugin")
    file(MAKE_DIRECTORY "${WORK}/plugin" "${WORK}/net/example")
    antic_in(plugin -c -I "${plugins}" -o "${WORK}/net/example/greet.antl"
             "${plugins}/net/example/greet.anti")
    set(host "")
    if(CMAKE_HOST_WIN32)
        # A plugin of Windows links against the import library of its host.
        file(MAKE_DIRECTORY "${WORK}/host")
        antic_in(host -I "${plugins}" -I "${WORK}" -o "${WORK}/host/host.exe"
                 "${plugins}/host.anti" "${WORK}/net/example/greet.antl")
        set(host "${WORK}/host/host.lib")
    endif()
    antic_in(plugin --lib shared --no-runtime -I "${plugins}" -I "${WORK}"
             -o bare.so "${plugins}/net/example/fancy.anti" ${host})
    wrote(plugin bare.so)
    wrote(plugin anti-plugins.toml)
    file(READ "${WORK}/plugin/anti-plugins.toml" index)
    holds("${index}" "path = 'bare.so'" "the index beside the plugin")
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
