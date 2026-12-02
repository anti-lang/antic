# The tests of the suite, in sections by kind. Each section opens with a
# comment that names what it holds: the helpers every section uses, the
# unit tests, the programs, the modules, the messages of antic, the back
# end, the commands of anti, the runtime archive and the release, the
# checks of the sources, and the guards over the whole suite.

# ANTIC_LLVM_MC and ANTIC_LLVM_AR, the llvm-mc and the llvm-ar of the
# pinned release, stand in tools/pinned-compiler.cmake, which runs before
# the first test reads either. llvm-mc assembles the output of `antic -S`
# for the tests of the assembly, and no package carries it.

# The areas of the tests, by answer 2 of "Answers of 2026-11-25" in
# docs/decisions.md. Each section below names the areas of its tests with
# antic_test_area, and test_areas refuses a test without one.
include("${CMAKE_CURRENT_SOURCE_DIR}/test_areas.cmake")
antic_test_areas_read()

# The first two values of a runner that runs antic: antic, and the runtime
# archive it builds against.
set(ANTIC_AND_RUNTIME "-DANTIC=$<TARGET_FILE:antic>"
    "-DRUNTIME=${ANTIC_RUNTIME_DIR}")

# The files of src/rt/ a test program compiles, by the names
# ANTIC_RUNTIME_SOURCES of CMakeLists.txt gives them. A name the runtime does
# not build stops the configure step, so no test compiles a file the
# runtime dropped or renamed. Each program of the runtime below takes the
# part its subject needs, with stand-ins for the rest.
function(antic_rt_sources out)
    set(paths "")
    foreach(name IN LISTS ARGN)
        if(NOT name IN_LIST ANTIC_RUNTIME_SOURCES)
            message(FATAL_ERROR "src/rt/${name}.c is no source of the runtime")
        endif()
        list(APPEND paths "${PROJECT_SOURCE_DIR}/src/rt/${name}.c")
    endforeach()
    set(${out} ${paths} PARENT_SCOPE)
endfunction()

# The suffix antic gives an object of the host target, the one that
# src/antic/target.c names: .obj on Windows and .o elsewhere. Every dev
# object a test links is named with it.
if(ANTIC_HOST_OS STREQUAL "windows")
    set(anti_object ".obj")
else()
    set(anti_object ".o")
endif()

# Set objects to the dev objects of the modules after the two names, and
# fixtures to the fixtures that compile them.
function(antic_dev_inputs objects fixtures)
    set(found_objects "")
    set(found_fixtures "")
    foreach(module IN LISTS ARGN)
        string(REPLACE "/" "_" name "${module}")
        if(NOT TEST dev_object_${name})
            message(FATAL_ERROR "no test compiles the dev object of ${module}")
        endif()
        list(APPEND found_objects
            "${CMAKE_CURRENT_BINARY_DIR}/anti_${name}_dev${anti_object}")
        list(APPEND found_fixtures ${name}_dev_object)
    endforeach()
    set(${objects} ${found_objects} PARENT_SCOPE)
    set(${fixtures} ${found_fixtures} PARENT_SCOPE)
endfunction()

# Set out to the modules of the standard library whose dev objects a dev
# build of source links: every module under `anti.` that source imports and
# every module those import, each by its path under std/anti/.
function(antic_dev_imports out source)
    set(modules "")
    set(pending "${source}")
    while(pending)
        list(POP_FRONT pending file)
        file(STRINGS "${file}" imports REGEX "^import anti\\.")
        foreach(line IN LISTS imports)
            string(REGEX MATCH "^import anti((\\.[a-z0-9_]+)+)" found "${line}")
            string(SUBSTRING "${CMAKE_MATCH_1}" 1 -1 module)
            string(REPLACE "." "/" module "${module}")
            if(module IN_LIST modules)
                continue()
            endif()
            # anti.raylib has no source in the tree. The build writes it
            # from the headers of raylib, and it imports nothing of anti.
            if(module STREQUAL "raylib")
                list(APPEND modules "${module}")
                continue()
            endif()
            set(module_source "${PROJECT_SOURCE_DIR}/src/std/anti/${module}.anti")
            if(NOT EXISTS "${module_source}")
                message(FATAL_ERROR "${file} imports `${found}`, and "
                                    "${module_source} does not exist")
            endif()
            list(APPEND modules "${module}")
            list(APPEND pending "${module_source}")
        endforeach()
    endwhile()
    set(${out} "${modules}" PARENT_SCOPE)
endfunction()

# DESIGN: ANTIC_TEST_LTO runs the suite behind --lto, as the step
# runtime-lto of docs/work-order-llvm-optimization.md asks. Empty by
# default, so the suite builds as a user does. Set to full or thin, it
# gives each program test of antic_program_test and antic_modules_test
# that builds in release mode --lto in that mode.
# A test whose options hold one that --lto refuses keeps them alone.
set(ANTIC_TEST_LTO "" CACHE STRING
    "full or thin: build the program tests of release mode with --lto")

# Set out to the options after it, with --lto of ANTIC_TEST_LTO added. An
# option may stand in a word of options joined by commas.
function(antic_test_lto out)
    set(options ${ARGN})
    if(ANTIC_TEST_LTO AND NOT options MATCHES
       "(^|[;,])(--dev|-S|-c|--lib|--linker|--lto|--memory-checks)([;,]|$)")
        list(APPEND options --lto ${ANTIC_TEST_LTO})
    endif()
    set(${out} ${options} PARENT_SCOPE)
endfunction()

# A program test of run_program.cmake, which builds source with antic and
# the runtime archive of this tree, runs it and compares the result with
# the expected file beside it.
#   antic_program_test(<name> <source> WORK <dir> [EXPECTED <file>]
#                      [OPTIONS <option>...] [DEV <module>...]
#                      [OBJECTS <object>...] [UNSET <variable>...]
#                      [EMULATOR <program>] [SKIP_RUN <reason>]
#                      [TIMEOUT <seconds>] [LIBRARY <source> <root>])
# OPTIONS, OBJECTS, UNSET, EMULATOR, SKIP_RUN and TIMEOUT reach the script
# as run_program.cmake names them. DEV names the modules whose dev objects
# the link takes, which antic_dev_inputs resolves. LIBRARY names the source
# of a library module the program imports and its search root, which
# run_program.cmake compiles first as LIBRARY and LIBRARY_ROOT.
function(antic_program_test name source)
    cmake_parse_arguments(PARSE_ARGV 2 arg ""
                          "WORK;EXPECTED;EMULATOR;SKIP_RUN;TIMEOUT"
                          "OPTIONS;DEV;OBJECTS;UNSET;LIBRARY")
    if(NOT arg_WORK)
        message(FATAL_ERROR "antic_program_test(${name}) names no WORK")
    endif()
    antic_dev_inputs(dev_objects dev_fixtures ${arg_DEV})
    antic_test_lto(options ${arg_OPTIONS})
    list(JOIN options "," options)
    set(objects ${dev_objects} ${arg_OBJECTS})
    list(JOIN objects "," objects)
    set(optional "")
    if(arg_EXPECTED)
        list(APPEND optional "-DEXPECTED=${arg_EXPECTED}")
    endif()
    if(arg_UNSET)
        list(JOIN arg_UNSET "," unset)
        list(APPEND optional "-DUNSET=${unset}")
    endif()
    if(arg_EMULATOR)
        list(APPEND optional "-DEMULATOR=${arg_EMULATOR}")
    endif()
    if(arg_SKIP_RUN)
        list(APPEND optional "-DSKIP_RUN=${arg_SKIP_RUN}")
    endif()
    if(arg_TIMEOUT)
        list(APPEND optional "-DTIMEOUT=${arg_TIMEOUT}")
    endif()
    if(arg_LIBRARY)
        list(GET arg_LIBRARY 0 library)
        list(GET arg_LIBRARY 1 library_root)
        list(APPEND optional "-DLIBRARY=${library}"
            "-DLIBRARY_ROOT=${library_root}" "-DOBJECT=${anti_object}")
    endif()
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${source}"
            "-DOPTIONS=${options}"
            "-DOBJECTS=${objects}"
            ${optional}
            "-DWORK=${arg_WORK}"
            -P "${ANTIC_RUNNERS}/run_program.cmake")
    if(arg_SKIP_RUN)
        set_tests_properties(${name} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endif()
    if(dev_fixtures)
        set_property(TEST ${name} PROPERTY FIXTURES_REQUIRED ${dev_fixtures})
    endif()
endfunction()

# A program of library modules under com/example and a program module,
# through run_modules.cmake, once against the library files in release mode
# and once from an object per module in dev mode: modules_<name>_release
# and modules_<name>_dev.
#   antic_modules_test(<name> ROOT <dir> LIBRARIES <module>...
#                      PROGRAM <module> WORK <prefix> [STD <module>...]
#                      [OPTIONS <option>...] [LIB_OPTIONS <option>...]
#                      [TIMEOUT <seconds>])
# STD names the modules of the standard library the program reaches,
# whose dev objects the dev link takes from antic_dev_inputs.
function(antic_modules_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "ROOT;PROGRAM;WORK;TIMEOUT"
                          "LIBRARIES;STD;OPTIONS;LIB_OPTIONS")
    antic_dev_inputs(std_objects std_fixtures ${arg_STD})
    list(JOIN std_objects "," std_objects)
    list(JOIN arg_LIBRARIES "," libraries)
    list(JOIN arg_LIB_OPTIONS "," lib_options)
    foreach(mode release dev)
        set(objects "")
        set(options ${arg_OPTIONS})
        if(mode STREQUAL "dev")
            set(objects "${std_objects}")
        else()
            antic_test_lto(options ${options})
        endif()
        list(JOIN options "," options)
        add_test(NAME modules_${name}_${mode}
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DROOT=${arg_ROOT}"
                "-DLIBRARIES=${libraries}"
                "-DLIB_OPTIONS=${lib_options}"
                "-DOPTIONS=${options}"
                "-DSTD_OBJECTS=${objects}"
                "-DPROGRAM=${arg_PROGRAM}"
                "-DMODE=${mode}"
                "-DWORK=${arg_WORK}-${mode}"
                "-DOBJECT=${anti_object}"
                -P "${ANTIC_RUNNERS}/run_modules.cmake")
        if(mode STREQUAL "dev" AND std_fixtures)
            set_property(TEST modules_${name}_${mode} PROPERTY
                FIXTURES_REQUIRED ${std_fixtures})
        endif()
        if(arg_TIMEOUT)
            set_tests_properties(modules_${name}_${mode} PROPERTIES
                TIMEOUT ${arg_TIMEOUT})
        endif()
    endforeach()
endfunction()

# A dump of antic compared byte for byte with an expected file, through
# run_dump.cmake. The name says the stage and the target:
# dump_<stage>_<subject>, with _<target> after it for a dump of one target.
#   antic_dump_test(<stage> <subject> <expected> [TARGET <target>]
#                   [ARGS <argument>...])
# tokens, ast, types, ir, opt and llvm give --dump-<stage>. ARGS are the
# other arguments of antic, the source among them.
function(antic_dump_test stage subject expected)
    cmake_parse_arguments(PARSE_ARGV 3 arg "" "TARGET" "ARGS")
    set(name dump_${stage}_${subject})
    set(arguments "")
    if(arg_TARGET)
        string(APPEND name _${arg_TARGET})
        set(arguments --target ${arg_TARGET})
    endif()
    set(version "")
    if(stage MATCHES "^(tokens|ast|types|ir|opt|llvm)$")
        list(PREPEND arguments --dump-${stage})
        # The LLVM text names the version of antic, which the expected
        # file writes as VERSION.
        if(stage STREQUAL "llvm")
            set(version "-DVERSION=${PROJECT_VERSION}")
        endif()
    else()
        message(FATAL_ERROR "antic dumps no stage ${stage}")
    endif()
    list(APPEND arguments ${arg_ARGS})
    list(JOIN arguments "," command)
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DCOMMAND=${command}"
            ${version}
            "-DEXPECTED=${expected}"
            -P "${ANTIC_RUNNERS}/run_dump.cmake")
endfunction()

# llvm-objdump and llvm-readobj of the runtime archive, with the suffix of
# an executable of the host, .exe on Windows. Every test names them by
# these two. Spelled without the suffix, the file was missing on Windows,
# and each test that reads a library there skipped. llvm-mc is no tool of
# the runtime archive, and the tests take ANTIC_LLVM_MC.
set(ANTIC_RUNTIME_OBJDUMP
    "${ANTIC_RUNTIME_DIR}/bin/llvm-objdump${CMAKE_EXECUTABLE_SUFFIX}")
set(ANTIC_RUNTIME_READOBJ
    "${ANTIC_RUNTIME_DIR}/bin/llvm-readobj${CMAKE_EXECUTABLE_SUFFIX}")

# add_expect_test(<name> STATUS <status> [DIRECTORY <dir>]
#                 [TIMEOUT <seconds>]
#                 EXPECTED <file> | PATTERN <regex>
#                 COMMAND <program> <arguments>...)
# registers a test of run_expect.cmake, which checks the exit status of
# the program beside its output. Every test of a refusal or of a warning
# goes through it, and none sets PASS_REGULAR_EXPRESSION, under which
# ctest ignores the status. The command line of the test carries no `;`,
# no `,` inside an argument and no line break, so a pattern holds neither
# and a test that needs one compares a file with EXPECTED.
function(add_expect_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg ""
                          "STATUS;DIRECTORY;TIMEOUT;EXPECTED;PATTERN"
                          "COMMAND")
    foreach(argument IN LISTS arg_COMMAND)
        if(argument MATCHES ",")
            message(FATAL_ERROR "${name}: the argument `${argument}` holds a `,`")
        endif()
    endforeach()
    if(arg_PATTERN MATCHES "[;\n]")
        message(FATAL_ERROR "${name}: the pattern holds a `;` or a line break")
    endif()
    list(JOIN arg_COMMAND "," command)
    set(values "-DCOMMAND=${command}" "-DSTATUS=${arg_STATUS}")
    if(DEFINED arg_DIRECTORY)
        list(APPEND values "-DDIRECTORY=${arg_DIRECTORY}")
    endif()
    if(DEFINED arg_EXPECTED)
        list(APPEND values "-DEXPECTED=${arg_EXPECTED}")
    endif()
    if(DEFINED arg_PATTERN)
        list(APPEND values "-DPATTERN=${arg_PATTERN}")
    endif()
    if(DEFINED arg_TIMEOUT)
        list(APPEND values "-DTIMEOUT=${arg_TIMEOUT}")
    endif()
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}" ${values}
                -P "${ANTIC_RUNNERS}/run_expect.cmake")
endfunction()

# A command line that a tool refuses with its usage: 2, nothing on the
# standard output and the bytes of `--help` on the standard error. antic
# names an option it does not know and a second input before the usage.
# The name of a case is its test, and the words after it are the arguments.
function(add_usage_test tool name)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "FIRST" "ARGS")
    list(JOIN arg_ARGS "," words)
    set(values "-DCOMMAND=$<TARGET_FILE:${tool}>,${words}" -DNAME=${tool}
        -DREFUSED=ON)
    if(DEFINED arg_FIRST)
        list(APPEND values "-DFIRST=${arg_FIRST}")
    endif()
    add_test(NAME ${tool}_usage_${name}
        COMMAND "${CMAKE_COMMAND}" ${values}
                -P "${ANTIC_RUNNERS}/run_usage.cmake")
endfunction()

# DESIGN: a test that compiles C or C++ beside Anti takes the compiler of
# the build, so a build with the pinned clang runs no compiler of the
# machine. The pinned clang reads the SDK of macOS from -isysroot and
# compiles C++ in the driver mode of g++. A reader's build takes c++.
#
# DESIGN: antic never fuses a multiply and an add, so the C that a test
# compiles as the reference of an Anti result fuses none either. Otherwise
# the test compares two arithmetics. clang fuses by default on arm64 Linux.
# MSVC fuses nothing by default and knows no such option. The flag is
# ANTIC_FP_OPTIONS, which the runtime and the native libraries take.
set(ANTIC_REFERENCE_C_FLAGS "")
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    set(ANTIC_REFERENCE_C_FLAGS ${ANTIC_FP_OPTIONS})
endif()
set(ANTIC_TEST_CC "${CMAKE_C_COMPILER}" ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    list(APPEND ANTIC_TEST_CC -isysroot "${ANTIC_MACOS_SDK}")
endif()
if(ANTIC_SYSTEM_COMPILER)
    set(ANTIC_TEST_CXX c++ ${ANTIC_REFERENCE_C_FLAGS})
else()
    set(ANTIC_TEST_CXX ${ANTIC_TEST_CC} --driver-mode=g++)
endif()

# DESIGN: every arm64 host runs the x86_64 programs of its own system under
# emulation, so the Mac and the two VMs of docs/vm-setup.md run the
# programs of all six targets between them. Anti runs no CI and no machine
# here has an x86_64 processor. macos-arm64 runs macos-x86_64 under
# Rosetta, linux-arm64 runs linux-x86_64 under qemu-x86_64 and
# windows-arm64 runs windows-x86_64 under the x64 emulation of Windows.
# Rosetta has no AVX2, so the programs of macos-x86_64 take --cpu v1 and
# link the v1 runtime of the archive, as any --cpu v1 build does. qemu and
# Windows emulate x86-64-v3, and their programs take the default level. A
# linux-arm64 host without qemu-x86_64 runs no linux-x86_64 program. Each
# include directory is one joined argument, since CMake drops a repeated
# -isystem from the options of a target.
set(ANTIC_EMULATED_TARGET "")
set(ANTIC_EMULATOR "")
set(emulated_c_flags "")
if(ANTIC_HOST_TARGET STREQUAL "macos-arm64")
    set(ANTIC_EMULATED_TARGET macos-x86_64)
    set(ANTIC_X86_64_OPTIONS "--target,macos-x86_64,--cpu,v1")
    set(emulated_c_flags -arch x86_64 -mmacosx-version-min=11.0)
elseif(ANTIC_HOST_TARGET STREQUAL "linux-arm64")
    find_program(ANTIC_QEMU_X86_64 qemu-x86_64)
    if(ANTIC_QEMU_X86_64)
        set(ANTIC_EMULATED_TARGET linux-x86_64)
        set(ANTIC_EMULATOR "${ANTIC_QEMU_X86_64}")
    else()
        message(STATUS "No qemu-x86_64: the suite runs no linux-x86_64 program")
    endif()
    set(ANTIC_X86_64_OPTIONS "--target,linux-x86_64")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        antic_target_triple(triple linux-x86_64)
        antic_target_c_options(emulated_c_flags linux-x86_64
            "${ANTIC_RUNTIME_DIR}/sysroot/linux-x86_64"
            "${ANTIC_CLANG_RESOURCE_DIR}")
        list(PREPEND emulated_c_flags "--target=${triple}")
    endif()
elseif(ANTIC_HOST_TARGET STREQUAL "windows-arm64")
    set(ANTIC_EMULATED_TARGET windows-x86_64)
    set(ANTIC_X86_64_OPTIONS "--target,windows-x86_64")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        antic_target_triple(triple windows-x86_64)
        antic_target_c_options(emulated_c_flags windows-x86_64
            "${ANTIC_RUNTIME_DIR}/sysroot/windows-x86_64"
            "${ANTIC_CLANG_RESOURCE_DIR}")
        list(PREPEND emulated_c_flags "--target=${triple}")
    endif()
endif()

# Library files. scale.antl.hex lists the bytes that every host writes for
# scale.anti. main.ir is the whole program after loading two libraries,
# which the search root supplies, beside the build directory's copies.
set(MODULES "${CMAKE_CURRENT_SOURCE_DIR}/modules")
set(LIBS "${CMAKE_CURRENT_BINARY_DIR}/modules")

# The suffix of a shared library and of a program of the host, which
# the tests of plugins and of a library for C name.
set(plugin_suffix ".dylib")
set(plugin_exe "")
if(ANTIC_HOST_OS STREQUAL "linux")
    set(plugin_suffix ".so")
elseif(ANTIC_HOST_OS STREQUAL "windows")
    set(plugin_suffix ".dll")
    set(plugin_exe ".exe")
endif()

set(MATRIX "${CMAKE_CURRENT_SOURCE_DIR}/matrix")

# The unit tests of tests/unit/: antic_unit_tests, one test per file,
# and the programs of the runtime that a file of its own builds.
antic_test_area(unit)

# The unit tests link anti_core, every file of anti but its main, and the
# files of the runtime they test.
antic_rt_sources(unit_rt_sources assert atomic cpu f16 fs mem platform_posix
    platform_windows text)
add_executable(antic_unit_tests
    unit/test_main.c
    unit/pipeline.c
    unit/test_target.c
    unit/test_cpu.c
    unit/test_llvm_target.c
    unit/test_abi.c
    unit/test_llvm_emit.c
    unit/test_text.c
    unit/test_lexer.c
    unit/test_parser.c
    unit/test_types.c
    unit/test_sema.c
    unit/test_nullable.c
    unit/test_variant.c
    unit/test_sync.c
    unit/test_ir.c
    unit/test_layout.c
    unit/test_lower.c
    unit/test_modules.c
    unit/test_header.c
    unit/test_optimize.c
    unit/test_link.c
    unit/test_userdirs.c
    unit/test_utf.c
    unit/test_whole.c
    unit/test_sha256.c
    unit/test_arith.c
    unit/test_f16.c
    unit/test_symbols.c
    unit/test_float_read.c
    unit/test_coff.c
    unit/test_memcheck.c
    unit/test_units.c
    unit/test_llvm_run.c
    unit/test_project.c
    unit/test_licensing.c
    unit/test_commands.c
    unit/test_toml.c
    unit/test_rt_bounds.c
    unit/test_fs.c
    unit/test_json.c
    unit/test_regex.c
    unit/test_pattern.c
    unit/test_bind.c
    unit/test_deps.c
    unit/test_zip.c
    unit/test_syms.c
    unit/test_fmt.c
    unit/test_files.c
    unit/test_tool_platform.c
    unit/test_interface.c
    unit/test_contract.c
    ${unit_rt_sources})
target_link_libraries(antic_unit_tests PRIVATE anti_core ${CMAKE_DL_LIBS})
# test_f16.c calls nextafterf, which glibc keeps in libm. libSystem and the
# CRT of Windows hold it themselves.
if(ANTIC_HOST_OS STREQUAL "linux")
    target_link_libraries(antic_unit_tests PRIVATE m)
endif()
target_include_directories(antic_unit_tests PRIVATE ../src/rt ../src/anti)
# ANTI_DEV_CPU lets test_cpu.c stand a level in for the processor, so the
# refusal of a lower machine is checked on this one. The runtime of the
# archive is compiled without it. ANTI_CPU_LEVEL_ID is the level of a
# runtime, which every build of src/rt/cpu.c names.
antic_cpu_level(unit_level "${ANTIC_HOST_TARGET}")
# ANTIC_TEST_RUNTIME is the runtime archive, which test_commands.c builds
# against. ANTIC_TEST_OPT and ANTIC_TEST_LLC are opt and llc of its bin/,
# which test_llvm_run.c runs as antic runs them.
target_compile_definitions(antic_unit_tests PRIVATE
    ANTIC_SOURCE_DIR="${PROJECT_SOURCE_DIR}" ANTI_DEV_CPU
    ANTI_CPU_LEVEL_ID=${ANTIC_CPU_ID_${unit_level}}
    ANTIC_TEST_RUNTIME="${ANTIC_RUNTIME_DIR}"
    ANTIC_TEST_OPT="${ANTIC_RUNTIME_DIR}/bin/opt${CMAKE_EXECUTABLE_SUFFIX}"
    ANTIC_TEST_LLC="${ANTIC_RUNTIME_DIR}/bin/llc${CMAKE_EXECUTABLE_SUFFIX}")
# One test per file of the unit tests, unit_<name> for test_<name>.c, each
# in a directory of its own for the files it writes.
# DESIGN: each runs through run_expect.cmake, so a group that crashes
# fails as an ordinary failure, which WILL_FAIL of tests/known-failures.txt
# expects. The status says whether every check passed, and the pattern
# takes any output.
get_target_property(unit_sources antic_unit_tests SOURCES)
foreach(source IN LISTS unit_sources)
    if(source MATCHES "^unit/test_(.+)\\.c$" AND
       NOT CMAKE_MATCH_1 STREQUAL "main")
        set(group "${CMAKE_MATCH_1}")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/unit/${group}")
        add_expect_test(unit_${group} STATUS 0 PATTERN ".*"
            DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/unit/${group}"
            COMMAND "$<TARGET_FILE:antic_unit_tests>" ${group})
    endif()
endforeach()
# The messages four groups write to the standard error, which the group
# itself does not read: the zip reader and writer, the build id of a
# program, the refused doc pages and the refused level of the driver.
foreach(group zip syms interface cpu)
    add_test(NAME unit_${group}_messages
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:antic_unit_tests>"
            "-DGROUP=${group}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/unit/${group}.err"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/unit-messages/${group}"
            -P "${ANTIC_RUNNERS}/run_unit_messages.cmake")
endforeach()

# The allocation helpers of anti when the memory is refused, in a program
# of its own, since each ends the process.
add_executable(files_oom_tests unit/test_files_oom.c)
target_link_libraries(files_oom_tests PRIVATE anti_core)
target_include_directories(files_oom_tests PRIVATE ../src/anti)
add_test(NAME unit_files_oom
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:files_oom_tests>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/files-oom"
        -P "${ANTIC_RUNNERS}/run_files_oom.cmake")

# The allocation helpers of antic when the memory is refused or a size
# overflows, in a program of its own, since each ends the process.
add_executable(alloc_oom_tests unit/test_alloc_oom.c)
target_link_libraries(alloc_oom_tests PRIVATE antic_core)
add_test(NAME unit_alloc_oom
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:alloc_oom_tests>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alloc-oom"
        -P "${ANTIC_RUNNERS}/run_alloc_oom.cmake")

antic_coverage(antic_unit_tests files_oom_tests alloc_oom_tests)

if(NOT ANTIC_TEST_LTO MATCHES "^(|full|thin)$")
    message(FATAL_ERROR "ANTIC_TEST_LTO is full, thin or empty, not ${ANTIC_TEST_LTO}")
endif()

# The signal table of the runtime, in a program of its own. The test
# starts threads, and so does the reader of the platform layer.
find_package(Threads REQUIRED)
antic_rt_sources(signal_sources signal assert atomic utf platform_posix
    platform_windows)
add_executable(rt_signal_tests unit/test_signal.c ${signal_sources})
target_link_libraries(rt_signal_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
add_test(NAME unit_signal COMMAND rt_signal_tests)

# rt.configure while another thread reads the keys, in a program of its own
# with stand-ins for the loader. The runtime of an Anti program carries no
# sanitizer, and this program does in the sanitizer builds.
antic_rt_sources(conf_sources conf inject assert toml atomic fs hash mem utf
    platform_posix platform_windows)
add_executable(rt_conf_tests unit/test_conf_race.c ${conf_sources})
target_link_libraries(rt_conf_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
target_compile_definitions(rt_conf_tests PRIVATE
    ANTIC_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME unit_conf_race COMMAND rt_conf_tests)

# M315. Object.deserialize against malformed and cut-off text, in a
# program of its own with stand-ins for the classes, the registry and the
# loader. The runtime of an Anti program carries no sanitizer, and this
# program does in the sanitizer builds.
antic_rt_sources(deserialize_sources registry object json utf f16 text cast hash
    mem assert atomic fs platform_posix platform_windows)
add_executable(rt_deserialize_tests unit/test_deserialize.c
    ${deserialize_sources})
target_link_libraries(rt_deserialize_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
add_test(NAME unit_deserialize COMMAND rt_deserialize_tests)

# The walks of src/rt/object.c over records that antic does not write, in
# a program of its own with stand-ins for the loader.
antic_rt_sources(object_sources object json utf f16 text cast hash mem assert
    atomic fs platform_posix platform_windows)
add_executable(rt_object_tests unit/test_object.c ${object_sources})
target_link_libraries(rt_object_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
add_test(NAME unit_object COMMAND rt_object_tests)

# The loader of the runtime under threads that load at once, in a program
# of its own with stand-ins for the rest of the runtime. It loads two
# libraries that each carry an empty table of a plugin.
foreach(which one two)
    add_library(plugin_table_${which} SHARED unit/plugin_table.c)
endforeach()
antic_rt_sources(plugin_sources plugin assert loaded atomic digest text toml
    utf platform_posix platform_windows object json cast mem hash)
add_executable(rt_plugin_tests unit/test_plugin_race.c ${plugin_sources})
target_link_libraries(rt_plugin_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
# Fifteen copies of the first library, each in a directory of its own,
# fill every slot beside it.
set(plugin_copies "${CMAKE_CURRENT_BINARY_DIR}/plugin-copies")
foreach(copy RANGE 1 15)
    add_custom_command(TARGET rt_plugin_tests POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${plugin_copies}/${copy}"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:plugin_table_one>"
            "${plugin_copies}/${copy}/$<TARGET_FILE_NAME:plugin_table_one>"
        VERBATIM)
endforeach()
target_compile_definitions(rt_plugin_tests PRIVATE
    "PLUGIN_ONE=\"$<TARGET_FILE:plugin_table_one>\""
    "PLUGIN_TWO=\"$<TARGET_FILE:plugin_table_two>\""
    "PLUGIN_COPIES=\"${plugin_copies}\""
    "PLUGIN_NAME=\"$<TARGET_FILE_NAME:plugin_table_one>\"")
add_dependencies(rt_plugin_tests plugin_table_one plugin_table_two)
add_test(NAME unit_plugin_race COMMAND rt_plugin_tests)

# The platform layer of the runtime on the host. Both platform files go
# in, and the one of the other system compiles to nothing. The test starts
# threads of the layer. The library of
# an empty plugin table is copied into a directory whose name is outside
# ASCII, which a loader that takes the ANSI code page cannot open.
antic_rt_sources(platform_sources assert utf platform_posix platform_windows)
add_executable(rt_platform_tests unit/test_platform.c ${platform_sources})
target_link_libraries(rt_platform_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
set(platform_plugin "${CMAKE_CURRENT_BINARY_DIR}/platform-ü")
add_custom_command(TARGET rt_platform_tests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${platform_plugin}"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:plugin_table_one>"
        "${platform_plugin}/$<TARGET_FILE_NAME:plugin_table_one>"
    VERBATIM)
target_compile_definitions(rt_platform_tests PRIVATE
    "PLUGIN_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\""
    "PLUGIN_NAME=\"$<TARGET_FILE_NAME:plugin_table_one>\"")
add_dependencies(rt_platform_tests plugin_table_one)
# The arguments after the name of the program are the ones
# test_platform.c reads back, one with a blank and one outside ASCII.
add_test(NAME unit_platform COMMAND rt_platform_tests one "two words" "ü")

# The loader against a table of a plugin with one value damaged at a time.
add_library(plugin_bad SHARED unit/plugin_bad.c)
add_executable(rt_plugin_table_tests unit/test_plugin_table.c
    ${plugin_sources})
target_link_libraries(rt_plugin_table_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
target_compile_definitions(rt_plugin_table_tests PRIVATE
    "PLUGIN_BAD=\"$<TARGET_FILE:plugin_bad>\"")
add_dependencies(rt_plugin_table_tests plugin_bad)
add_test(NAME unit_plugin_table COMMAND rt_plugin_table_tests)
# The stub of the loader in a slot that only `reflect.call` may reach, by
# Q2 of "Answers of 2026-11-09, third set", in a program of its own, since
# each case ends the process. It loads plugin_bad against an interface of
# one function more than the library was built with.
add_executable(rt_plugin_stub_tests unit/test_plugin_stub.c ${plugin_sources})
target_link_libraries(rt_plugin_stub_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
target_compile_definitions(rt_plugin_stub_tests PRIVATE
    "PLUGIN_BAD=\"$<TARGET_FILE:plugin_bad>\"")
add_dependencies(rt_plugin_stub_tests plugin_bad)
add_test(NAME unit_plugin_stub
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:rt_plugin_stub_tests>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-stub"
        -P "${ANTIC_RUNNERS}/run_plugin_stub.cmake")
# S312 and M301. The text builder, the copy of an object and the copy of
# an owned buffer when the C library refuses their memory, in a program of
# its own, since each case ends the process. The files of the runtime it
# links build with malloc and realloc named after the stand-ins of the
# test, which refuse on request.
antic_rt_sources(oom_sources text object json cast assert mem atomic utf hash
    fs platform_posix platform_windows snapshot)
add_library(rt_oom_runtime OBJECT ${oom_sources})
target_compile_definitions(rt_oom_runtime PRIVATE
    malloc=refused_malloc realloc=refused_realloc)
add_executable(rt_oom_tests unit/test_rt_oom.c
    $<TARGET_OBJECTS:rt_oom_runtime>)
target_include_directories(rt_oom_tests PRIVATE ../src/rt)
target_link_libraries(rt_oom_tests PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
add_test(NAME unit_rt_oom
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:rt_oom_tests>"
        "-DCASES=take,append,fill,append_count,fill_count,copy_buffer,dup,start,snapshot"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/rt-oom"
        -P "${ANTIC_RUNNERS}/run_rt_oom.cmake")
# T139. The listing of anti.fs when the C library refuses its memory.
add_test(NAME unit_rt_oom_fs
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:rt_oom_tests>"
        "-DCASES=fs_list"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/rt-oom-fs"
        -P "${ANTIC_RUNNERS}/run_rt_oom.cmake")
# The number of the walk order of a HashMap and the seed of the hashes when
# the system gives no random bytes. hash.c builds with anti_rt_entropy
# named after the stand-in of the test, which gives none.
antic_rt_sources(draw_sources hash)
antic_rt_sources(draw_platform_sources assert atomic utf platform_posix
    platform_windows)
add_library(rt_hash_draw_runtime OBJECT ${draw_sources})
target_compile_definitions(rt_hash_draw_runtime PRIVATE
    anti_rt_entropy=refused_entropy)
add_executable(rt_hash_draw_tests unit/test_hash_draw.c
    $<TARGET_OBJECTS:rt_hash_draw_runtime> ${draw_platform_sources})
target_include_directories(rt_hash_draw_tests PRIVATE ../src/rt)
target_link_libraries(rt_hash_draw_tests PRIVATE Threads::Threads
    ${CMAKE_DL_LIBS})
add_test(NAME unit_hash_draw COMMAND rt_hash_draw_tests)
# The programs of the runtime above compile its files themselves, so a
# coverage tree measures src/rt/ through them.
antic_coverage(rt_signal_tests rt_conf_tests rt_plugin_tests rt_object_tests
    rt_deserialize_tests rt_platform_tests rt_plugin_table_tests rt_plugin_stub_tests
    rt_oom_runtime rt_oom_tests
    rt_hash_draw_runtime rt_hash_draw_tests)

# Programs that antic builds and runs: tests/programs/, tests/std/, the
# dev objects of the standard library, the checks of a dev build, the
# traps, the runtime configuration, injection, plugins, traces, libraries
# for C, the benchmarks and the matrix.
antic_test_area(compiler runtime std)

# DESIGN: the dev objects of the standard library are compiled once per
# suite, each by the test dev_object_<name> into anti_<name>_dev of this
# directory with the fixture <name>_dev_object. A test that links one names
# the module alone, by its path under std/anti/ such as lang or
# collection/list. antic_dev_object registers the test of a module, and
# antic_dev_inputs gives the objects and the fixtures of the modules that
# have one, so the two cannot disagree.
function(antic_dev_object module)
    string(REPLACE "/" "_" name "${module}")
    if(TEST dev_object_${name})
        return()
    endif()
    add_test(NAME dev_object_${name}
        COMMAND antic --dev
                --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
                -I "${ANTIC_RUNTIME_DIR}/std"
                -o "${CMAKE_CURRENT_BINARY_DIR}/anti_${name}_dev"
                "${ANTIC_RUNTIME_DIR}/std/anti/${module}.antl")
    set_tests_properties(dev_object_${name} PROPERTIES
        FIXTURES_SETUP ${name}_dev_object)
endfunction()
foreach(module lang regex raylib graphics mem text reflect runtime collection
        collection/pool collection/tree collection/queue collection/list
        collection/deque collection/ring collection/grid collection/sorted
        collection/map collection/set collection/concurrent
        collection/synchronized)
    antic_dev_object(${module})
endforeach()

file(GLOB program_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/*.anti")
foreach(source IN LISTS program_sources)
    get_filename_component(name "${source}" NAME_WE)
    antic_program_test(program_${name}
        "${source}"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs")
endforeach()
# The first programs of the LLVM back end in dev mode, which asserts
# leaves out, since it calls the runtime from its assertions there. A
# program named llvm_* checks a result of release mode that "Defined
# results in release mode" of docs/work-order-llvm-back-end.md defines,
# such as a division by zero. It and scalar_ops build in dev mode with
# --no-checks, so the defined result stands behind each check.
foreach(name IN ITEMS return42 return_pieces deep_nesting long_float simd)
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
foreach(name IN ITEMS scalar_ops llvm_division llvm_wrap)
    antic_program_test(program_${name}_dev_no_checks
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev" "--no-checks"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev-no-checks")
endforeach()
# The program whose calls release mode makes direct, in dev mode, which
# keeps every call through a table.
antic_program_test(program_devirtualise_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/devirtualise.anti"
    OPTIONS "--dev"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# Snapshots in dev mode, where each module is an object of its own.
antic_program_test(program_snapshots_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/snapshots.anti"
    OPTIONS "--dev"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# Qualified bodies in dev mode, where every call through an interface
# reads a table this module wrote.
foreach(name IN ITEMS qualified_bodies qualified_chain qualified_single)
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
# The facts of arithmetic with the checks of a dev build in a release
# build, where the checked operations carry nsw.
antic_program_test(program_arith_facts_checks
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/arith_facts.anti"
    OPTIONS "--checks"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-checks")
# The wrapping and saturating operators, mul_high and the flags form in
# dev mode, whose checks trap on the plain operators and on none of these.
foreach(name IN ITEMS wrapping saturating compound_wrapping mul_high flags
        carry_chain variants)
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
# The two forms of a walk in dev mode, whose loops over a collection
# carry the check of its changes.
antic_program_test(program_walk_forms_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/walk_forms.anti"
    OPTIONS "--dev"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# The default `==` and hash of a class without the field lists, which
# --no-reflect drops. The compiler writes both as code.
antic_program_test(program_eq_compiled_no_reflect
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/eq_compiled.anti"
    OPTIONS "--no-reflect"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-no-reflect")
# The default to_text and type_name without the field lists, which give
# the class name as they give it with them.
antic_program_test(program_object_defaults_no_reflect
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/object_defaults.anti"
    OPTIONS "--no-reflect"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-no-reflect")
# The text of a collection of structs and of `?T` without the field
# lists, which gives the text it gives with them.
antic_program_test(std_collection_text_values_no_reflect
    "${CMAKE_CURRENT_SOURCE_DIR}/std/collection_text_values.anti"
    OPTIONS "--no-reflect"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-no-reflect")
# The default hash in dev mode, which writes it in each module apart, and
# the patterns of `for`.
foreach(name IN ITEMS hash_builtin hash_default for_patterns lent_derived
        lent_tuples owning_values destroy_locals temporaries owning_destruct
        statement_temps literal_moves variant_owning generic_moves caller_params
        owning_locals owned_buffers)
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
# The copies of generics in dev mode, which compiles each module apart and
# prints what the release build of the same program prints.
foreach(name IN ITEMS generic_copies generic_constants generic_methods
        generic_nested generic_sync generic_hooks generic_may_fail
        generic_fn_args generic_variants construct_keep_own walk_generic
        hash_generic generic_static walk_owned_parts dropped_failing
        handler_exit_temps)
    set(dev "")
    if(name STREQUAL "generic_may_fail" OR name STREQUAL "generic_fn_args" OR
       name STREQUAL "walk_generic" OR name STREQUAL "hash_generic" OR
       name STREQUAL "walk_owned_parts" OR name STREQUAL "dropped_failing" OR
       name STREQUAL "handler_exit_temps")
        set(dev lang)
    endif()
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        DEV ${dev}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
# Locking and channels in dev mode, whose checks run inside every `sync`
# block and every arm of a `select`. sync_exits fails with the errors of
# anti.lang, so its dev link names the object of anti.lang. sync_deep
# holds more locks than the order of a dev build records.
foreach(name IN ITEMS sync_exits sync_workers channels select_two
        channel_workers synchronized concurrent sync_pairs sync_operators
        lock_free_queue sync_deep)
    set(dev "")
    if(name STREQUAL "sync_exits")
        set(dev lang)
    endif()
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        DEV ${dev}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
    set_tests_properties(program_${name}_dev PROPERTIES TIMEOUT 120)
endforeach()
# The pattern literals in dev mode, where the object of each module runs
# the constructor that compiles its own literals. The link names the
# objects of anti.lang and anti.regex, whose classes the registry holds.
antic_program_test(program_pattern_literals_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/pattern_literals.anti"
    OPTIONS "--dev"
    DEV lang regex
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# The methods of `str` in dev mode, where the functions of anti.regex that
# the checker calls in their place stand in the object of anti.regex.
antic_program_test(program_pattern_replace_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/pattern_replace.anti"
    OPTIONS "--dev"
    DEV lang regex
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# The registry of the classes in dev mode, where the module that links
# writes it. The program takes its allocator from anti.mem. A dev link
# names the object of anti.mem on the command line, and that of anti.lang,
# which anti.mem imports.
antic_program_test(program_deserialize_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/deserialize.anti"
    OPTIONS "--dev"
    DEV lang mem
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
# The methods of `[]byte` and `patch` in dev mode, where the byte
# literals compile in the constructor of the program's module. The
# conversions call anti.text, whose object imports anti.mem.
foreach(name IN ITEMS pattern_bytes pattern_patch)
    antic_program_test(program_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
        OPTIONS "--dev"
        DEV lang regex text mem
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-dev")
endforeach()
# The hooks under the options that decide them. hooks.anti,
# hook_trace.anti and trace_handlers.anti run above without options,
# which is release mode. The five always-on hooks fire there and the call
# hooks do not, so each case below names an expected file of its own.
#
# hooks_super.anti calls the hook of the root from each hook of a class,
# which the call hooks and `changed` reach under --trace writes alone.
#
# The option --no-hooks drops every hook site, the always-on ones as
# well. Bare --trace turns the code marked `trace` on. The value writes
# adds the `changed` hook after a write. A pattern reaches a class that
# did not ask, and leaves the marked code alone. --no-hooks beside --trace
# drops the call hooks that --trace turned on, which gives the output of
# release.
# The value of --trace names a module as well, which reaches every class
# of it. A pattern that ends inside a segment of the module path, `hook`,
# and one of the length of the path that names another module,
# `hook_track`, reach no class. A module path and a class name,
# `hook_trace.Quiet`, reach that class alone, by item 5 of "Answers of
# 2026-11-29".
foreach(case "hooks|no_hooks|--no-hooks|hooks.no-hooks.expected"
        "hook_trace|trace|--trace|hook_trace.trace.expected"
        "hook_trace|writes|--trace,--trace,writes|hook_trace.writes.expected"
        "hook_trace|pattern|--trace,Quiet|hook_trace.pattern.expected"
        "hook_trace|module_and_class|--trace,hook_trace.Quiet|hook_trace.pattern.expected"
        "hook_trace|trace_no_hooks|--trace,--no-hooks|hook_trace.expected"
        "hook_trace|module|--trace,hook_trace|hook_trace.module.expected"
        "hook_trace|pattern_inside_a_segment|--trace,hook|hook_trace.expected"
        "hook_trace|pattern_of_another_module|--trace,hook_track|hook_trace.expected"
        "trace_handlers|traced|--trace,--trace,writes|trace_handlers.traced.expected"
        "hooks_super|writes|--trace,--trace,writes|hooks_super.writes.expected")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 source)
    list(GET parts 1 case_name)
    list(GET parts 2 case_options)
    list(GET parts 3 case_expected)
    antic_program_test(program_${source}_${case_name}
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/${source}.anti"
        OPTIONS "${case_options}"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/${case_expected}"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-hooks/${case_name}")
endforeach()
# A write to an element of an array field and to a field of a struct
# field calls `changed` with the field of the class, and a write through a
# pointer field calls none, by item 4 of "Answers of 2026-11-29".
antic_program_test(program_changed_in_place_writes
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/changed_in_place.anti"
    OPTIONS "--trace,--trace,writes"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/changed_in_place.writes.expected"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-hooks/changed_in_place_writes")
# `trace` follows the mode: a dev build runs the marked code's call hooks
# as --trace does, and --no-trace turns them off again, which gives the
# output of release.
foreach(case "dev|--dev|hook_trace.trace.expected"
        "dev_no_trace|--dev,--no-trace|hook_trace.expected")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 case_name)
    list(GET parts 1 case_options)
    list(GET parts 2 case_expected)
    antic_program_test(program_hook_trace_${case_name}
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_trace.anti"
        OPTIONS "${case_options}"
        DEV lang
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/${case_expected}"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-hooks/${case_name}")
endforeach()

# Ownership without a field list: delete, destroy and dup call the
# teardown and the copy that the compiler writes for each class.
antic_program_test(program_delete_owned_no_reflect
    "${CMAKE_CURRENT_SOURCE_DIR}/programs/delete_owned.anti"
    OPTIONS "--no-reflect"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-no-reflect")

# DESIGN: the output of program_abi_wchar follows the width and signedness
# of wchar_t, never the host. The C compiler that builds wchar.c names the
# type as i32, u32 or u16. The file abi_wchar.<type>.expected holds its
# values, and decisions.md gives the type of each target.
include(CheckCSourceCompiles)
function(abi_wchar_expected result suffix)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    list(JOIN ARGN " " CMAKE_REQUIRED_FLAGS)
    set(CMAKE_REQUIRED_QUIET ON)
    foreach(type i32 u32 u16)
        string(SUBSTRING "${type}" 1 -1 bits)
        set(signed 0)
        if(type MATCHES "^i")
            set(signed 1)
        endif()
        check_c_source_compiles("#include <stddef.h>
_Static_assert(sizeof(wchar_t) * 8 == ${bits} && ((wchar_t)-1 < 0) == ${signed}, \"\");
int abi_wchar_type;" ANTIC_WCHAR_${type}${suffix})
        if(ANTIC_WCHAR_${type}${suffix})
            set(${result} "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_wchar.${type}.expected"
                PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "wchar_t of ${CMAKE_C_COMPILER} is none of i32, u32 and u16")
endfunction()

# The same C files compiled for the emulated target, which its ABI
# programs link. The host runs them, so antic meets clang on the rules of
# x86_64 as well.
# DESIGN: the object takes no runtime library of Microsoft. On a Windows
# host CMake would add the directive of msvcrtd for a Debug build, which
# names a library the sysroot of mingw-w64 does not hold and which the
# link of the program against the sysroot then refuses.
function(abi_x86_64_object name source)
    add_library(${name} OBJECT "${source}")
    target_compile_options(${name} PRIVATE ${emulated_c_flags}
        -fno-sanitize=all ${ANTIC_REFERENCE_C_FLAGS})
    set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY "")
endfunction()

if(ANTIC_EMULATED_TARGET)
    set(emulated "${ANTIC_EMULATED_TARGET}")
    set(emulator "")
    if(ANTIC_EMULATOR)
        set(emulator EMULATOR "${ANTIC_EMULATOR}")
    endif()
    if(emulated_c_flags)
        abi_x86_64_object(abi_structs_x86_64 abi/structs.c)
        abi_x86_64_object(abi_wchar_x86_64 abi/wchar.c)
        abi_x86_64_object(abi_simd_x86_64 abi/simd.c)
        abi_x86_64_object(abi_nan_x86_64 abi/nan.c)
        abi_x86_64_object(abi_vector_fields_x86_64 abi/vector_fields.c)
        abi_x86_64_object(abi_vector_fields_wide_x86_64
            abi/vector_fields_wide.c)
        abi_x86_64_object(abi_padded_floats_x86_64 abi/padded_floats.c)
        abi_wchar_expected(abi_wchar_x86_64_expected _X86_64
            ${emulated_c_flags})
        set(abi_structs_x86_64_options "")
        set(abi_simd_x86_64_options "")
        set(abi_nan_x86_64_options "")
        set(abi_vector_fields_x86_64_options "")
        set(abi_vector_fields_wide_x86_64_options "")
        set(abi_padded_floats_x86_64_options "")
        set(abi_wchar_x86_64_options EXPECTED "${abi_wchar_x86_64_expected}")
        foreach(case structs wchar simd nan vector_fields vector_fields_wide
                padded_floats)
            antic_program_test(program_abi_${case}_${emulated}
                "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_${case}.anti"
                OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_${case}_x86_64>,,>"
                OPTIONS "${ANTIC_X86_64_OPTIONS}"
                ${abi_${case}_x86_64_options}
                ${emulator}
                WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-x86_64")
        endforeach()
        if(EXISTS "${ANTIC_RAYLIB_SOURCE}/src/raymath.h")
            abi_x86_64_object(abi_raymath_x86_64 abi/raymath.c)
            target_include_directories(abi_raymath_x86_64 PRIVATE
                "${ANTIC_RAYLIB_SOURCE}/src")
            antic_program_test(program_abi_raymath_${emulated}
                "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_raymath.anti"
                OPTIONS "${ANTIC_X86_64_OPTIONS}"
                OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_raymath_x86_64>,,>"
                EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_raymath.expected"
                ${emulator}
                WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-x86_64")
        endif()
    endif()
    # DESIGN: a program that holds anti.regex links PCRE2, which stands at
    # the default level x86-64-v3 alone, and a program below it is refused
    # at link. Rosetta runs no v3 program, so on macos-arm64 the programs
    # of patterns run on the host target alone. errors/pattern_level.anti
    # holds the refusal.
    set(emulated_sources ${program_sources})
    if(emulated STREQUAL "macos-x86_64")
        list(FILTER emulated_sources EXCLUDE REGEX "/(pattern_[a-z]+|regex_compile|eq_handles)\\.anti$")
    endif()
    foreach(source IN LISTS emulated_sources)
        get_filename_component(name "${source}" NAME_WE)
        antic_program_test(program_${name}_${emulated}
            "${source}"
            OPTIONS "${ANTIC_X86_64_OPTIONS}"
            ${emulator}
            WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-x86_64")
    endforeach()
    # anti.math on the emulated target, against the expected file of the
    # host, so both processors give the same bits for every function, by
    # Q2 of "Answers of 2026-11-06". On the Mac that is macos-x86_64 at v1
    # under Rosetta, where the four roundings call the libm of musl.
    foreach(name math math_constant)
        antic_program_test(std_${name}_${emulated}
            "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
            OPTIONS "${ANTIC_X86_64_OPTIONS}"
            EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.expected"
            ${emulator}
            WORK "${CMAKE_CURRENT_BINARY_DIR}/std-x86_64")
    endforeach()
    # One NaN on every target, by Q1 of "Answers of 2026-11-06, fourth
    # set". The programs of tests/matrix that read the bits of a NaN run on
    # the emulated target as well, against the expected file of the host.
    # On the Mac that is macos-x86_64 at v1 under Rosetta, whose NaN of an
    # invalid operation has the sign the canonical one lacks. A library
    # <name>_lib.anti is no program.
    file(GLOB nan_sources CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/matrix/values_nan_*.anti")
    list(FILTER nan_sources EXCLUDE REGEX "_lib\\.anti$")
    foreach(source IN LISTS nan_sources)
        get_filename_component(name "${source}" NAME_WE)
        antic_program_test(matrix_${name}_release_${emulated}
            "${source}"
            OPTIONS "${ANTIC_X86_64_OPTIONS}"
            EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/matrix/${name}.expected"
            ${emulator}
            WORK "${CMAKE_CURRENT_BINARY_DIR}/matrix-x86_64")
    endforeach()
    # The programs of dev mode above, and those of the wide operations.
    foreach(name IN ITEMS return42 return_pieces deep_nesting long_float simd
            flags saturating mul_high carry_chain wrapping)
        antic_program_test(program_${name}_dev_${emulated}
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
            OPTIONS "${ANTIC_X86_64_OPTIONS},--dev"
            ${emulator}
            WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-x86_64-dev")
    endforeach()
    foreach(name IN ITEMS scalar_ops llvm_division llvm_wrap)
        antic_program_test(program_${name}_dev_no_checks_${emulated}
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/${name}.anti"
            OPTIONS "${ANTIC_X86_64_OPTIONS},--dev,--no-checks"
            ${emulator}
            WORK "${CMAKE_CURRENT_BINARY_DIR}/programs-x86_64-dev-no-checks")
    endforeach()
    set_tests_properties(program_args_${emulated} PROPERTIES
        ENVIRONMENT "ANTI_TEST_GREETING=héllo")
    set_tests_properties(program_nullable_${emulated} PROPERTIES
        ENVIRONMENT "ANTI_TEST_NULLABLE=set from C")
    foreach(name IN ITEMS sync_exits sync_workers channels select_two
            channel_workers parallel_join synchronized concurrent sync_pairs
        lock_free_queue)
        set_tests_properties(program_${name}_${emulated} PROPERTIES
            TIMEOUT 120)
    endforeach()
    set_tests_properties(program_by_unsigned_${emulated} PROPERTIES
        TIMEOUT 60)
    # DESIGN: the runtime of AddressSanitizer for x86_64 runs under
    # Rosetta, so the Mac runs the programs of --memory-checks for
    # macos-x86_64 that link at v1. traps/memory_checks.anti stays out,
    # since its clean case compiles a pattern literal and anti.regex is
    # built for x86-64-v3 alone. qemu-x86_64 and the x64 emulation of
    # Windows stop that runtime, as the block after memory_checks says.
    if(emulated STREQUAL "macos-x86_64")
        add_test(NAME memory_checks_list_${emulated}
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks_list.anti"
                "-DOPTIONS=${ANTIC_X86_64_OPTIONS}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/memory-checks-x86_64"
                "-DHOST=${ANTIC_HOST_TARGET}"
                -P "${ANTIC_RUNNERS}/run_memory_checks_list.cmake")
        antic_program_test(std_builder_room_memory_checks_${emulated}
            "${CMAKE_CURRENT_SOURCE_DIR}/std/builder_room.anti"
            OPTIONS "${ANTIC_X86_64_OPTIONS},--memory-checks"
            WORK "${CMAKE_CURRENT_BINARY_DIR}/memory-checks-x86_64")
        set_tests_properties(memory_checks_list_${emulated}
            std_builder_room_memory_checks_${emulated} PROPERTIES TIMEOUT 120
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endif()
endif()

# The environment variable that tests/programs/args.anti looks for.
set_tests_properties(program_args PROPERTIES
    ENVIRONMENT "ANTI_TEST_GREETING=héllo")

# The `?*byte` that tests/programs/nullable.anti reads from getenv.
set_tests_properties(program_nullable PROPERTIES
    ENVIRONMENT "ANTI_TEST_NULLABLE=set from C")

# macOS malloc fills fresh memory with 0xaa under MallocScribble, so an
# element of `alloc(T, n)` in tests/programs/alloc_owning.anti that the
# compiler failed to zero holds a table there, as the heap of the Linux VM
# gave it one. Other systems ignore the variable.
set_tests_properties(program_alloc_owning PROPERTIES
    ENVIRONMENT "MallocScribble=1")
if(ANTIC_EMULATED_TARGET)
    set_tests_properties(program_alloc_owning_${ANTIC_EMULATED_TARGET}
        PROPERTIES ENVIRONMENT "MallocScribble=1")
endif()

# The workers of tests/programs/channel_workers.anti wait on each other, so
# each needs a thread of the pool. Its .args file passes --anti.threads=4,
# which every run of the program takes. A program that leaves a mutex
# locked, a channel waiting or a waiter of the pool asleep stops, and the
# timeout reports it. tests/programs/parallel_join.anti passes
# --anti.threads=6 for the joiner, the job it waits for and a chunk.
foreach(name IN ITEMS sync_exits sync_workers channels select_two
        channel_workers parallel_join synchronized concurrent sync_pairs
        lock_free_queue)
    set_tests_properties(program_${name} PROPERTIES TIMEOUT 120)
endforeach()

# A step that reads as negative walks tests/programs/by_unsigned.anti in
# a loop without end, and the timeout reports it.
set_tests_properties(program_by_unsigned PROPERTIES TIMEOUT 60)

# The modules of the standard library in src/std/, which the build writes as
# library files into std/ of the runtime archive. Each test program imports
# one of them.
file(GLOB std_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/std/*.anti")
# A program whose output follows the Win32 errors of Windows brings
# NAME.win32.expected for the Windows targets, and one whose output names
# the C libraries of musl brings NAME.musl.expected for the Linux hosts,
# whose programs link musl. One whose output follows
# the inlining of release mode brings NAME.lto.expected for the suite
# behind ANTIC_TEST_LTO, where the LTO of lld inlines across the runtime
# and the program as well. A trace then names the caller, as the entry on
# the inlining of release mode in docs/decisions.md says.
foreach(source IN LISTS std_sources)
    get_filename_component(name "${source}" NAME_WE)
    # The programs of anti.graphics stand in a list of their own below,
    # since most of them build with an option and one opens a window.
    if(name MATCHES "^graphics_")
        continue()
    endif()
    set(expected "")
    set(win32_expected "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.win32.expected")
    set(lto_expected "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.lto.expected")
    set(musl_expected "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.musl.expected")
    if(ANTIC_HOST_OS STREQUAL "windows" AND EXISTS "${win32_expected}")
        set(expected EXPECTED "${win32_expected}")
    endif()
    if(ANTIC_HOST_OS STREQUAL "linux" AND EXISTS "${musl_expected}")
        set(expected EXPECTED "${musl_expected}")
    endif()
    if(ANTIC_TEST_LTO AND EXISTS "${lto_expected}")
        set(expected EXPECTED "${lto_expected}")
    endif()
    antic_program_test(std_${name}
        "${source}"
        ${expected}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std")
endforeach()
# anti.raylib in dev mode, where the link names the dev object of the
# binding and takes raylib, miniaudio and the system libraries of raylib
# as the release build does.
antic_program_test(std_raylib_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/raylib.anti"
    OPTIONS "--dev"
    DEV lang raylib
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
# raymath, rcamera and rlgl of anti.raylib in dev mode, by Q4 of "Answers
# of 2026-11-01" in docs/decisions.md.
antic_program_test(std_raylib_math_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/raylib_math.anti"
    OPTIONS "--dev"
    DEV lang raylib
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
# anti.math in dev mode, where every call is the call of a copy in the
# program, against the reference values of the release build. The libm of
# musl stands in the runtime, which the dev link takes as well.
foreach(name math math_constant)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti")
    antic_dev_imports(modules "${source}")
    foreach(module IN LISTS modules)
        antic_dev_object(${module})
    endforeach()
    antic_program_test(std_${name}_dev "${source}"
        OPTIONS "--dev"
        DEV ${modules}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()

# anti.graphics through the Recorder, in release mode and in dev mode, with
# --memory-checks below. graphics_hello opens a window, so the suite links it
# alone, as graphics_link_<target> of src/native/raylib.cmake does for every
# target. graphics_tree and graphics_colors draw without a window. The
# others open one, and the build gives it the Recorder with --inject, as
# `[inject.test]` gives it to `anti test`.
set(ANTIC_GRAPHICS_RECORDER
    "--inject,anti.graphics.Display=anti.graphics.Recorder.shared")
set(antic_graphics_programs tree colors recorder thread window window_flags)
set(antic_graphics_injected recorder thread allocations window window_flags)
foreach(name IN LISTS antic_graphics_programs)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_${name}.anti")
    set(options "")
    if(name IN_LIST antic_graphics_injected)
        set(options "${ANTIC_GRAPHICS_RECORDER}")
    endif()
    antic_dev_imports(modules "${source}")
    foreach(module IN LISTS modules)
        antic_dev_object(${module})
    endforeach()
    antic_program_test(std_graphics_${name} "${source}"
        OPTIONS ${options}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-graphics")
    antic_program_test(std_graphics_${name}_dev "${source}"
        OPTIONS "--dev" ${options}
        DEV ${modules}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-graphics-dev")
endforeach()

# A hidden window of raylib with FLAG_WINDOW_HIGHDPI off, on the screen of
# the Mac alone, T217 of docs/audit/tests-findings.md. The Linux and Windows
# hosts of the suite may have no display. Both tests of a hidden window stay
# in the suite, by Q1 of "Answers of 2026-11-09, second set" in
# docs/decisions.md.
if(ANTIC_HOST_OS STREQUAL "macos")
    antic_program_test(std_graphics_hidpi_off
        "${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_hidpi_off.anti"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-graphics")
    # The sizes in screen points that raylib gives a hidden window, with the
    # query of the monitor before the window opens.
    antic_program_test(std_graphics_window_points
        "${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_window_points.anti"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-graphics")
endif()

# The cases of fault injection of tests/programs/ and tests/std/. A file
# <name>.faults beside <name>.anti holds one case per line, its name and
# the value of ANTI_FAULT, which makes a call of the system fail in the
# runtime of runtime-faults/, see src/rt/fault.h:
#
#   open_refused open:1:EACCES
#
# The case runs the program against that runtime as
# <kind>_<name>_fault_<case>, and compares its status and its standard
# output with <name>.<case>.expected and its whole standard error with
# <name>.<case>.err, which a case whose program writes nothing there
# leaves out. A tree of ANTIC_FAULTS alone builds the runtime, see
# tools/faults.cmake. The program builds with --lto none, since the
# runtime of runtime-faults/ is no bitcode. The words after the value
# change the run of a case. `dev` builds the program in dev mode instead,
# linked with the dev objects of the modules of the standard library it
# imports, as a program of tests/matrix is. `g` builds it with -g, so a
# trace reads its lines from the object. A word NAME=value sets a
# variable of the environment of the program, and a word that starts with
# `--` is an argument of the program after those of <name>.args:
#
#   order_memory alloc:5:ENOMEM dev
#   object_memory alloc:17:ENOMEM dev g
#   conf_path_memory alloc:5:ENOMEM ANTI_CONF=none.toml
#   option_memory alloc:5:ENOMEM --anti.threads=2
if(ANTIC_FAULTS)
    foreach(kind programs std)
        set(prefix ${kind})
        if(kind STREQUAL "programs")
            set(prefix program)
        endif()
        file(GLOB fault_lists CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/${kind}/*.faults")
        foreach(list IN LISTS fault_lists)
            get_filename_component(name "${list}" NAME_WE)
            # A new case of a list configures the tree again, as one of
            # tests/plugin/<host>.faults does, by item 11 of "Answers of
            # 2026-11-29".
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                         "${list}")
            file(STRINGS "${list}" cases REGEX "^[^#]")
            foreach(line IN LISTS cases)
                set(entry "[a-z]+:[0-9]+:[A-Z]+")
                if(NOT line MATCHES
                   "^([a-z0-9_]+) (${entry}(,${entry})*)(( [^ ,]+)*)$")
                    message(FATAL_ERROR "${list}: `${line}` is no "
                                        "<case> <kind>:<n>:<error>")
                endif()
                set(case "${CMAKE_MATCH_1}")
                set(fault "${CMAKE_MATCH_2}")
                string(REGEX MATCHALL "[^ ]+" words "${CMAKE_MATCH_4}")
                set(options "--lto,none")
                set(objects "")
                set(fixtures "")
                set(dev OFF)
                set(debug OFF)
                set(environment "")
                set(arguments "")
                foreach(word IN LISTS words)
                    if(word STREQUAL "dev")
                        set(dev ON)
                    elseif(word STREQUAL "g")
                        set(debug ON)
                    elseif(word MATCHES "^[A-Z_]+=")
                        list(APPEND environment "${word}")
                    elseif(word MATCHES "^--")
                        list(APPEND arguments "${word}")
                    else()
                        message(FATAL_ERROR "${list}: `${word}` is no dev, "
                                            "g, NAME=value or --argument")
                    endif()
                endforeach()
                list(JOIN environment "," environment)
                list(JOIN arguments "," arguments)
                if(dev)
                    set(source "${CMAKE_CURRENT_SOURCE_DIR}/${kind}/${name}.anti")
                    set_property(DIRECTORY APPEND PROPERTY
                                 CMAKE_CONFIGURE_DEPENDS "${source}")
                    antic_dev_imports(modules "${source}")
                    foreach(module IN LISTS modules)
                        antic_dev_object(${module})
                    endforeach()
                    antic_dev_inputs(objects fixtures ${modules})
                    list(JOIN objects "," objects)
                    set(options "--dev")
                endif()
                if(debug)
                    string(APPEND options ",-g")
                endif()
                set(base "${CMAKE_CURRENT_SOURCE_DIR}/${kind}/${name}.${case}")
                set(errors "")
                if(EXISTS "${base}.err")
                    set(errors "-DERRORS=${base}.err")
                endif()
                add_test(NAME ${prefix}_${name}_fault_${case}
                    COMMAND "${CMAKE_COMMAND}"
                        "-DANTIC=$<TARGET_FILE:antic>"
                        "-DRUNTIME=${ANTIC_FAULTS_RUNTIME_DIR}"
                        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/${kind}/${name}.anti"
                        "-DOPTIONS=${options}"
                        "-DOBJECTS=${objects}"
                        "-DEXPECTED=${base}.expected"
                        "-DFAULT=${fault}"
                        "-DENVIRONMENT=${environment}"
                        "-DARGUMENTS=${arguments}"
                        ${errors}
                        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/faults/${name}-${case}"
                        -P "${ANTIC_RUNNERS}/run_program.cmake")
                if(fixtures)
                    set_tests_properties(${prefix}_${name}_fault_${case}
                        PROPERTIES FIXTURES_REQUIRED "${fixtures}")
                endif()
            endforeach()
        endforeach()
    endforeach()
endif()

# Every .anti file under src/std/anti/collection/ is a module the build
# compiles by itself, after the modules it imports.
add_test(NAME std_collection_modules
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-collection-modules"
        -P "${ANTIC_RUNNERS}/run_std_collection_modules.cmake")

# The parts every collection shares in dev mode. The copies of the
# generics of anti.collection come from its library file into the module
# of the program, and the link names an object of each module it imports.
set(collection_dev lang mem text collection)
antic_program_test(std_collection_parts_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/collection_parts.anti"
    OPTIONS "--dev"
    DEV ${collection_dev}
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")

# The copies of the failures of anti.collection in dev mode and under
# --memory-checks, which reports a read of the bytes of a message after the
# error that made them is gone.
antic_program_test(std_error_copies_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/error_copies.anti"
    OPTIONS "--dev"
    DEV ${collection_dev} collection/pool
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
antic_program_test(std_error_copies_memory_checks
    "${CMAKE_CURRENT_SOURCE_DIR}/std/error_copies.anti"
    OPTIONS --memory-checks
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks")
# A copy of a file sink of anti.log under --memory-checks, which reports a
# write to the file after the original closed it.
antic_program_test(std_file_sink_dup_memory_checks
    "${CMAKE_CURRENT_SOURCE_DIR}/std/file_sink_dup.anti"
    OPTIONS --memory-checks
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks")
if(ANTIC_HOST_TARGET STREQUAL "windows-arm64")
    set_tests_properties(std_error_copies_memory_checks
        std_file_sink_dup_memory_checks PROPERTIES DISABLED TRUE)
endif()

# The collections on handles and the heap and the sequences in dev mode,
# and copies of collections that fields of the program reach.
# Each module below anti.collection writes an object of its own, and a
# program links the objects of every module it reaches.
foreach(case "pool|pool" "tree|pool,tree" "queue|queue" "list|list"
        "deque|deque" "ring|ring" "grid|grid" "fields|list,map,pool")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 modules)
    string(REPLACE "," ";" modules "${modules}")
    list(TRANSFORM modules PREPEND "collection/")
    antic_program_test(std_collection_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/collection_${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} ${modules}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# Shared<T> in dev mode. Its copies come from the library file of anti.mem
# into the module of the program, beside those of anti.collection.
antic_program_test(std_shared_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/shared.anti"
    OPTIONS "--dev"
    DEV ${collection_dev}
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
# The sorted collections in dev mode, whose copies come from the library
# file of anti.collection.sorted and whose base comes from anti.collection.
# The link names no object of anti.reflect, which no collection imports.
foreach(name IN ITEMS sorted_map sorted_set sorted_order sorted_trap)
    antic_program_test(std_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} collection/sorted
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# The maps of anti.collection.map and the sets of anti.collection.set in
# dev mode, with the object of each module beside those of the modules it
# imports. The sets stand on the tables of the maps.
foreach(name IN ITEMS map map_tuple hash_map set hash_set map_growth)
    antic_program_test(std_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} collection/map collection/set
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# The collections threads share, of anti.collection.concurrent, in dev
# mode, and the copy of the walk they share with the synchronized ones. The
# module stands on the maps, so the link names their object.
foreach(name IN ITEMS concurrent_map concurrent_map_threads
        concurrent_map_equal spsc_ring spsc_ring_threads snapshot_dup)
    antic_program_test(std_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} collection/map collection/concurrent
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# The collections behind one lock each, of anti.collection.synchronized, in
# dev mode. The module stands on the list, the maps, the sets and the pool,
# so the link names the object of each.
foreach(name IN ITEMS sync_list sync_list_threads sync_map sync_map_threads
        sync_set sync_set_threads sync_pool sync_pool_threads sync_equal)
    antic_program_test(std_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} collection/list collection/map collection/set
            collection/pool collection/synchronized
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# A change that rewrites the key of an entry, in both kinds of thread-safe
# map, in dev mode.
antic_program_test(std_map_key_rewrite_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/std/map_key_rewrite.anti"
    OPTIONS "--dev"
    DEV ${collection_dev} collection/list collection/map collection/set
        collection/pool collection/concurrent collection/synchronized
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
# `dup` and the hash of every collection in dev mode. Each program holds
# every collection, so the link names the object of every collection
# module.
foreach(name IN ITEMS dup hash equals)
    antic_program_test(std_collection_${name}_dev
        "${CMAKE_CURRENT_SOURCE_DIR}/std/collection_${name}.anti"
        OPTIONS "--dev"
        DEV ${collection_dev} collection/list collection/deque
            collection/ring collection/grid collection/map collection/set
            collection/sorted collection/pool collection/tree
            collection/queue collection/concurrent
        WORK "${CMAKE_CURRENT_BINARY_DIR}/std-dev")
endforeach()
# The runs with threads spin while the ring is full or empty and wait on the
# locks of the maps and of the synchronized collections. A side that stops
# for good leaves the other spinning or waiting, and the timeout reports it.
foreach(name IN ITEMS std_concurrent_map_threads std_spsc_ring_threads
        std_concurrent_map_threads_dev std_spsc_ring_threads_dev
        std_concurrent_map_equal std_concurrent_map_equal_dev)
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
endforeach()
foreach(kind IN ITEMS list map set pool)
    set_tests_properties(std_sync_${kind}_threads std_sync_${kind}_threads_dev
        PROPERTIES TIMEOUT 120)
endforeach()
set_tests_properties(std_sync_equal std_sync_equal_dev PROPERTIES TIMEOUT 120)

# The three directory functions of anti.os fail when the
# environment names no home, and the message names the variable that is
# absent. The same program runs a second time without those variables,
# and reads the failure rather than a directory.
set(no_home "${CMAKE_CURRENT_SOURCE_DIR}/std/userdirs-no-home.expected")
if(ANTIC_HOST_OS STREQUAL "windows")
    set(no_home "${CMAKE_CURRENT_SOURCE_DIR}/std/userdirs-no-home.win32.expected")
endif()
antic_program_test(std_userdirs_no_home
    "${CMAKE_CURRENT_SOURCE_DIR}/std/userdirs.anti"
    EXPECTED "${no_home}"
    UNSET "HOME,LOCALAPPDATA,XDG_CONFIG_HOME,XDG_DATA_HOME,XDG_CACHE_HOME"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/std-no-home")

# The roots that tests/std/userdirs.anti reads. The environment of the
# test holds them, so one expected output stands on every machine. A
# Windows host reads LOCALAPPDATA alone and no XDG variable, and the two
# expected files differ by that.
set_tests_properties(std_userdirs PROPERTIES ENVIRONMENT
    "XDG_CONFIG_HOME=/conf;XDG_DATA_HOME=/data;XDG_CACHE_HOME=/tmp/cache;LOCALAPPDATA=C:\\Users\\Test\\AppData\\Local")

# Struct passing checked against C: the functions of tests/abi/structs.c,
# compiled by the C compiler of the build, take and return structs by value.
add_library(abi_structs OBJECT abi/structs.c)
set_target_properties(abi_structs PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_structs PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_structs PRIVATE -mmacosx-version-min=11.0)
endif()
# Anti programs link these objects without a sanitizer runtime, like the
# runtime library itself.
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_structs PRIVATE -fno-sanitize=all)
endif()
antic_program_test(program_abi_structs
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_structs.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_structs>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")

# Simd structs against C: the functions of tests/abi/simd.c take and
# return the vector types of C by value.
add_library(abi_simd OBJECT abi/simd.c)
set_target_properties(abi_simd PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_simd PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_simd PRIVATE -mmacosx-version-min=11.0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_simd PRIVATE -fno-sanitize=all)
endif()
antic_program_test(program_abi_simd
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_simd.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_simd>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")

# Structs of simd structs of 16 bytes and structs of floats whose align(N)
# leaves bytes after them, against C: the functions of
# tests/abi/vector_fields.c, tests/abi/vector_fields_wide.c and
# tests/abi/padded_floats.c take and return them by value.
foreach(case vector_fields vector_fields_wide padded_floats)
    add_library(abi_${case} OBJECT abi/${case}.c)
    set_target_properties(abi_${case} PROPERTIES MSVC_RUNTIME_LIBRARY "")
    target_compile_options(abi_${case} PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
    if(ANTIC_HOST_OS STREQUAL "macos")
        target_compile_options(abi_${case} PRIVATE -mmacosx-version-min=11.0)
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(abi_${case} PRIVATE -fno-sanitize=all)
    endif()
    antic_program_test(program_abi_${case}
        "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_${case}.anti"
        OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_${case}>,,>"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")
endforeach()

# M302. The message of a SystemError keeps its text after the next error
# of its thread. tests/abi/system_error.c sets the codes each error reads.
add_library(abi_system_error OBJECT abi/system_error.c)
set_target_properties(abi_system_error PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_system_error PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_system_error PRIVATE -mmacosx-version-min=11.0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_system_error PRIVATE -fno-sanitize=all)
endif()
antic_program_test(program_abi_system_error
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_system_error.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_system_error>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")

add_library(abi_wchar OBJECT abi/wchar.c)
set_target_properties(abi_wchar PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_wchar PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_wchar PRIVATE -mmacosx-version-min=11.0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_wchar PRIVATE -fno-sanitize=all)
endif()
abi_wchar_expected(abi_wchar_expected "")
antic_program_test(program_abi_wchar
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_wchar.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_wchar>,,>"
    EXPECTED "${abi_wchar_expected}"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")

# Every C type against C, in both directions: the functions of
# tests/abi/ctypes.c take and return each of `c_char` to `c_wchar`,
# `c_float` and `c_double`, and call the functions the program exports. The
# program runs as a release build, as a dev build and under
# --memory-checks, with one expected output.
add_library(abi_ctypes OBJECT abi/ctypes.c)
set_target_properties(abi_ctypes PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_ctypes PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_ctypes PRIVATE -mmacosx-version-min=11.0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_ctypes PRIVATE -fno-sanitize=all)
endif()
antic_program_test(program_abi_ctypes
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_ctypes.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_ctypes>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")
antic_program_test(program_abi_ctypes_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_ctypes.anti"
    OPTIONS --dev
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_ctypes>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-dev")
antic_program_test(program_abi_ctypes_memory_checks
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_ctypes.anti"
    OPTIONS --memory-checks
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_ctypes>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-memory-checks")

# One NaN on every target across the boundary to C, by Q1 of "Answers of
# 2026-11-06, fourth set": tests/abi/nan.c reads the bits of every float
# the program hands it and of every float the program gives back to it.
# The program runs as a release build, as a dev build and under
# --memory-checks, with one expected output.
add_library(abi_nan OBJECT abi/nan.c)
set_target_properties(abi_nan PROPERTIES MSVC_RUNTIME_LIBRARY "")
target_compile_options(abi_nan PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
if(ANTIC_HOST_OS STREQUAL "macos")
    target_compile_options(abi_nan PRIVATE -mmacosx-version-min=11.0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abi_nan PRIVATE -fno-sanitize=all)
endif()
antic_program_test(program_abi_nan
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_nan.anti"
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_nan>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")
antic_program_test(program_abi_nan_dev
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_nan.anti"
    OPTIONS --dev
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_nan>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-dev")
antic_program_test(program_abi_nan_memory_checks
    "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_nan.anti"
    OPTIONS --memory-checks
    OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_nan>,,>"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/abi-memory-checks")
if(ANTIC_HOST_TARGET STREQUAL "windows-arm64")
    set_tests_properties(program_abi_nan_memory_checks PROPERTIES
        DISABLED TRUE)
endif()

antic_test_area(compiler runtime std tool)
# The `tests` block of a module of the standard library. The module
# imports other modules, so the dev run links an object of each.
add_test(NAME std_tests_trace
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSTD=${CMAKE_SOURCE_DIR}/src/std"
        "-DSOURCE=${ANTIC_STD_SOURCE_DIR}/trace.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-tests-trace"
        -P "${ANTIC_RUNNERS}/run_std_tests.cmake")
antic_test_area(compiler runtime std)

add_test(NAME check_cpu
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-cpu"
            -P "${ANTIC_RUNNERS}/run_check_cpu.cmake")

# A small raylib binding: the raymath functions of the pinned raylib
# release, which src/native/raylib-source.cmake fetches.
if(EXISTS "${ANTIC_RAYLIB_SOURCE}/src/raymath.h")
    add_library(abi_raymath OBJECT abi/raymath.c)
    set_target_properties(abi_raymath PROPERTIES MSVC_RUNTIME_LIBRARY "")
    target_compile_options(abi_raymath PRIVATE ${ANTIC_REFERENCE_C_FLAGS})
    target_include_directories(abi_raymath PRIVATE "${ANTIC_RAYLIB_SOURCE}/src")
    if(ANTIC_HOST_OS STREQUAL "macos")
        target_compile_options(abi_raymath PRIVATE -mmacosx-version-min=11.0)
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(abi_raymath PRIVATE -fno-sanitize=all)
    endif()
    # DESIGN: one expected file serves every target. The values that once
    # differed between hosts came from a multiply and an add that clang
    # fused on arm64, and the reference C fuses none now.
    set(raymath_expected
        "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_raymath.expected")
    antic_program_test(program_abi_raymath
        "${CMAKE_CURRENT_SOURCE_DIR}/abi/abi_raymath.anti"
        OBJECTS "$<JOIN:$<TARGET_OBJECTS:abi_raymath>,,>"
        EXPECTED "${raymath_expected}"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/abi")
else()
    # Fail rather than skip, so a missing raylib cannot pass unnoticed.
    add_test(NAME program_abi_raymath
        COMMAND "${CMAKE_COMMAND}" -E echo
            "raylib not found in ${ANTIC_RAYLIB_SOURCE}")
    set_tests_properties(program_abi_raymath PROPERTIES
        FAIL_REGULAR_EXPRESSION "raylib not found")
endif()

# The platform linker of the host links return42.anti.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    antic_program_test(program_platform_linker
        "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        OPTIONS "--linker,platform"
        WORK "${CMAKE_CURRENT_BINARY_DIR}/platform")
endif()

# The line a static library for C prints names what a C program links
# beside the archive. A module that imports `anti.regex` needs its glue
# and PCRE2 after it, as the link of a program of Anti takes them, by
# "Static library" of docs/libraries-for-c.md (T146).
add_expect_test(clib_regex_link_line STATUS 0
    PATTERN "^(cc main\\.c )?.*libmatcher\\.a .*anti_rt_regex\\.(a|lib) .*pcre2-8\\.(a|lib)"
    COMMAND "$<TARGET_FILE:antic>" --lib static
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/libmatcher.a"
            "${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/matcher.anti")

# A module that imports `anti.raylib` needs raylib, miniaudio and the
# system libraries of raylib after it, as the link of a program takes them.
if(ANTIC_HOST_OS STREQUAL "macos")
    set(clib_raylib_system "-framework Cocoa")
elseif(ANTIC_HOST_OS STREQUAL "linux")
    set(clib_raylib_system "-lX11")
else()
    set(clib_raylib_system "user32\\.lib")
endif()
add_expect_test(clib_raylib_link_line STATUS 0
    PATTERN "^(cc main\\.c )?.*libwindow\\.a .*raylib\\.(a|lib) .*miniaudio\\.(a|lib) .*${clib_raylib_system}"
    COMMAND "$<TARGET_FILE:antic>" --lib static
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/libwindow.a"
            "${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/window.anti")

# The five behaviours of `assert`: a release build without it, a forced
# build with it, dev mode keeping it and --no-asserts dropping it.
add_test(NAME asserts
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/asserts.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/asserts"
        -P "${ANTIC_RUNNERS}/run_asserts.cmake")

# Every dev-mode check: bounds, overflow, a narrowing `as`, division,
# shifts and a walk of a collection that changes, one test per program in
# a build that keeps the check and a build that drops it. A program whose
# operation traps by itself without the check is built in release mode and
# not run, which runs gives as OFF. DEV names the modules whose dev objects
# the dev build links. checks_override runs the options that decide
# instead of the mode.
function(antic_check_test name phrase pattern runs)
    cmake_parse_arguments(PARSE_ARGV 4 arg "" "" "DEV")
    antic_dev_inputs(objects fixtures ${arg_DEV})
    list(JOIN objects "," objects)
    add_test(NAME check_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/${name}.anti"
            "-DPHRASE=${phrase}"
            "-DPATTERN=${pattern}"
            "-DRUNS=${runs}"
            "-DOBJECTS=${objects}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/checks"
            -P "${ANTIC_RUNNERS}/run_check.cmake")
    if(fixtures)
        set_property(TEST check_${name} PROPERTY FIXTURES_REQUIRED ${fixtures})
    endif()
endfunction()
antic_check_test(bounds_array "index out of bounds"
    "bounds_array\\.anti:[0-9]+: index out of bounds: index 5, length 4"
    ON)
antic_check_test(bounds_slice "index out of bounds"
    "bounds_slice\\.anti:[0-9]+: index out of bounds: index 4, length 2"
    ON)
antic_check_test(bounds_simd "index out of bounds"
    "bounds_simd\\.anti:[0-9]+: index out of bounds: index 7, length 6"
    ON)
antic_check_test(bounds_simd_one_lane "index out of bounds"
    "bounds_simd_one_lane\\.anti:[0-9]+: index out of bounds: index 3, length 3"
    ON)
antic_check_test(bounds_str "index out of bounds"
    "bounds_str\\.anti:[0-9]+: index out of bounds: index 7, length 3"
    ON)
antic_check_test(bounds_unproved "index out of bounds"
    "bounds_unproved\\.anti:[0-9]+: index out of bounds: index 4, length 4"
    ON)
antic_check_test(overflow_add "overflow in"
    "overflow_add\\.anti:[0-9]+: overflow in \\+: left 9223372036854775807, right 1"
    ON)
antic_check_test(overflow_sub "overflow in"
    "overflow_sub\\.anti:[0-9]+: overflow in -: left -9223372036854775807, right 2"
    ON)
antic_check_test(overflow_mul "overflow in"
    "overflow_mul\\.anti:[0-9]+: overflow in \\*: left 4000000000, right 4000000000"
    ON)
antic_check_test(overflow_mul32 "overflow in"
    "overflow_mul32\\.anti:[0-9]+: overflow in \\*: left 100000, right 100000"
    ON)
antic_check_test(overflow_carry "overflow in"
    "overflow_carry\\.anti:[0-9]+: overflow in \\+: left 9223372036854775806, right 1"
    ON)
antic_check_test(overflow_borrow "overflow in"
    "overflow_borrow\\.anti:[0-9]+: overflow in -: left -9223372036854775807, right 1"
    ON)
antic_check_test(narrow "out of range"
    "narrow\\.anti:[0-9]+: value out of range for i8: value 300"
    ON)
antic_check_test(narrow_sign "out of range"
    "narrow_sign\\.anti:[0-9]+: value out of range for u64: value -1"
    ON)
antic_check_test(narrow_char "out of range"
    "narrow_char\\.anti:[0-9]+: value out of range for char: value 1114112"
    ON)
antic_check_test(narrow_surrogate "out of range"
    "narrow_surrogate\\.anti:[0-9]+: value out of range for char: value 55296"
    ON)
antic_check_test(narrow_enum "not declared by"
    "narrow_enum\\.anti:[0-9]+: value not declared by Kind: value 7"
    ON)
antic_check_test(narrow_enum_from_u64 "not declared by"
    "narrow_enum_from_u64\\.anti:[0-9]+: value not declared by Offset: value 18446744073709551615"
    ON)
antic_check_test(narrow_enum_from_negative "not declared by"
    "narrow_enum_from_negative\\.anti:[0-9]+: value not declared by Mask: value -1"
    ON)
antic_check_test(narrow_enum_without_values "not declared by"
    "narrow_enum_without_values\\.anti:[0-9]+: value not declared by Nothing: value 0"
    ON)
antic_check_test(divide "division by zero"
    "divide\\.anti:[0-9]+: division by zero in /: left 10"
    OFF)
antic_check_test(remainder "division by zero"
    "remainder\\.anti:[0-9]+: division by zero in %: left 10"
    OFF)
antic_check_test(shift_wide "shift count out of range"
    "shift_wide\\.anti:[0-9]+: shift count out of range for <<: count 64, width 64"
    ON)
antic_check_test(shift_negative "shift count out of range"
    "shift_negative\\.anti:[0-9]+: shift count out of range for >>: count -1, width 64"
    ON)
# R087 of "Rules of 2026-10-13": a count of chunks below zero.
antic_check_test(parallel_count_below_zero "count of chunks below zero"
    "parallel_count_below_zero\\.anti:[0-9]+: count of chunks below zero: value -3"
    ON)
# The checks on the narrow types, in a compound assignment and in a copy
# of a generic function. docs/notes/test-matrix.md names them under
# "Values".
antic_check_test(overflow_add_i8 "overflow in"
    "overflow_add_i8\\.anti:[0-9]+: overflow in \\+: left 127, right 1"
    ON)
antic_check_test(overflow_sub_i16 "overflow in"
    "overflow_sub_i16\\.anti:[0-9]+: overflow in -: left -32768, right 1"
    ON)
antic_check_test(overflow_mul_i8 "overflow in"
    "overflow_mul_i8\\.anti:[0-9]+: overflow in \\*: left 100, right 2"
    ON)
antic_check_test(overflow_compound "overflow in"
    "overflow_compound\\.anti:[0-9]+: overflow in \\+: left 9223372036854775807, right 1"
    ON)
antic_check_test(overflow_generic "overflow in"
    "overflow_generic\\.anti:[0-9]+: overflow in \\+: left 127, right 1"
    ON)
antic_check_test(narrow_unsigned "out of range"
    "narrow_unsigned\\.anti:[0-9]+: value out of range for i8: value 200"
    ON)
antic_check_test(narrow_u64 "out of range"
    "narrow_u64\\.anti:[0-9]+: value out of range for int: value 9223372036854775808"
    ON)
antic_check_test(narrow_to_byte "out of range"
    "narrow_to_byte\\.anti:[0-9]+: value out of range for byte: value -1"
    ON)
antic_check_test(divide_byte "division by zero"
    "divide_byte\\.anti:[0-9]+: division by zero in /: left 200"
    ON)
antic_check_test(remainder_i8 "division by zero"
    "remainder_i8\\.anti:[0-9]+: division by zero in %: left -7"
    ON)
antic_check_test(divide_compound "division by zero"
    "divide_compound\\.anti:[0-9]+: division by zero in /: left 10"
    ON)
antic_check_test(shift_wide_byte "shift count out of range"
    "shift_wide_byte\\.anti:[0-9]+: shift count out of range for <<: count 8, width 8"
    ON)
antic_check_test(shift_right_wide_i16 "shift count out of range"
    "shift_right_wide_i16\\.anti:[0-9]+: shift count out of range for >>: count 16, width 16"
    ON)
antic_check_test(shift_compound "shift count out of range"
    "shift_compound\\.anti:[0-9]+: shift count out of range for <<: count 64, width 64"
    ON)
# R031 of "Rules of 2026-10-13": the least value divided by -1, its
# remainder by -1 and unary `-` of it stop a dev build with the
# overflow check.
antic_check_test(overflow_divide_least "overflow in"
    "overflow_divide_least\\.anti:[0-9]+: overflow in /: left -9223372036854775808, right -1"
    ON)
antic_check_test(overflow_remainder_least_i8 "overflow in"
    "overflow_remainder_least_i8\\.anti:[0-9]+: overflow in %: left -128, right -1"
    ON)
antic_check_test(overflow_divide_least_compound "overflow in"
    "overflow_divide_least_compound\\.anti:[0-9]+: overflow in /: left -32768, right -1"
    ON)
antic_check_test(overflow_negate_least "overflow in"
    "overflow_negate_least\\.anti:[0-9]+: overflow in -: value -9223372036854775808"
    ON)
antic_check_test(overflow_negate_least_i8 "overflow in"
    "overflow_negate_least_i8\\.anti:[0-9]+: overflow in -: value -128"
    ON)
# R032: `<<%` by a count below zero stops a dev build. A count at or
# above the width gives 0 and is no failure.
antic_check_test(shift_wrap_negative "shift count out of range"
    "shift_wrap_negative\\.anti:[0-9]+: shift count out of range for <<%: count -1, width 64"
    ON)
antic_check_test(shift_wrap_negative_compound "shift count out of range"
    "shift_wrap_negative_compound\\.anti:[0-9]+: shift count out of range for <<%: count -1, width 8"
    ON)
# R048: a value that does not fit the width of a bitfield stops a dev
# build where it is stored, in a write, a compound assignment and a
# literal.
antic_check_test(bitfield_write "out of range"
    "bitfield_write\\.anti:[0-9]+: value out of range for the 3 bits of a: value 13"
    ON)
antic_check_test(bitfield_write_one_bit "out of range"
    "bitfield_write_one_bit\\.anti:[0-9]+: value out of range for the 1 bit of a: value 2"
    ON)
antic_check_test(bitfield_write_signed "out of range"
    "bitfield_write_signed\\.anti:[0-9]+: value out of range for the 3 bits of b: value -5"
    ON)
antic_check_test(bitfield_compound "out of range"
    "bitfield_compound\\.anti:[0-9]+: value out of range for the 3 bits of a: value 8"
    ON)
antic_check_test(bitfield_literal "out of range"
    "bitfield_literal\\.anti:[0-9]+: value out of range for the 20 bits of b: value 524288"
    ON)
antic_check_test(bitfield_class "out of range"
    "bitfield_class\\.anti:[0-9]+: value out of range for the 9 bits of kind: value 512"
    ON)
# Decision 24 of "Decisions of 2026-10-11": a dev build checks the
# bounds of `xs[lo..hi]` as it checks an index.
antic_check_test(slice_range "out of bounds"
    "slice_range\\.anti:[0-9]+: .*out of bounds.*length 3"
    ON)
# The same check on a slice of a slice, against the length of the
# slice, and on bounds that give no slice: the low one above the high
# one, and the low one below zero.
antic_check_test(slice_of_slice_range "out of bounds"
    "slice_of_slice_range\\.anti:[0-9]+: .*out of bounds.*length 2"
    ON)
antic_check_test(slice_range_reversed "out of bounds"
    "slice_range_reversed\\.anti:[0-9]+: .*out of bounds"
    ON)
antic_check_test(slice_range_negative "out of bounds"
    "slice_range_negative\\.anti:[0-9]+: .*out of bounds"
    ON)
antic_check_test(walk_changed "was changed while"
    "walk_changed\\.anti:68: `bag` was changed while `for` walked it: changed at walk_changed\\.anti:70"
    ON DEV lang)
# A change whose place was never written names the loop alone.
antic_check_test(walk_changed_unplaced "was changed while"
    "walk_changed_unplaced\\.anti:63: `bag` was changed while `for` walked it\n"
    ON DEV lang)
antic_check_test(collection_changed "was changed while"
    "collection_changed\\.anti:82: `pair` was changed while `for` walked it: changed at collection_changed\\.anti:84"
    ON DEV lang mem text collection)
antic_check_test(list_changed "was changed while"
    "list_changed\\.anti:12: `people` was changed while `for` walked it: changed at list_changed\\.anti:14"
    ON DEV lang mem text collection collection/list)
antic_check_test(list_bounds "index out of bounds"
    "\\.anti:[0-9]+: index out of bounds: index 5, length 4"
    ON DEV lang mem text collection collection/list)
antic_check_test(grid_bounds "index out of bounds"
    "\\.anti:[0-9]+: index out of bounds: index 3, length 3"
    ON DEV lang mem text collection collection/grid)
antic_check_test(sorted_changed "was changed while"
    "sorted_changed\\.anti:13: `ages` was changed while `for` walked it: changed at sorted_changed\\.anti:15"
    ON DEV lang mem text collection reflect collection/sorted)
antic_check_test(map_changed "was changed while"
    "map_changed\\.anti:12: `ages` was changed while `for` walked it: changed at map_changed\\.anti:14"
    ON DEV lang mem text collection collection/map)
antic_check_test(set_changed "was changed while"
    "set_changed\\.anti:12: `seen` was changed while `for` walked it: changed at set_changed\\.anti:13"
    ON DEV lang mem text collection collection/map collection/set)
# M304: `reserve` and `shrink` move the room a walk holds, and each
# counts the move as a change of the collection.
antic_check_test(list_reserve_changed "was changed while"
    "list_reserve_changed\\.anti:14: `xs` was changed while `for` walked it: changed at list_reserve_changed\\.anti:16"
    ON DEV lang mem text collection collection/list)
antic_check_test(list_shrink_changed "was changed while"
    "list_shrink_changed\\.anti:14: `xs` was changed while `for` walked it: changed at list_shrink_changed\\.anti:16"
    ON DEV lang mem text collection collection/list)
antic_check_test(deque_reserve_changed "was changed while"
    "deque_reserve_changed\\.anti:14: `xs` was changed while `for` walked it: changed at deque_reserve_changed\\.anti:16"
    ON DEV lang mem text collection collection/deque)
antic_check_test(deque_shrink_changed "was changed while"
    "deque_shrink_changed\\.anti:14: `xs` was changed while `for` walked it: changed at deque_shrink_changed\\.anti:16"
    ON DEV lang mem text collection collection/deque)
antic_check_test(map_reserve_changed "was changed while"
    "map_reserve_changed\\.anti:14: `ages` was changed while `for` walked it: changed at map_reserve_changed\\.anti:16"
    ON DEV lang mem text collection collection/map)
antic_check_test(map_shrink_changed "was changed while"
    "map_shrink_changed\\.anti:14: `ages` was changed while `for` walked it: changed at map_shrink_changed\\.anti:16"
    ON DEV lang mem text collection collection/map)
antic_check_test(hash_map_reserve_changed "was changed while"
    "hash_map_reserve_changed\\.anti:14: `ages` was changed while `for` walked it: changed at hash_map_reserve_changed\\.anti:16"
    ON DEV lang mem text collection collection/map)
antic_check_test(hash_map_shrink_changed "was changed while"
    "hash_map_shrink_changed\\.anti:14: `ages` was changed while `for` walked it: changed at hash_map_shrink_changed\\.anti:16"
    ON DEV lang mem text collection collection/map)
antic_check_test(bitset_reserve_changed "was changed while"
    "bitset_reserve_changed\\.anti:14: `seen` was changed while `for` walked it: changed at bitset_reserve_changed\\.anti:16"
    ON DEV lang mem text collection collection/map collection/set)
antic_check_test(bitset_shrink_changed "was changed while"
    "bitset_shrink_changed\\.anti:14: `seen` was changed while `for` walked it: changed at bitset_shrink_changed\\.anti:16"
    ON DEV lang mem text collection collection/map collection/set)
antic_check_test(sorted_reserve_changed "was changed while"
    "sorted_reserve_changed\\.anti:14: `ages` was changed while `for` walked it: changed at sorted_reserve_changed\\.anti:16"
    ON DEV lang mem text collection reflect collection/sorted)
antic_check_test(sorted_shrink_changed "was changed while"
    "sorted_shrink_changed\\.anti:14: `ages` was changed while `for` walked it: changed at sorted_shrink_changed\\.anti:16"
    ON DEV lang mem text collection reflect collection/sorted)
add_test(NAME checks_override
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/traps"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/checks-override"
        -P "${ANTIC_RUNNERS}/run_checks.cmake")

# The debug information of -g, read by the debugger of the host: lldb on
# macOS and gdb on Linux. A breakpoint by file and line in an imported
# module and a backtrace of Anti function names.
# A Windows link writes CodeView, which neither reads, so a Windows host
# runs no test of them even where a gdb stands on its path. A host without
# a debugger reports the test skipped and names the reason.
find_program(ANTIC_LLDB NAMES lldb DOC "the debugger of macOS")
find_program(ANTIC_GDB NAMES gdb DOC "the debugger of Linux")
if(NOT ANTIC_HOST_OS STREQUAL "windows" AND NOT ANTIC_LLDB AND NOT ANTIC_GDB)
    add_test(NAME debug_info
        COMMAND "${CMAKE_COMMAND}" -E echo
            "SKIP: neither lldb nor gdb is on the path")
    set_tests_properties(debug_info PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
elseif(NOT ANTIC_HOST_OS STREQUAL "windows")
    if(ANTIC_HOST_OS STREQUAL "macos" AND ANTIC_LLDB)
        set(debugger "${ANTIC_LLDB}")
        set(debugger_kind lldb)
    elseif(ANTIC_GDB)
        set(debugger "${ANTIC_GDB}")
        set(debugger_kind gdb)
    else()
        set(debugger "${ANTIC_LLDB}")
        set(debugger_kind lldb)
    endif()
    add_test(NAME debug_info
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/debug"
            "-DDEBUGGER=${debugger}"
            "-DKIND=${debugger_kind}"
            "-DOBJECT=${anti_object}"
            -P "${ANTIC_RUNNERS}/run_debug.cmake")
endif()

# A zero table traps with the name of the class.
add_test(NAME trap_table
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/table.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        -P "${ANTIC_RUNNERS}/run_trap_table.cmake")

# The programs of tests/traps that stop with the message of <name>.err.
# parallel_size: the results of `parallel` take one value per chunk, and
# a count of them that no size holds stops the program before a worker
# runs. alloc_literal, alloc_construct and singleton_memory: out of memory
# is fatal for `alloc T { }`, `alloc T(args)` and the first `get` of a
# singleton, which stop with the failure routine instead of writing
# through a null pointer. pattern_limit: a search with a pattern literal
# that reaches the match limit stops with the pattern and the line, and
# pattern_limit_without_its_text with the line alone where the call gives
# no text of the pattern. pattern_group_count: a match whose `count` the program raised reads no
# group past those of its pattern, and stops with the count of the
# pattern. pattern_patch_into: a `patch` whose computed `into` names no
# group of its pattern literal stops with the count of the pattern and the
# `into`, pattern_patch_into_two_groups with two groups. chan_capacity: a
# channel made for no value stops the program.
# cast_failed: `p as *T` on an object of no class below T stops it with
# the name of T. pattern_group_name and pattern_template: a group name and
# a template computed at run time that the pattern literal lacks stop the
# program with the name or the template, and pattern_group_name_empty an
# empty name as well. pattern_patch_name_empty: a `patch` with a pattern
# literal into an empty group name computed at run time stops it as a
# name the literal lacks. pattern_group_bytes: a group of a
# byte match past those of its pattern stops it with their count.
# pattern_group_below_zero: a group number below zero computed at run
# time stops it with the count of the pattern, and
# pattern_group_name_long a name longer than any name PCRE2 takes with
# the name.
# send_closed and send_closed_waiting: a `send` on a closed channel stops
# it, one that waits on a full channel included. take_in_refused,
# error_text_refused and trace_names_refused: the text that `take_in`
# makes, the text of an error and the names of a trace stop the program
# when they find no memory, by decision 4 of "Decisions of 2026-10-11".
# The room_ programs: a collection asked for room whose size no `int`
# holds stops the program as memory that runs out, finding S316, in a
# product, a sum, a doubling and a shift of the room of each collection.
foreach(name IN ITEMS parallel_size alloc_literal alloc_construct
        singleton_memory pattern_limit pattern_limit_without_its_text
        pattern_group_count pattern_patch_into
        pattern_patch_into_two_groups
        chan_capacity cast_failed pattern_group_name pattern_group_name_empty
        pattern_patch_name_empty
        pattern_template pattern_group_bytes pattern_group_below_zero
        pattern_group_name_long
        send_closed send_closed_waiting take_in_refused error_text_refused
        trace_names_refused room_list room_list_reserve room_deque_reserve
        room_grid room_map room_map_reserve room_hash_map room_sorted
        room_pool room_pool_shift room_bitset)
    add_test(NAME trap_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/${name}.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
            -P "${ANTIC_RUNNERS}/run_trap.cmake")
endforeach()
# The place_ programs: a place function of a collection given a place
# that holds no element stops the program with `Error.fatal`, finding
# S315, one program for each class that fills the functions.
foreach(name IN ITEMS place_list place_list_next place_grid place_queue
        place_map place_map_next place_hash_map place_bitset place_pool
        place_tree place_sorted place_sorted_set)
    add_test(NAME trap_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/${name}.anti"
            "-DSTATUS=1"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
            -P "${ANTIC_RUNNERS}/run_trap.cmake")
endforeach()
# fatal_none: `catch fatal` on a `none` pointer runs the function of
# `error.on_fatal`, prints the error and exits with 1, in release mode,
# where the guard calls `Error.fatal` directly and ends with unreachable.
add_test(NAME trap_fatal_none
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/fatal_none.anti"
        "-DSTATUS=1"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        -P "${ANTIC_RUNNERS}/run_trap.cmake")

# The size of a Mutex per target: four bytes on Linux and macOS, eight on
# Windows.
add_test(NAME mutex_size
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DOPT=${ANTIC_OPT}"
        "-DLLC=${ANTIC_LLC}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/mutex_size.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/mutex_size"
        -P "${ANTIC_RUNNERS}/run_mutex_size.cmake")

# Two threads that take two locks in opposite orders: a dev build reports
# the conflict with its four sites, and a release build says nothing.
add_test(NAME lock_order
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/lock_order.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        -P "${ANTIC_RUNNERS}/run_lock_order.cmake")
set_tests_properties(lock_order PROPERTIES TIMEOUT 120)

# The lock orders of one thread: lock_orders holds a pair in opposite
# orders, a ring of three locks, a lock that `destroy` ended and the hidden
# lock of an object that its thread takes again. lock_order_once holds the
# two orders of a pair more than once, which a dev build reports once.
# lock_order_unfollowed takes a pair both ways through an interface and a
# function value, which the safety check `lock-order` does not follow.
# check_join_twice: a second `join` of one job that the checker cannot see
# traps in a dev build, by decision 23 of "Decisions of 2026-10-11".
# DESIGN: run_dev_report.cmake stops a program after ANTIC_REPORT_SECONDS,
# so a program that hangs fails its test as an ordinary failure, which
# WILL_FAIL of tests/known-failures.txt expects.
set(ANTIC_REPORT_SECONDS 20)
foreach(name IN ITEMS lock_orders lock_order_once lock_order_unfollowed)
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/${name}.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
            "-DTIMEOUT=${ANTIC_REPORT_SECONDS}"
            -P "${ANTIC_RUNNERS}/run_dev_report.cmake")
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
endforeach()
add_test(NAME check_join_twice
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/join_twice.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        "-DTIMEOUT=${ANTIC_REPORT_SECONDS}"
        "-DPATTERN=join_twice\\.anti:[0-9]+: .*join"
        -P "${ANTIC_RUNNERS}/run_dev_report.cmake")
set_tests_properties(check_join_twice PROPERTIES TIMEOUT 120)
# check_sync_held: a `sync` on a Mutex that its thread holds already, which
# the checker cannot see, traps in a dev build, by R093 of "Rules of
# 2026-10-13". The release build waits for itself and is not run.
add_test(NAME check_sync_held
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/sync_held.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        "-DTIMEOUT=${ANTIC_REPORT_SECONDS}"
        "-DPATTERN=anti: sync_held\\.anti:7 takes a Mutex that its thread holds since sync_held\\.anti:16"
        -P "${ANTIC_RUNNERS}/run_dev_report.cmake")
set_tests_properties(check_sync_held PROPERTIES TIMEOUT 120)

# --memory-checks reports a read after free, a double free, a write past a
# heap block and a leak on every host but windows-arm64, which has no
# runtime of AddressSanitizer. Every host checks that windows-arm64
# refuses the option.
add_test(NAME memory_checks
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        "-DHOST=${ANTIC_HOST_TARGET}"
        -P "${ANTIC_RUNNERS}/run_memory_checks.cmake")
set_tests_properties(memory_checks PROPERTIES TIMEOUT 120
    SKIP_REGULAR_EXPRESSION "SKIP: ")
# --memory-checks finds a pointer into a List kept across a push that grows
# the list, as a read after free.
add_test(NAME memory_checks_list
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks_list.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        "-DHOST=${ANTIC_HOST_TARGET}"
        -P "${ANTIC_RUNNERS}/run_memory_checks_list.cmake")
set_tests_properties(memory_checks_list PROPERTIES TIMEOUT 120
    SKIP_REGULAR_EXPRESSION "SKIP: ")
# --memory-checks finds a read of a bitfield after free, as it finds the
# read of a plain field.
add_test(NAME memory_checks_bitfield
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks_bitfield.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/traps"
        "-DHOST=${ANTIC_HOST_TARGET}"
        -P "${ANTIC_RUNNERS}/run_memory_checks_bitfield.cmake")
set_tests_properties(memory_checks_bitfield PROPERTIES TIMEOUT 120
    SKIP_REGULAR_EXPRESSION "SKIP: ")
# text.Builder appends in place while its room holds the bytes and the NUL.
# Under --memory-checks a fresh block holds no zeros, so a missing NUL or a
# write past the room fails here where a plain run passes by chance.
if(NOT ANTIC_HOST_TARGET STREQUAL "windows-arm64")
    add_test(NAME std_builder_room_memory_checks
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/builder_room.anti"
            "-DOPTIONS=--memory-checks"
            "-DOBJECTS="
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks"
            -P "${ANTIC_RUNNERS}/run_program.cmake")
    set_tests_properties(std_builder_room_memory_checks PROPERTIES TIMEOUT 120)
    # A pattern of Regex.compile and of ByteRegex.compile stays until exit,
    # so a program that drops one gets no leak report.
    add_test(NAME std_regex_compiled_kept_memory_checks
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/regex_compiled_kept.anti"
            "-DOPTIONS=--memory-checks"
            "-DOBJECTS="
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks"
            -P "${ANTIC_RUNNERS}/run_program.cmake")
    set_tests_properties(std_regex_compiled_kept_memory_checks PROPERTIES
        TIMEOUT 120)
    # anti.raylib under --memory-checks, whose link takes the runtime of
    # AddressSanitizer beside raylib, miniaudio and their system libraries.
    add_test(NAME std_raylib_memory_checks
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/raylib.anti"
            "-DOPTIONS=--memory-checks"
            "-DOBJECTS="
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks"
            -P "${ANTIC_RUNNERS}/run_program.cmake")
    set_tests_properties(std_raylib_memory_checks PROPERTIES TIMEOUT 120)
    # raymath, rcamera and rlgl of anti.raylib under --memory-checks.
    add_test(NAME std_raylib_math_memory_checks
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/raylib_math.anti"
            "-DOPTIONS=--memory-checks"
            "-DOBJECTS="
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks"
            -P "${ANTIC_RUNNERS}/run_program.cmake")
    set_tests_properties(std_raylib_math_memory_checks PROPERTIES
        TIMEOUT 120)
    # anti.math under --memory-checks, against the reference values.
    foreach(name math math_constant)
        add_test(NAME std_${name}_memory_checks
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/${name}.anti"
                "-DOPTIONS=--memory-checks"
                "-DOBJECTS="
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-memory-checks"
                -P "${ANTIC_RUNNERS}/run_program.cmake")
        set_tests_properties(std_${name}_memory_checks PROPERTIES TIMEOUT 120)
    endforeach()
    # anti.graphics under --memory-checks. graphics_allocations runs here
    # alone: the runtime of AddressSanitizer calls a hook of the program at
    # every allocation, and the hook counts those of a thousand frames.
    foreach(name IN LISTS antic_graphics_programs ITEMS allocations)
        set(options "--memory-checks")
        if(name IN_LIST antic_graphics_injected)
            set(options "--memory-checks,${ANTIC_GRAPHICS_RECORDER}")
        endif()
        add_test(NAME std_graphics_${name}_memory_checks
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_${name}.anti"
                "-DOPTIONS=${options}"
                "-DOBJECTS="
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/std-graphics-memory-checks"
                -P "${ANTIC_RUNNERS}/run_program.cmake")
        set_tests_properties(std_graphics_${name}_memory_checks PROPERTIES
            TIMEOUT 120)
    endforeach()
endif()
# DESIGN: the runtime of AddressSanitizer for x86_64 stops under
# qemu-x86_64, in its allocator, and under the x64 emulation of Windows,
# where it cannot intercept the heap functions. Rosetta runs it, and the
# block of the emulated target registers the programs of macos-x86_64. On
# linux-arm64 and windows-arm64 the three programs of --memory-checks are
# therefore linked for the emulated target and not run, and each test
# reports itself skipped with the reason. The runtimes of x86_64 last ran
# on real x86_64 hardware on 2026-10-08, as
# docs/reports/2026-10-08-llvm-closed.md reports.
if(ANTIC_EMULATED_TARGET MATCHES "^(linux|windows)-x86_64$")
    foreach(case "memory_checks,traps/memory_checks.anti"
            "memory_checks_list,traps/memory_checks_list.anti"
            "std_builder_room_memory_checks,std/builder_room.anti")
        string(REPLACE "," ";" parts "${case}")
        list(GET parts 0 name)
        list(GET parts 1 source)
        antic_program_test(${name}_${ANTIC_EMULATED_TARGET}
            "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
            OPTIONS "${ANTIC_X86_64_OPTIONS},--memory-checks"
            SKIP_RUN "the AddressSanitizer runtime of x86_64 stops under emulation"
            WORK "${CMAKE_CURRENT_BINARY_DIR}/memory-checks-x86_64")
        set_tests_properties(${name}_${ANTIC_EMULATED_TARGET} PROPERTIES
            TIMEOUT 120 SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
endif()

# A program of musl links mimalloc of the runtime archive as its C
# allocator in every mode, and a program of --memory-checks does not.
foreach(target linux-x86_64 linux-arm64)
    add_test(NAME musl_allocator_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/abi/c_allocator.anti"
            "-DTARGET=${target}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/musl-allocator/${target}"
            -P "${ANTIC_RUNNERS}/run_musl_allocator.cmake")
    set_tests_properties(musl_allocator_${target} PROPERTIES TIMEOUT 120
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A program of musl reads no MIMALLOC_* variable: run with two of them,
# it prints what it prints without them. A Linux host runs the program of
# its own target, and linux-arm64 the one of linux-x86_64 under qemu.
foreach(target linux-x86_64 linux-arm64)
    set(emulator "")
    if(target STREQUAL ANTIC_EMULATED_TARGET)
        set(emulator "${ANTIC_EMULATOR}")
    endif()
    add_test(NAME mimalloc_environment_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/abi/c_allocator.anti"
            "-DTARGET=${target}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DEMULATOR=${emulator}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/mimalloc-environment/${target}"
            -P "${ANTIC_RUNNERS}/run_mimalloc_environment.cmake")
    set_tests_properties(mimalloc_environment_${target} PROPERTIES
        TIMEOUT 120 SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# The ABI probe compares the layouts of C and antic on the host.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME abi_probe
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/abi"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/probe"
            "-DCC=${ANTIC_TEST_CC}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            -P "${ANTIC_RUNNERS}/run_probe.cmake")
endif()

# The same probe over the types of the area types of
# docs/notes/test-matrix.md: packed and aligned types with fields at odd
# offsets, unions, the tag and the union of a variant, an enum, an array
# of arrays, an optional value, a tuple and a slice.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME abi_probe_types
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/abi"
            "-DNAME=probe_types"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/probe-types"
            "-DCC=${ANTIC_TEST_CC}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            -P "${ANTIC_RUNNERS}/run_probe.cmake")
    # run_probe.cmake reads the exit status of both probes.
    add_test(NAME abi_probe_runner
        COMMAND "${CMAKE_COMMAND}"
            "-DRUNNER=${ANTIC_RUNNERS}/run_probe.cmake"
            ${ANTIC_AND_RUNTIME}
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/probe-runner"
            "-DCC=${ANTIC_TEST_CC}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            -P "${ANTIC_RUNNERS}/run_probe_self.cmake")
endif()

# A linked program holds the licence notice of its packages.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME program_licenses
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/licenses"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DMUSL_VERSION=${ANTIC_MUSL_VERSION}"
            "-DMIMALLOC_VERSION=${ANTIC_MIMALLOC_VERSION}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/programs/licenses.notice"
            -P "${ANTIC_RUNNERS}/run_licenses.cmake")
endif()

# Stack traces and the origin of an error. A trace holds addresses that
# differ from run to run, so run_trace.cmake matches the output against
# patterns. Each case is a name, the source in tests/trace, the options of
# antic and the arguments of the program. The pattern files of the output
# and of the error output follow, then the exit status. A dev build links
# the dev object of anti.lang. Release mode inlines small functions, as
# the entry on inlined frames in docs/decisions.md says, so a release case
# takes NAME.release.pattern where its trace names other frames than the
# one of dev mode.
set(TRACE "${CMAKE_CURRENT_SOURCE_DIR}/trace")
foreach(case
        "stack|stack_trace|||stack_trace.release.pattern||0"
        "stack_g|stack_trace|-g||stack_trace.g.pattern||0"
        "stack_dev|stack_trace|--dev||stack_trace.pattern||0"
        "forged|forged|||forged.pattern||0"
        "outside|outside|||outside.pattern||0"
        "copies|copies|||copies.release.pattern||0"
        "copies_g|copies|-g||copies.release.pattern||0"
        "copies_dev|copies|--dev||copies.pattern||0"
        "origin|origin|||origin.pattern||0"
        "origin_dev|origin|--dev||origin.trace.pattern||0"
        "origin_option|origin||--anti.backtrace|origin.trace.pattern||0"
        "origin_dev_off|origin|--dev|--anti.backtrace=false|origin.pattern||0"
        "options|options||--anti.backtrace,plain,--anti.backtrace=false,last|options.pattern||0"
        "options_unknown|options||--anti.nonsense|options.empty.pattern|options.unknown.pattern|70"
        "options_value|options||--anti.backtrace=maybe|options.empty.pattern|options.value.pattern|70"
        "handlers|handler_reports|--trace,--trace,writes||handler_reports.pattern|handler_reports.errors.pattern|0"
        "start|start|--trace|--anti.trace=calls|start.pattern|start.errors.pattern|0"
        "start_none|start|--trace||start.none.pattern||0")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 source)
    list(GET parts 2 options)
    list(GET parts 3 arguments)
    list(GET parts 4 expected)
    list(GET parts 5 errors)
    list(GET parts 6 status)
    set(error_patterns "")
    if(NOT errors STREQUAL "")
        set(error_patterns "-DERRORS=${TRACE}/${errors}")
    endif()
    set(std "")
    if(options MATCHES "--dev")
        set(std lang)
    endif()
    antic_dev_inputs(std_objects std_fixtures ${std})
    list(JOIN std_objects "," std_objects)
    add_test(NAME trace_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${TRACE}/${source}.anti"
            "-DOPTIONS=${options}"
            "-DARGS=${arguments}"
            "-DEXPECTED=${TRACE}/${expected}"
            ${error_patterns}
            "-DSTD_OBJECTS=${std_objects}"
            "-DSTATUS=${status}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/trace-${name}"
            -P "${ANTIC_RUNNERS}/run_trace.cmake")
    if(std_fixtures)
        set_property(TEST trace_${name} PROPERTY
            FIXTURES_REQUIRED ${std_fixtures})
    endif()
endforeach()

# The runtime configuration: the options under --anti., the file that
# --anti.conf, ANTI_CONF or rt.configure names, the includes of that file
# and the file of the logger that the key `logger` names. A case is a name, the source in tests/conf, the options of antic
# and the arguments of the program, then the pattern files of the output
# and of the error output and the exit status. A pattern file NAME.pattern
# has NAME.win32.pattern beside it where a Windows program prints `;`,
# the separator of a list of directories there. The runner is the one of
# the trace tests, because the layer of a key names an absolute path
# that a comparison cannot hold.
set(CONF "${CMAKE_CURRENT_SOURCE_DIR}/conf")
foreach(case
        "inspect_build|report||--anti.inspect|inspect.build.pattern||0"
        "inspect_options|report||--anti.backtrace,--anti.hash_seed=42,--anti.logger=log.toml,--anti.plugins=a:b,--anti.threads=4,--anti.trace=leaks,--anti.inspect|inspect.options.pattern||0"
        "inspect_file|report||--anti.conf=${CONF}/basic.toml,--anti.inspect|inspect.file.pattern||0"
        "precedence|report||--anti.conf=${CONF}/basic.toml,--anti.threads=9,--anti.inspect|inspect.precedence.pattern||0"
        "include|report||--anti.conf=${CONF}/outer.toml,--anti.inspect|inspect.include.pattern||0"
        "array|report||--anti.conf=${CONF}/array.toml,--anti.inspect|inspect.array.pattern||0"
        "array_key|report||--anti.conf=${CONF}/array-key.toml,--anti.inspect|inspect.array-key.pattern||0"
        "array_empty|report||--anti.conf=${CONF}/array-empty.toml,--anti.inspect|inspect.array-empty.pattern||0"
        "conf_no_value|report||--anti.conf|empty.pattern|conf-no-value.pattern|70"
        "environment|report||--anti.inspect|inspect.file.pattern||0"
        "environment_option|report||--anti.conf=${CONF}/outer.toml,--anti.inspect|inspect.include.pattern||0"
        "environment_long|report||--anti.inspect|empty.pattern|missing.pattern|70"
        "environment_empty|report||--anti.inspect|inspect.build.pattern||0"
        "environment_utf8|report||--anti.inspect|inspect.file.pattern||0"
        "arguments|report||--anti.threads=2,one,--anti.backtrace,two|arguments.pattern||0"
        "exit_status|status||4294967299|empty.pattern||3"
        "help|report||--anti.help|help.pattern||0"
        "help_value|report||--anti.help=x|empty.pattern|help-value.pattern|70"
        "inspect_value|report||--anti.inspect=x|empty.pattern|inspect-value.pattern|70"
        "configure|configure||${CONF}/backtrace.toml|configure.pattern||0"
        "configure_dev|configure|--dev|${CONF}/no-backtrace.toml|configure.plain.pattern||0"
        "configure_missing|configure||${CONF}/nowhere.toml|empty.pattern|missing.pattern|70"
        "configure_nul|configure_nul||${CONF}/basic.toml|empty.pattern|configure-nul.pattern|70"
        "configure_empty|configure_empty|||empty.pattern|configure-empty.pattern|70"
        "configure_injections|configure||${CONF}/injection.toml|empty.pattern|configure-injections.pattern|70"
        "configure_injections_include|configure||${CONF}/include-injection.toml|empty.pattern|configure-injections.pattern|70"
        "file_missing|report||--anti.conf=${CONF}/nowhere.toml|empty.pattern|missing.pattern|70"
        "include_missing|report||--anti.conf=${CONF}/missing.toml|empty.pattern|missing.pattern|70"
        "include_cycle|report||--anti.conf=${CONF}/cycle.toml|empty.pattern|cycle.pattern|70"
        "unknown_option|report||--anti.nonsense|empty.pattern|unknown-option.pattern|70"
        "unknown_option_four|report||--anti.abcd|empty.pattern|unknown-four.pattern|70"
        "long_option|report||--anti.xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx|empty.pattern|long-option.pattern|70"
        "inject_no_value|report||--anti.inject|empty.pattern|inject-no-value.pattern|70"
        "threads_no_value|report||--anti.threads|empty.pattern|threads-no-value.pattern|70"
        "hash_seed_empty|report||--anti.hash_seed=|empty.pattern|seed-empty.pattern|70"
        "element_key|report||--anti.conf=${CONF}/element-key.toml|empty.pattern|element-key.pattern|70"
        "configure_twice|configure_twice||${CONF}/backtrace.toml,${CONF}/no-backtrace.toml|configure-twice.pattern||0"
        "unknown_key|report||--anti.conf=${CONF}/unknown-key.toml|empty.pattern|unknown-key.pattern|70"
        "outside_key|report||--anti.conf=${CONF}/outside-key.toml|empty.pattern|outside-key.pattern|70"
        "runtimes_key|report||--anti.conf=${CONF}/runtimes-key.toml|empty.pattern|runtimes-key.pattern|70"
        "injections_key|report||--anti.conf=${CONF}/injections-key.toml|empty.pattern|injections-key.pattern|70"
        "runtime_key|report||--anti.conf=${CONF}/runtime-key.toml|empty.pattern|runtime-key.pattern|70"
        "element_dash|report||--anti.conf=${CONF}/element-dash.toml|empty.pattern|element-dash.pattern|70"
        "array_table|report||--anti.conf=${CONF}/array-table.toml|empty.pattern|array-table.pattern|70"
        "arrays|report||--anti.conf=${CONF}/arrays.toml,--anti.inspect|inspect.arrays.pattern||0"
        "empty_value|report||--anti.conf=${CONF}/empty-value.toml,--anti.inspect|inspect.empty-value.pattern||0"
        "include_absolute|report||--anti.conf=${CONF}/include-absolute.toml|empty.pattern|missing.pattern|70"
        "bad_value|report||--anti.conf=${CONF}/bad-value.toml|empty.pattern|bad-value.pattern|70"
        "nul_value|report||--anti.conf=${CONF}/nul-value.toml|empty.pattern|nul-value.pattern|70"
        "not_toml|report||--anti.conf=${CONF}/not-toml.toml|empty.pattern|not-toml.pattern|70"
        "cut_string|report||--anti.conf=${CONF}/cut.toml|empty.pattern|cut.pattern|70"
        "open_table|report||--anti.conf=${CONF}/open-table.toml|empty.pattern|open-table.pattern|70"
        "no_value|report||--anti.conf=${CONF}/no-value.toml|empty.pattern|no-value.pattern|70"
        "include_not_toml|report||--anti.conf=${CONF}/include-not-toml.toml|empty.pattern|not-toml.pattern|70"
        "configure_not_toml|configure||${CONF}/not-toml.toml|empty.pattern|not-toml.pattern|70"
        "threads_range|report||--anti.conf=${CONF}/threads-range.toml|empty.pattern|threads-range.pattern|70"
        "threads_option|report||--anti.threads=99999999999|empty.pattern|threads-option.pattern|70"
        "threads_zero|report||--anti.threads=0|empty.pattern|threads-zero.pattern|70"
        "threads_sign|report||--anti.threads=-1|empty.pattern|threads-sign.pattern|70"
        "threads_letter|report||--anti.threads=x|empty.pattern|threads-letter.pattern|70"
        "injection|report||--anti.conf=${CONF}/injection.toml|empty.pattern|injection.pattern|70"
        "inject_option|report||--anti.inject=anti.log.Logger=lib/x.so|empty.pattern|inject-option.pattern|70"
        "hash_seed_option|seed||--anti.hash_seed=42|seed.fixed.pattern||0"
        "hash_seed_file|seed||--anti.conf=${CONF}/seed.toml|seed.file.pattern||0"
        "hash_seed_configure|seed||${CONF}/seed.toml|seed.configure.pattern||0"
        "hash_seed_range|report||--anti.hash_seed=18446744073709551616|empty.pattern|seed-range.pattern|70"
        "hash_seed_text|report||--anti.conf=${CONF}/seed-text.toml|empty.pattern|seed-text.pattern|70"
        "logger_unknown_kind|logger||--anti.logger=${CONF}/logger-unknown.toml|logger-done.pattern|logger-unknown.pattern|0"
        "logger_register|logger||--anti.logger=${CONF}/logger-first.toml,register|logger-first.pattern||0"
        "logger_sinks|logger||--anti.logger=${CONF}/logger-sinks.toml,register|logger-sinks.pattern||0"
        "logger_ninth_sink|logger||--anti.logger=${CONF}/logger-ninth.toml,register|logger-first.pattern|logger-ninth.errors.pattern|0"
        "logger_unopened|logger||--anti.logger=${CONF}/logger-unopened.toml|logger-done.pattern|logger-unopened.pattern|0")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 source)
    list(GET parts 2 options)
    list(GET parts 3 arguments)
    list(GET parts 4 expected)
    list(GET parts 5 errors)
    list(GET parts 6 status)
    string(REGEX REPLACE "[.]pattern$" ".win32.pattern" win32 "${expected}")
    if(ANTIC_HOST_OS STREQUAL "windows" AND EXISTS "${CONF}/${win32}")
        set(expected "${win32}")
    endif()
    set(error_patterns "")
    if(NOT errors STREQUAL "")
        set(error_patterns "-DERRORS=${CONF}/${errors}")
    endif()
    # A dev build links the objects of the modules the program imports.
    set(std "")
    if(options MATCHES "--dev")
        set(std lang runtime)
    endif()
    antic_dev_inputs(std_objects std_fixtures ${std})
    list(JOIN std_objects "," std_objects)
    add_test(NAME conf_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CONF}/${source}.anti"
            "-DOPTIONS=${options}"
            "-DARGS=${arguments}"
            "-DEXPECTED=${CONF}/${expected}"
            ${error_patterns}
            "-DSTD_OBJECTS=${std_objects}"
            "-DSTATUS=${status}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/conf-${name}"
            -P "${ANTIC_RUNNERS}/run_trace.cmake")
    if(std_fixtures)
        set_property(TEST conf_${name} PROPERTY
            FIXTURES_REQUIRED ${std_fixtures})
    endif()
endforeach()

# A file named by a path without a directory, in the directory the
# program runs in, names its includes as they stand: the program finds
# them beside it.
add_test(NAME conf_include_relative
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CONF}/report.anti"
        "-DARGS=--anti.conf=outer.toml,--anti.inspect"
        "-DEXPECTED=${CONF}/inspect.include.pattern"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/conf-include_relative"
        -P "${ANTIC_RUNNERS}/run_trace.cmake")
set_tests_properties(conf_include_relative PROPERTIES
    WORKING_DIRECTORY "${CONF}")

antic_test_area(compiler runtime std tool)
# The runtime and `anti symbols` stop a chain of includes at one depth,
# with one message.
add_test(NAME conf_include_depth
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSOURCE=${CONF}/report.anti"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/conf-include-depth"
        -P "${ANTIC_RUNNERS}/run_conf_include_depth.cmake")
antic_test_area(compiler runtime std)

# The seed of the hashing collections without a fixed one: two runs of one
# program choose two seeds.
add_test(NAME conf_hash_seed_random
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CONF}/seed.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/conf-hash_seed_random"
        -P "${ANTIC_RUNNERS}/run_hash_seed.cmake")

# Injection. The program of tests/inject names three interfaces and takes
# a provider of each from --inject: the `get` of a singleton that
# implements the interface, a module function, and the name of a
# singleton that inherits the interface, whose `get` the provider is.
# One field is called `alloc`, which the
# example of the overview writes. `inject final` then refuses a
# replacement at start, and --anti.inspect lists what it injects. The
# program imports nothing, and the case plugin shows that its start opens
# the library that --anti.inject names through the loader of the runtime,
# which every program links, S328 of docs/audit/summary.md. The case
# layers names the library of the second of two lines of the command
# line, over the line of a file for the same interface. The case
# after_array reads the line of the table injections that follows an array
# value of the table runtime. The runner
# is the one of the configuration tests, because a pattern file holds the
# output of each.
set(INJECT "${CMAKE_CURRENT_SOURCE_DIR}/inject")
set(INJECT_OPTIONS "--inject,service.Logger=service.Console.get,--inject,service.Clock=service.the_clock,--inject,service.Allocator=service.Memory")
foreach(case
        "service|${INJECT_OPTIONS}||service.pattern||0"
        "inspect|${INJECT_OPTIONS}|--anti.inspect|inspect.pattern||0"
        "final|${INJECT_OPTIONS}|--anti.inject=service.Clock=lib/x.so|empty.pattern|final.pattern|70"
        "unknown|${INJECT_OPTIONS}|--anti.inject=other.Thing=lib/x.so|empty.pattern|unknown.pattern|70"
        "plugin|${INJECT_OPTIONS}|--anti.inject=service.Logger=lib/x.so|empty.pattern|plugin.pattern|70"
        "layers|${INJECT_OPTIONS}|--anti.inject=service.Logger=lib/x.so,--anti.inject=service.Logger=lib/y.so,--anti.conf=${INJECT}/logger.toml|empty.pattern|layers.pattern|70"
        "after_array|${INJECT_OPTIONS}|--anti.conf=${INJECT}/array-logger.toml|empty.pattern|array-logger.pattern|70")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 options)
    list(GET parts 2 arguments)
    list(GET parts 3 expected)
    list(GET parts 4 errors)
    list(GET parts 5 status)
    set(error_patterns "")
    if(NOT errors STREQUAL "")
        set(error_patterns "-DERRORS=${INJECT}/${errors}")
    endif()
    add_test(NAME inject_${name}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${INJECT}/service.anti"
            "-DOPTIONS=${options}"
            "-DARGS=${arguments}"
            "-DEXPECTED=${INJECT}/${expected}"
            ${error_patterns}
            "-DSTATUS=${status}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/inject-${name}"
            -P "${ANTIC_RUNNERS}/run_trace.cmake")
endforeach()

# The configuration at start takes at most sixteen interfaces from
# libraries, and a seventeenth line is a startup error before any library
# loads.
set(many_args "")
foreach(n One Two Three Four Five Six Seven Eight Nine Ten Eleven Twelve
          Thirteen Fourteen Fifteen Sixteen Seventeen)
    list(APPEND many_args "--anti.inject=many.${n}=lib/x.so")
endforeach()
list(JOIN many_args "," many_args)
add_test(NAME inject_many
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${INJECT}/many.anti"
        "-DARGS=${many_args}"
        "-DEXPECTED=${INJECT}/empty.pattern"
        "-DERRORS=${INJECT}/many.pattern"
        "-DSTATUS=70"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/inject-many"
        -P "${ANTIC_RUNNERS}/run_trace.cmake")
# A program built with `--closed` loads no library, so it has no place
# for a provider that one would give.
add_test(NAME inject_closed
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${INJECT}/many.anti"
        "-DOPTIONS=--closed"
        "-DARGS=--anti.inject=many.One=lib/x.so"
        "-DEXPECTED=${INJECT}/empty.pattern"
        "-DERRORS=${INJECT}/closed.pattern"
        "-DSTATUS=70"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/inject-closed"
        -P "${ANTIC_RUNNERS}/run_trace.cmake")

antic_test_area(compiler runtime std tool)
# The `[inject]` and `[inject.test]` tables of a manifest. `anti test`
# runs in the project root, reads both and lays the test table over the
# plain one, per interface. The one test of the module adds the label of
# its logger to the reading of its clock. The test table names the
# first provider and the plain table the second, so the sum says which
# provider filled each field.
foreach(mode dev release)
    set(extra "")
    if(mode STREQUAL "release")
        set(extra --release)
    endif()
    add_expect_test(inject_manifest_${mode} STATUS 0
        DIRECTORY "${INJECT}/project"
        PATTERN "1 tests in 1 modules, 0 modules failed"
        COMMAND "$<TARGET_FILE:anti>" test ${extra}
                --work "${CMAKE_CURRENT_BINARY_DIR}/inject-manifest-${mode}"
                -I src --runtime "${ANTIC_RUNTIME_DIR}"
 src/com/example/app.anti)
endforeach()

# The six standard interfaces under `anti test`. The project names no
# provider for the build, so the link takes the default of each, and
# `[inject.test]` lays a fake over every one of them. The one test asks
# each interface for a value no default gives.
foreach(mode dev release)
    set(extra "")
    if(mode STREQUAL "release")
        set(extra --release)
    endif()
    add_expect_test(inject_standard_${mode} STATUS 0
        DIRECTORY "${INJECT}/standard"
        PATTERN "1 tests in 1 modules, 0 modules failed"
        COMMAND "$<TARGET_FILE:anti>" test ${extra}
                --work "${CMAKE_CURRENT_BINARY_DIR}/inject-standard-${mode}"
                -I src --runtime "${ANTIC_RUNTIME_DIR}"
 src/com/example/standard.anti)
endforeach()

# anti.graphics under `anti test`. The build takes raylib, the default
# provider of anti.graphics.Display, and `[inject.test]` lays the Recorder
# over it, so the test of tree.anti draws the Pythagoras tree of
# docs/notes/graphics.md without a display, and the test of window.anti
# draws in a window over the Recorder.
foreach(mode dev release)
    set(extra "")
    if(mode STREQUAL "release")
        set(extra --release)
    endif()
    add_expect_test(inject_graphics_${mode} STATUS 0
        DIRECTORY "${INJECT}/graphics"
        PATTERN "2 tests in 2 modules, 0 modules failed"
        COMMAND "$<TARGET_FILE:anti>" test ${extra}
                --work "${CMAKE_CURRENT_BINARY_DIR}/inject-graphics-${mode}"
                -I src --runtime "${ANTIC_RUNTIME_DIR}"
 src/com/example/tree.anti src/com/example/window.anti)
endforeach()
antic_test_area(compiler runtime std)

# Every `anti` block of docs/notes/graphics.md stands word for word in a
# program the suite builds: the first in graphics_hello, the sketch of the
# tree in graphics_tree and in the module of tests/inject/graphics, and its
# `tests` block in that module.
add_test(NAME graphics_note_examples
    COMMAND "${CMAKE_COMMAND}"
        "-DNOTE=${PROJECT_SOURCE_DIR}/docs/notes/graphics.md"
        "-DFILES=${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_hello.anti,${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_tree.anti,${INJECT}/graphics/src/com/example/tree.anti,${CMAKE_CURRENT_SOURCE_DIR}/std/graphics_window.anti"
        -P "${ANTIC_RUNNERS}/run_note_examples.cmake")

# No raylib type stands in a public signature of anti.graphics.
add_test(NAME graphics_signatures
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${ANTIC_STD_SOURCE_DIR}/graphics.anti"
        -P "${ANTIC_RUNNERS}/run_graphics_signatures.cmake")

# Plugins. The library of tests/plugin is built with --lib shared
# --no-runtime, so it carries no runtime and is bound against the host
# that loads it. The host asks it for the interface, counts what it made
# and closes it, and two programs take the provider of an injected field
# from it, one by path and one through the index of its directory.
#
# DESIGN: a Linux host links dynamically against glibc, because it can
# host a plugin, and a Windows plugin links against the import library of
# its host. The test runs on all three systems.
add_test(NAME plugin_host
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/host.expected"
        "-DPROVIDED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/provided.expected"
        -P "${ANTIC_RUNNERS}/run_plugin.cmake")

# A plugin whose interface takes and gives every kind of value: the host
# calls each function through the table of the interface, hands the
# library a closure and an object of its own, and ends an object the
# library made.
add_test(NAME plugin_kinds
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-kinds"
        "-DHOST=kinds_host"
        "-DLIBRARY=busy"
        "-DINTERFACE=kinds"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/kinds_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")

# The objects of a library that `live` counts and `unload` waits for: a
# local object of a class of the library is gone when its function
# returns, with a `destruct` and without one. T092 of
# docs/audit/tests-findings.md.
add_test(NAME plugin_locals
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-locals"
        "-DHOST=locals_host"
        "-DLIBRARY=locals"
        "-DINTERFACE=tasks"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/locals_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")

# An object of a library on the heap that holds an object of the library
# as a value counts once: its `created` hook marks the memory on the heap,
# and that of the value inside it does not, so the library unloads once
# the host ended what it holds.
add_test(NAME plugin_nested
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-nested"
        "-DHOST=nested_host"
        "-DLIBRARY=nested"
        "-DINTERFACE=tasks"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/nested_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")

# An unload while another thread runs the code of the library: while
# `reflect.new` runs the `construct` of a class of the library, and while
# `delete` runs the `destruct` of an object of it. Each is refused. S307
# and S308 of docs/audit/summary.md.
add_test(NAME plugin_stages
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-stages"
        "-DHOST=stages_host"
        "-DLIBRARY=stalls"
        "-DINTERFACE=stages"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/stages_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")

# A trace whose innermost frame lies in a library, read again after the
# unload of the library: its build id, the name of its function and the
# text of the trace. S306 of docs/audit/summary.md.
add_test(NAME plugin_trace
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-trace"
        "-DHOST=trace_host"
        "-DLIBRARY=tracer"
        "-DINTERFACE=traced"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/trace_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")

# A library that uses two modules of the standard library which its host
# imports and does not use itself. The library resolves them against the
# host. T093 of docs/audit/tests-findings.md.
add_test(NAME plugin_unused
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-unused"
        "-DHOST=stdlib_host"
        "-DLIBRARY=stdlib"
        "-DINTERFACE=tasks"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/stdlib_host.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
# R133 of "Rules of 2026-10-13" in docs/decisions.md: a library that uses
# two modules of the standard library which its host does not import fails
# to load, and the host handles the failure. A Windows plugin links against
# the import library of its host, where the same lack stops the link of
# the library, so the test runs on the other hosts.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME plugin_module_not_imported
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-module-not-imported"
            "-DHOST=bare_host"
            "-DLIBRARY=stdlib"
            "-DINTERFACE=tasks"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/bare_host.expected"
            -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
endif()
# R133 of "Rules of 2026-10-13": the message of such a load names the
# module the host lacks. The library uses `anti.time` alone, which imports
# nothing, so one module is missing on every host.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME plugin_module_named
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-module-named"
            "-DHOST=named_host"
            "-DLIBRARY=clock"
            "-DINTERFACE=tasks"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/named_host.expected"
            -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
endif()
# A shared library built with its own runtime and without --no-runtime
# carries no table of what it provides, and the load refuses it as no
# plugin. The message follows the path of the library.
add_test(NAME plugin_no_plugin
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-no-plugin"
        "-DHOST=named_host"
        "-DLIBRARY=clock"
        "-DINTERFACE=tasks"
        -DPLAIN=ON
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/named_host.plain.expected"
        -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
# The loader when a call of the system fails. A file <host>.faults of
# tests/plugin holds one case per line, its name and the value of
# ANTI_FAULT, as the files of tests/programs do, and the case runs the
# host with the library clock, which uses anti.time, as
# plugin_<host>_fault_<case>. faults_host imports anti.time and runs
# without a fault as plugin_faults_host. named_host does not import it, so
# the loader reads the library for the name of the module. A Windows
# plugin that lacks a module of its host does not link, as above. A file
# <host>.<case>.pattern beside the list holds a pattern of the output of a
# case that names the path of the library, in place of its expected file.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME plugin_faults_host
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-faults-host"
            "-DHOST=faults_host"
            "-DLIBRARY=clock"
            "-DINTERFACE=tasks"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/faults_host.expected"
            -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
endif()
if(ANTIC_FAULTS AND NOT ANTIC_HOST_OS STREQUAL "windows")
    foreach(host faults_host named_host)
        set(list "${CMAKE_CURRENT_SOURCE_DIR}/plugin/${host}.faults")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                     "${list}")
        file(STRINGS "${list}" cases REGEX "^[^#]")
        foreach(line IN LISTS cases)
            if(NOT line MATCHES "^([a-z0-9_]+) ([a-z]+:[0-9]+:[A-Z]+)$")
                message(FATAL_ERROR "${list}: `${line}` is no "
                                    "<case> <kind>:<n>:<error>")
            endif()
            set(case "${CMAKE_MATCH_1}")
            set(base "${CMAKE_CURRENT_SOURCE_DIR}/plugin/${host}.${case}")
            set(errors "")
            if(EXISTS "${base}.err")
                set(errors "-DERRORS=${base}.err")
            endif()
            if(EXISTS "${base}.pattern")
                list(APPEND errors "-DPATTERN=${base}.pattern")
            endif()
            add_test(NAME plugin_${host}_fault_${case}
                COMMAND "${CMAKE_COMMAND}"
                    "-DANTIC=$<TARGET_FILE:antic>"
                    "-DRUNTIME=${ANTIC_FAULTS_RUNTIME_DIR}"
                    "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
                    "-DSUFFIX=${plugin_suffix}"
                    "-DEXE=${plugin_exe}"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-faults/${host}-${case}"
                    "-DHOST=${host}"
                    "-DLIBRARY=clock"
                    "-DINTERFACE=tasks"
                    "-DEXPECTED=${base}.expected"
                    "-DFAULT=${CMAKE_MATCH_2}"
                    ${errors}
                    -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
        endforeach()
    endforeach()
endif()
# A provided class that the loader cannot build without arguments: one
# whose `construct` takes one, and one that holds such a class in a field
# no default fills. `instance` fails for each with the reason of the
# loader, by R134 of "Answers of 2026-10-18", and the link of the library
# succeeds.
foreach(library needy holder)
    add_test(NAME plugin_refused_${library}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-refused-${library}"
            "-DHOST=refused_host"
            "-DLIBRARY=${library}"
            "-DINTERFACE=tasks"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/refused_host_${library}.expected"
            -P "${ANTIC_RUNNERS}/run_plugin_kinds.cmake")
endforeach()
# The three checks of "Versions": the chain of the interface, the
# fields it declares and the slots the program reaches through it.
add_test(NAME plugin_versions
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-versions"
        -P "${ANTIC_RUNNERS}/run_plugin_versions.cmake")
# T220. A floor of nine parts.
add_test(NAME plugin_versions_parts
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DPARTS=yes"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-versions-parts"
        -P "${ANTIC_RUNNERS}/run_plugin_versions.cmake")
# T408. An entry that may fail, whose result changes between versions.
add_test(NAME plugin_versions_failing
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DSUFFIX=${plugin_suffix}"
        "-DEXE=${plugin_exe}"
        "-DFAILING=yes"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-versions-failing"
        -P "${ANTIC_RUNNERS}/run_plugin_versions.cmake")
# The table of stubs of a load when memory runs out, as the cases of
# <host>.faults above.
if(ANTIC_FAULTS AND NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME plugin_host_fault_index_memory
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DFAULT_RUNTIME=${ANTIC_FAULTS_RUNTIME_DIR}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-faults-index"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/host.expected"
            "-DPROVIDED=${CMAKE_CURRENT_SOURCE_DIR}/plugin/provided.expected"
            -P "${ANTIC_RUNNERS}/run_plugin.cmake")
    add_test(NAME plugin_versions_fault_stubs_memory
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DFAULT_RUNTIME=${ANTIC_FAULTS_RUNTIME_DIR}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DSUFFIX=${plugin_suffix}"
            "-DEXE=${plugin_exe}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/plugin-versions-faults"
            -P "${ANTIC_RUNNERS}/run_plugin_versions.cmake")
endif()

# ANTI_CONF names the file when the command line names none, and the
# command line wins when both name one. It is the one environment
# variable the runtime reads.
set_tests_properties(conf_environment conf_environment_option PROPERTIES
    ENVIRONMENT "ANTI_CONF=${CONF}/basic.toml")

# An empty ANTI_CONF names no file, as an unset one names none.
set_tests_properties(conf_environment_empty PROPERTIES ENVIRONMENT "ANTI_CONF=")

# A value past 1023 bytes, and a path outside ASCII, reach the runtime
# whole on every system. The long one names a file that is not there, and
# the other a copy of basic.toml in a directory whose name is not ASCII.
string(REPEAT "long/" 220 conf_long)
set_tests_properties(conf_environment_long PROPERTIES
    ENVIRONMENT "ANTI_CONF=${CONF}/${conf_long}nowhere.toml")
set(conf_utf8 "${CMAKE_CURRENT_BINARY_DIR}/conf-ü€")
add_test(NAME conf_environment_utf8_file
    COMMAND "${CMAKE_COMMAND}" -E copy "${CONF}/basic.toml"
        "${conf_utf8}/basic.toml")
set_tests_properties(conf_environment_utf8_file PROPERTIES
    FIXTURES_SETUP conf_utf8)
set_tests_properties(conf_environment_utf8 PROPERTIES
    ENVIRONMENT "ANTI_CONF=${conf_utf8}/basic.toml"
    FIXTURES_REQUIRED conf_utf8)

# The readers of the symbol table and the line table, on the binaries
# that this host links for the other targets.
antic_rt_sources(probe_sources symbols)
add_executable(symbols_probe trace/symbols_probe.c ${probe_sources})
target_link_libraries(symbols_probe PRIVATE antic_core)
target_include_directories(symbols_probe PRIVATE ../src/rt)
antic_coverage(symbols_probe)
foreach(target linux-x86_64 linux-arm64 macos-x86_64 macos-arm64)
    add_test(NAME trace_symbols_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DPROBE=$<TARGET_FILE:symbols_probe>"
            "-DSOURCE=${TRACE}/symbols.anti"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-${target}"
            -P "${ANTIC_RUNNERS}/run_symbols.cmake")
    set_tests_properties(trace_symbols_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# read_build_id of tests/build_id.cmake refuses a file with no build line,
# with two, or with an id that is not 64 digits.
add_test(NAME build_id_reader
    COMMAND "${CMAKE_COMMAND}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/build-id-reader"
        -P "${ANTIC_RUNNERS}/run_build_id_reader.cmake")
# The build id in the notice is the digest of the code. Two builds of one
# program carry the same id, and another program carries another. An
# object that opens and fails to read is refused.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME program_build_id
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
            "-DOTHER=${CMAKE_CURRENT_SOURCE_DIR}/programs/args.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/build-id"
            -P "${ANTIC_RUNNERS}/run_build_id.cmake")
endif()

# A program that imports a standard library module carries the package of
# the library, which is the reserved root anti.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME program_licenses_std
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/io.anti"
            "-DWANTED=ANTI_LICENSES_BEGIN|build [0-9a-f]+|package anti.rt [0-9.]+ 0BSD|package anti [0-9.]+ 0BSD|package com.example.hello 2.0.0 MIT"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/licenses-std"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DMUSL_VERSION=${ANTIC_MUSL_VERSION}"
            "-DMIMALLOC_VERSION=${ANTIC_MIMALLOC_VERSION}"
            -P "${ANTIC_RUNNERS}/run_licenses.cmake")
endif()

# Libraries for C, built with antic --lib and used from C programs on the
# host. Windows compiles the programs with the pinned clang against the
# mingw-w64 sysroot of the runtime archive and links them with lld-link.

# The text of a float takes no digit from the C library in any runtime of
# the archive. std/float_text.anti holds the text itself.
add_test(NAME float_digits
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DLLVM_AR=${ANTIC_LLVM_AR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/float_digits"
        -P "${ANTIC_RUNNERS}/run_float_digits.cmake")
foreach(case static shared exports two loader header bundle classes
        failing tuples flags variants nested simd names handlers ledger
        generics optional forms views never never_cpp ctypes
        ctypes_shared ctypes_bundle tight tight_aligned wide callbacks
        forged_notice doc_close constant_names tuple_names keyword_names
        levels copy_header created created_no_hooks notice_static
        keys_static)
    # The C program of ledger starts its threads with pthreads.
    if(case STREQUAL "ledger" AND ANTIC_HOST_OS STREQUAL "windows")
        continue()
    endif()
    # A trace on Windows reads the notice of a module that exports it, and
    # the program of forged_notice exports none.
    if(case STREQUAL "forged_notice" AND ANTIC_HOST_OS STREQUAL "windows")
        continue()
    endif()
    add_test(NAME clib_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/clib"
            "-DHEADERS=${CMAKE_CURRENT_SOURCE_DIR}/clib/headers"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/clib"
            "-DCASE=${case}"
            "-DCC=${ANTIC_TEST_CC}"
            "-DCXX=${ANTIC_TEST_CXX}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            "-DTARGET=${ANTIC_HOST_TARGET}"
            "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            -P "${ANTIC_RUNNERS}/run_clib.cmake")
    set_tests_properties(clib_${case} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()
# Two bundled libraries of each Windows target on every host. The pinned
# clang compiles the C program for the target and lld-link links it, and
# nothing runs.
if(ANTIC_LLVM_AR AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    foreach(target windows-x86_64 windows-arm64)
        if(target STREQUAL ANTIC_HOST_TARGET)
            continue()
        endif()
        add_test(NAME clib_bundle_${target}
            COMMAND "${CMAKE_COMMAND}"
                "-DANTIC=$<TARGET_FILE:antic>"
                "-DLLVM_AR=${ANTIC_LLVM_AR}"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/clib"
                "-DHEADERS=${CMAKE_CURRENT_SOURCE_DIR}/clib/headers"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/clib-${target}"
                "-DCASE=bundle"
                "-DCC=${CMAKE_C_COMPILER}"
                "-DCXX=${CMAKE_C_COMPILER}"
                "-DTARGET=${target}"
                "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                -DCROSS=ON
                -P "${ANTIC_RUNNERS}/run_clib.cmake")
        set_tests_properties(clib_bundle_${target} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
endif()

# A bundled library of each macOS target on every host. The pinned clang
# compiles the C programs against the sysroot of the runtime archive and
# ld64.lld links them, as antic links an Anti program. A Mac runs them,
# the ones of macos-x86_64 under Rosetta at v1, and every other host
# links them alone. clib_bundle_twice_<target> links two bundled libraries
# into one program and expects the duplicate symbol of their markers.
if(ANTIC_LLVM_AR AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    foreach(target macos-arm64 macos-x86_64)
        set(cross ON)
        set(options "")
        if(target STREQUAL ANTIC_HOST_TARGET)
            set(cross OFF)
        elseif(target STREQUAL ANTIC_EMULATED_TARGET)
            set(cross OFF)
            set(options "--cpu|v1")
        endif()
        foreach(case bundle twice)
            set(name clib_bundle_${target})
            if(case STREQUAL "twice")
                set(name clib_bundle_twice_${target})
            endif()
            add_test(NAME ${name}
                COMMAND "${CMAKE_COMMAND}"
                    "-DANTIC=$<TARGET_FILE:antic>"
                    "-DLLVM_AR=${ANTIC_LLVM_AR}"
                    "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                    "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/clib"
                    "-DHEADERS=${CMAKE_CURRENT_SOURCE_DIR}/clib/headers"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/clib-${target}"
                    "-DCASE=${case}"
                    "-DCC=${CMAKE_C_COMPILER}"
                    "-DCXX=${CMAKE_C_COMPILER}"
                    "-DTARGET=${target}"
                    "-DOPTIONS=${options}"
                    "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                    -DSYSROOT=ON
                    -DCROSS=${cross}
                    -P "${ANTIC_RUNNERS}/run_clib.cmake")
            set_tests_properties(${name} PROPERTIES
                SKIP_REGULAR_EXPRESSION "SKIP: ")
        endforeach()
    endforeach()
endif()

# The benchmarks of tests/bench: six Anti programs, each with a C twin
# that the pinned clang compiles at -O2. They take seconds and their times
# vary with the machine, so they stand outside the suite and outside the
# default build. `cmake --build build/host --target bench` builds the C
# twins, then run_bench.cmake compiles and runs every program and prints
# the table into build/host/tests/bench.md as well.
set(bench_programs scalar_loop objects builder simd_loop map_work hooks)
set(bench_executables "")
foreach(name IN LISTS bench_programs)
    add_executable(bench_${name} EXCLUDE_FROM_ALL bench/${name}.c)
    if(MSVC)
        target_compile_options(bench_${name} PRIVATE /O2)
    else()
        target_compile_options(bench_${name} PRIVATE -O2)
    endif()
    list(APPEND bench_executables bench_${name})
endforeach()
# The twin of map_work that reads its seed at run time, which run C of
# tests/bench/ablate/run.py times beside the twin.
add_executable(bench_map_work_rtseed EXCLUDE_FROM_ALL bench/map_work_rtseed.c)
if(MSVC)
    target_compile_options(bench_map_work_rtseed PRIVATE /O2)
else()
    target_compile_options(bench_map_work_rtseed PRIVATE -O2)
endif()
list(APPEND bench_executables bench_map_work_rtseed)
# mixed_work of tests/bench/ablate, the program of condition C1 in
# docs/work-order-llvm-optimization.md, has no C twin. run.py holds every
# build to the line of its baseline, and this test holds the baseline to
# the right line in release mode, so a fact that changes it fails the
# suite and not only a measurement.
antic_program_test(program_mixed_work
    "${CMAKE_CURRENT_SOURCE_DIR}/bench/ablate/mixed_work.anti"
    WORK "${CMAKE_CURRENT_BINARY_DIR}/bench_ablate")
# The same program through the LTO of lld in each mode of --lto, the step
# runtime-lto of the work order. It imports six modules of the standard
# library, so the runtime and the program meet in many places.
foreach(mode full thin)
    antic_program_test(program_mixed_work_lto_${mode}
        "${CMAKE_CURRENT_SOURCE_DIR}/bench/ablate/mixed_work.anti"
        OPTIONS --lto ${mode}
        WORK "${CMAKE_CURRENT_BINARY_DIR}/bench_ablate_lto_${mode}")
endforeach()
# The same program built with --profile-generate, run, merged by
# llvm-profdata and built again with --profile-use, the step pgo of the
# work order. Each build takes the default LTO of a release build and
# passes the test of the program.
add_test(NAME profile_guided
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/bench/ablate/mixed_work.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/profile_guided"
        "-DREFUSALS=ON"
        -P "${ANTIC_RUNNERS}/run_profile.cmake")
set_tests_properties(profile_guided PROPERTIES TIMEOUT 300)
# A program with a profile of its own run in each link of a release
# build, for the host and for the target it emulates.
set(profile_targets "${ANTIC_HOST_TARGET}")
if(ANTIC_EMULATED_TARGET)
    list(APPEND profile_targets "${ANTIC_EMULATED_TARGET}")
endif()
foreach(target IN LISTS profile_targets)
    set(options "")
    set(emulator "")
    if(target STREQUAL ANTIC_EMULATED_TARGET)
        set(options "${ANTIC_X86_64_OPTIONS}")
        set(emulator "${ANTIC_EMULATOR}")
    endif()
    foreach(lto full thin none)
        set(mode "${lto}")
        if(lto STREQUAL "full")
            set(mode "")
        endif()
        add_test(NAME profile_lto_${lto}_${target}
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/loops.anti"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/profile-lto/${lto}-${target}"
                "-DOPTIONS=${options}"
                "-DEMULATOR=${emulator}"
                "-DLTO=${mode}"
                -P "${ANTIC_RUNNERS}/run_profile.cmake")
        set_tests_properties(profile_lto_${lto}_${target} PROPERTIES
            TIMEOUT 300)
    endforeach()
endforeach()
add_custom_target(bench
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DOPT=${ANTIC_OPT}"
        "-DLLC=${ANTIC_LLC}"
        "-DBENCH=${CMAKE_CURRENT_SOURCE_DIR}/bench"
        "-DC_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/bench"
        "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/bench.md"
        -P "${ANTIC_RUNNERS}/run_bench.cmake"
    DEPENDS antic anti_std ${bench_executables}
    USES_TERMINAL
    VERBATIM)

# The matrix of constructs and contexts in tests/matrix, by decision 28 of
# "Decisions of 2026-10-11" in docs/decisions.md. A file there registers
# its tests by its name, and no list of this file names it.
#   <name>.anti with <name>.expected is a program. It runs in dev mode, in
#   release mode and with --memory-checks, as matrix_<name>_dev,
#   matrix_<name>_release and matrix_<name>_memory_checks. Each compares
#   the whole output with the one expected file, so the three agree.
#   <name>.anti with <name>.err is a refusal, matrix_<name>_refused,
#   through the runner of tests/errors: antic exits with 1 and prints the
#   bytes of the .err file.
# A <name>.args beside a program holds its arguments, as run_program.cmake
# reads them.
#   <name>_lib.anti beside the program <name>.anti, with no .expected and
#   no .err of its own, is the library module matrix.<name>_lib of the
#   program, the context "across a library file" of the definition of done
#   of docs/v2-spec.md. Each of the three tests compiles it to its library
#   file first, and the dev test to its dev object as well.
#   <name>_lib.h beside that library is its C header, the context "C
#   header". matrix_<name>_header writes the header with --lib static,
#   compares it byte for byte and compiles it as C.
# The test matrix_files refuses every other file, and done_covered reads
# the contexts a program states.
#
# DESIGN: ctest counts a test that its own time limit stops as failed
# whatever WILL_FAIL says, and a test that its runner fails as one that
# WILL_FAIL expects. A matrix test may show a defect that keeps antic or
# the program running, and tests/known-failures.txt must be able to list
# it. The runner therefore stops antic and the program after
# ANTIC_MATRIX_SECONDS each, and the limit of ctest stands above the two.
# A program with a library takes four such steps in the dev run, the
# library file, the dev object, the build of the program and its run, so
# its limit stands above the four.
set(ANTIC_MATRIX_SECONDS 60)
math(EXPR matrix_program_limit "2 * ${ANTIC_MATRIX_SECONDS} + 30")
math(EXPR matrix_library_limit "4 * ${ANTIC_MATRIX_SECONDS} + 30")
math(EXPR matrix_refusal_limit "${ANTIC_MATRIX_SECONDS} + 30")

set(MATRIX_WORK "${CMAKE_CURRENT_BINARY_DIR}/matrix")
file(MAKE_DIRECTORY "${MATRIX_WORK}/refused")

# The three tests of the program tests/matrix/<name>.anti.
# DESIGN: the dev build links the dev object of every module of the
# standard library the program imports, which antic_dev_imports reads from
# the source when the tree is configured. The source is therefore an input
# of the configure step, and a new import configures the tree again.
function(antic_matrix_program name)
    set(source "${MATRIX}/${name}.anti")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    antic_dev_imports(modules "${source}")
    set(library "")
    set(limit ${matrix_program_limit})
    if(EXISTS "${MATRIX}/${name}_lib.anti")
        set(limit ${matrix_library_limit})
        set(library LIBRARY "${MATRIX}/${name}_lib.anti" "${CMAKE_CURRENT_SOURCE_DIR}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${MATRIX}/${name}_lib.anti")
        antic_dev_imports(library_modules "${MATRIX}/${name}_lib.anti")
        list(APPEND modules ${library_modules})
        list(REMOVE_DUPLICATES modules)
    endif()
    foreach(module IN LISTS modules)
        antic_dev_object(${module})
    endforeach()
    antic_program_test(matrix_${name}_dev "${source}"
        OPTIONS --dev
        DEV ${modules}
        TIMEOUT ${ANTIC_MATRIX_SECONDS}
        WORK "${MATRIX_WORK}/dev"
        ${library})
    antic_program_test(matrix_${name}_release "${source}"
        TIMEOUT ${ANTIC_MATRIX_SECONDS}
        WORK "${MATRIX_WORK}/release"
        ${library})
    antic_program_test(matrix_${name}_memory_checks "${source}"
        OPTIONS --memory-checks
        TIMEOUT ${ANTIC_MATRIX_SECONDS}
        WORK "${MATRIX_WORK}/memory-checks"
        ${library})
    set_tests_properties(matrix_${name}_dev matrix_${name}_release
        matrix_${name}_memory_checks PROPERTIES TIMEOUT ${limit})
    # windows-arm64 has no runtime of AddressSanitizer and refuses the
    # option, which the test memory_checks holds. The test stays
    # registered there, so a line of tests/known-failures.txt names a test
    # on every host.
    if(ANTIC_HOST_TARGET STREQUAL "windows-arm64")
        set_tests_properties(matrix_${name}_memory_checks PROPERTIES
            DISABLED TRUE)
    endif()
endfunction()

# The refusal of tests/matrix/<name>.anti. A message names the file alone,
# so antic runs in the directory of the program, and it runs the whole
# build, so a refusal of any pass counts.
function(antic_matrix_refusal name)
    add_expect_test(matrix_${name}_refused STATUS 1
        TIMEOUT ${ANTIC_MATRIX_SECONDS}
        DIRECTORY "${MATRIX}"
        EXPECTED "${MATRIX}/${name}.err"
        COMMAND "$<TARGET_FILE:antic>" --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${MATRIX_WORK}/refused/${name}" "${name}.anti")
    set_tests_properties(matrix_${name}_refused PROPERTIES
        TIMEOUT ${matrix_refusal_limit})
endfunction()

file(GLOB matrix_sources CONFIGURE_DEPENDS "${MATRIX}/*.anti")
# The expected files decide what a source registers, so a new one
# configures the tree again as a new source does.
file(GLOB matrix_results CONFIGURE_DEPENDS "${MATRIX}/*.expected"
     "${MATRIX}/*.err")
# The C header of the library tests/matrix/<name>_lib.anti, against
# tests/matrix/<name>_lib.h.
function(antic_matrix_header name)
    add_test(NAME matrix_${name}_header
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            "-DLIBRARY=${MATRIX}/${name}_lib.anti"
            "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DCC=${ANTIC_TEST_CC}"
            "-DTIMEOUT=${ANTIC_MATRIX_SECONDS}"
            "-DWORK=${MATRIX_WORK}/header/${name}"
            -P "${ANTIC_RUNNERS}/run_matrix_header.cmake")
    set_tests_properties(matrix_${name}_header PROPERTIES
        TIMEOUT ${matrix_refusal_limit})
endfunction()

file(GLOB matrix_headers CONFIGURE_DEPENDS "${MATRIX}/*_lib.h")
foreach(source IN LISTS matrix_sources)
    get_filename_component(name "${source}" NAME_WE)
    set(expected "${MATRIX}/${name}.expected")
    set(refused "${MATRIX}/${name}.err")
    if(expected IN_LIST matrix_results AND NOT refused IN_LIST matrix_results)
        antic_matrix_program(${name})
        if("${MATRIX}/${name}_lib.h" IN_LIST matrix_headers)
            antic_matrix_header(${name})
        endif()
    elseif(refused IN_LIST matrix_results AND NOT expected IN_LIST matrix_results)
        antic_matrix_refusal(${name})
    endif()
endforeach()
# R050 of "Rules of 2026-10-13": the Universal C Runtime has no memory above
# the alignment of malloc that `free` releases, so `alloc(T, n)` of a type
# aligned above 16 stands at 16 on a Windows host. The entry on R050 under
# "What the rules run added" in docs/decisions.md holds it. The tests stay
# registered there, as the tests of --memory-checks do on windows-arm64.
if(ANTIC_HOST_OS STREQUAL "windows")
    set_tests_properties(matrix_types_alloc_of_a_type_aligned_above_16_dev
        matrix_types_alloc_of_a_type_aligned_above_16_release
        matrix_types_alloc_of_a_type_aligned_above_16_memory_checks
        PROPERTIES DISABLED TRUE)
endif()
# The fuzzer of tools/fuzz, after Csmith, docs/notes/fuzz.md. fuzz_smoke
# writes the programs of the seeds 1 to 20, builds each in dev mode, in
# release mode and with --memory-checks, and compares the three runs. A
# find is saved under its work directory. fuzz_reduce shrinks a find of
# the kind `refused` to the line that shows it.
# DESIGN: twenty seeds take about 15 s on the development Mac with ten at
# once, and the task of the fuzzer asks for under a minute. The limit of
# ctest stands above that for the sanitizer trees, whose antic is slower.
add_test(NAME fuzz_smoke
    COMMAND "${CMAKE_COMMAND}" ${ANTIC_AND_RUNTIME}
        -DFIRST=1 -DCOUNT=20 -DJOBS=10
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fuzz/smoke"
        "-DFINDS=${CMAKE_CURRENT_BINARY_DIR}/fuzz/finds"
        -P "${PROJECT_SOURCE_DIR}/tools/fuzz/run.cmake")
set_tests_properties(fuzz_smoke PROPERTIES TIMEOUT 300)
add_test(NAME fuzz_reduce
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        ${ANTIC_AND_RUNTIME}
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fuzz/reduce"
        -P "${ANTIC_RUNNERS}/run_fuzz_reduce.cmake")
# The dev object of anti.lang that the fuzzer keeps is written again for
# another antic or another library file, and kept for the same.
foreach(case without_key other_key same_key)
    add_test(NAME fuzz_lang_object_${case}
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
            ${ANTIC_AND_RUNTIME} "-DCASE=${case}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fuzz/lang-object-${case}"
            -P "${ANTIC_RUNNERS}/run_fuzz_lang_object.cmake")
endforeach()

# Programs of the classes area once more under an option that takes a part
# of the class away. --no-reflect drops the field lists, and the default
# `equals` and `hash`, `is`, `as` and `dup` give what they give with them.
# --no-hooks drops the hook sites, and `construct` and `destruct` run as
# they run with them. Each takes the expected output of its matrix tests.
foreach(name equality field_kinds conversions copies
        call_through_a_function_field)
    antic_program_test(matrix_classes_${name}_no_reflect
        "${MATRIX}/classes_${name}.anti"
        OPTIONS "--no-reflect"
        WORK "${MATRIX_WORK}/no-reflect")
endforeach()
foreach(name objects construct_order)
    antic_program_test(matrix_classes_${name}_no_hooks
        "${MATRIX}/classes_${name}.anti"
        OPTIONS "--no-hooks"
        WORK "${MATRIX_WORK}/no-hooks")
endforeach()
# The `changed` hook of the first and the second field of a class and of
# its base, under --trace writes. The matrix runs the program without the
# option, where it prints no line of the hook, so this case has an expected
# file of its own beside those of hook_trace.
antic_program_test(matrix_classes_changed_hook_of_the_second_field_trace_writes
    "${MATRIX}/classes_changed_hook_of_the_second_field.anti"
    OPTIONS "--trace,--trace,writes"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_changed_fields.writes.expected"
    WORK "${MATRIX_WORK}/trace-writes")
# A write to a bitfield of a traced class calls `changed` with the record
# of the bitfield under --trace writes. T114 of
# docs/audit/tests-findings.md.
antic_program_test(matrix_classes_changed_hook_of_a_bitfield_trace_writes
    "${MATRIX}/classes_changed_hook_of_a_bitfield.anti"
    OPTIONS "--trace,--trace,writes"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_changed_bitfield.writes.expected"
    WORK "${MATRIX_WORK}/trace-writes-bitfield")
# A write to a `transient` field of a traced class calls no `changed`,
# since the field list of its descriptor holds no record of the field. The
# write to the field before it calls the hook.
antic_program_test(matrix_classes_changed_hook_of_a_transient_field_trace_writes
    "${MATRIX}/classes_changed_hook_of_a_transient_field.anti"
    OPTIONS "--trace,--trace,writes"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_changed_transient.writes.expected"
    WORK "${MATRIX_WORK}/trace-writes-transient")
# A `--trace` pattern that names a generic class reaches the copy
# `Box<int>`, as `trace class` before the generic marks every copy. The
# matrix runs the program without the option, where it prints no line of
# the hook. T433 of docs/audit/tests-findings.md.
antic_program_test(matrix_classes_trace_pattern_of_a_generic_class_pattern
    "${MATRIX}/classes_trace_pattern_of_a_generic_class.anti"
    OPTIONS "--trace,Box"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_trace_generic.pattern.expected"
    WORK "${MATRIX_WORK}/trace-pattern-generic")
# A pattern that names another class reaches no copy of the generic.
antic_program_test(matrix_classes_trace_pattern_of_a_generic_class_other
    "${MATRIX}/classes_trace_pattern_of_a_generic_class.anti"
    OPTIONS "--trace,Watch"
    EXPECTED "${MATRIX}/classes_trace_pattern_of_a_generic_class.expected"
    WORK "${MATRIX_WORK}/trace-pattern-generic-other")
# A write under --trace writes that calls no `changed`: a write to a field
# of a class that asks for no call hooks, to a field of a struct and to a
# local. A write to a field of an instrumented class before each calls the
# hook. The matrix runs each program without the option.
foreach(case "class_without_trace|untraced" "field_of_a_struct|struct"
        "local|local")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 case_source)
    list(GET parts 1 case_expected)
    antic_program_test(matrix_classes_changed_hook_of_a_${case_source}_trace_writes
        "${MATRIX}/classes_changed_hook_of_a_${case_source}.anti"
        OPTIONS "--trace,--trace,writes"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/programs/hook_changed_${case_expected}.writes.expected"
        WORK "${MATRIX_WORK}/trace-writes-${case_expected}")
endforeach()
# `join` of a job without a result and `join_all` call the runtime without
# the `joined` hook under --no-hooks.
antic_program_test(matrix_threads_jobs_no_hooks
    "${MATRIX}/threads_jobs.anti"
    OPTIONS "--no-hooks"
    WORK "${MATRIX_WORK}/no-hooks")
# A dev build checks and marks each job of `join_all` in turn, and under
# --no-hooks it joins each without the `joined` hook as well.
antic_program_test(matrix_threads_jobs_dev_no_hooks
    "${MATRIX}/threads_jobs.anti"
    OPTIONS "--dev" "--no-hooks"
    WORK "${MATRIX_WORK}/dev-no-hooks")

# Programs of more than one module, the library files and the refusals
# at the boundary of a module.

# The runtime's module path belongs to no compilation, the anti root needs
# --anti-internal for a library, and a library path of one segment warns.
add_expect_test(error_runtime_module STATUS 1
    PATTERN "^antic: .*/errors/anti/rt\\.anti: the module path `anti\\.rt` is the runtime's"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${CMAKE_CURRENT_SOURCE_DIR}/errors"
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/rt.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/anti/rt.anti")

add_expect_test(error_reserved_library STATUS 1
    PATTERN "^antic: .*/modules/anti/text\\.anti: the module path `anti\\.text` is reserved for the language's own libraries"
    COMMAND "$<TARGET_FILE:antic>" -c -I "${CMAKE_CURRENT_SOURCE_DIR}/modules"
            -o "${CMAKE_CURRENT_BINARY_DIR}/anti_text.antl"
            "${CMAKE_CURRENT_SOURCE_DIR}/modules/anti/text.anti")

add_test(NAME antl_internal
    COMMAND antic -c --anti-internal -I "${CMAKE_CURRENT_SOURCE_DIR}/modules"
            -o "${CMAKE_CURRENT_BINARY_DIR}/anti_text.antl"
            "${CMAKE_CURRENT_SOURCE_DIR}/modules/anti/text.anti")

# An `anti.regex` whose functions take fewer parameters, or other types,
# than the calls the checker writes. The checker refuses each call and
# reads no parameter the function lacks.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/damaged/anti")
add_test(NAME antl_regex_damaged
    COMMAND antic -c --anti-internal -I "${CMAKE_CURRENT_SOURCE_DIR}/modules"
            -o "${CMAKE_CURRENT_BINARY_DIR}/damaged/anti/regex.antl"
            "${CMAKE_CURRENT_SOURCE_DIR}/modules/anti/regex.anti")
set_tests_properties(antl_regex_damaged PROPERTIES
    FIXTURES_SETUP regex_damaged)
add_expect_test(error_regex_damaged STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/regex_damaged.err"
    COMMAND "$<TARGET_FILE:antic>" --front-end --runtime "${ANTIC_RUNTIME_DIR}"
            -I "${CMAKE_CURRENT_BINARY_DIR}/damaged" regex_damaged.anti)
set_tests_properties(error_regex_damaged PROPERTIES
    FIXTURES_REQUIRED regex_damaged)

file(MAKE_DIRECTORY "${LIBS}/com/example")

add_test(NAME antl_scale
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DSOURCE=${MODULES}/com/example/scale.anti"
        "-DROOT=${MODULES}"
        "-DOPTIONS=--package-name|com.example|--package-version|1.2.4|--license|MIT|--license-text|${MODULES}/LICENSE.txt|--attribution|Copyright 2026 Example|--dependency|com.example.vec,^1.2,https://anti.example.com/repo"
        "-DOUTPUT=${LIBS}/com/example/scale.antl"
        "-DEXPECTED=${MODULES}/scale.antl.hex"
        -P "${ANTIC_RUNNERS}/run_antl.cmake")
set_tests_properties(antl_scale PROPERTIES FIXTURES_SETUP scale_antl)

# The line form and the block form of the doc comments write one file. The
# two sources put every item on the same line, with blank lines where the
# other form needs more, because a library file records the line of every
# statement.
add_test(NAME antl_docs_lines
    COMMAND antic -c -I "${MODULES}/lines" -o "${LIBS}/lines.antl"
            "${MODULES}/lines/com/example/geo.anti")
set_tests_properties(antl_docs_lines PROPERTIES FIXTURES_SETUP docs_lines)
add_test(NAME antl_docs_blocks
    COMMAND antic -c -I "${MODULES}/blocks" -o "${LIBS}/blocks.antl"
            "${MODULES}/blocks/com/example/geo.anti")
set_tests_properties(antl_docs_blocks PROPERTIES FIXTURES_SETUP docs_blocks)
add_test(NAME antl_docs_equivalent
    COMMAND "${CMAKE_COMMAND}" -E compare_files "${LIBS}/lines.antl"
            "${LIBS}/blocks.antl")
set_tests_properties(antl_docs_equivalent PROPERTIES
    FIXTURES_REQUIRED "docs_lines;docs_blocks")

# The `///` comments of private items are never stored. The source under
# private_docs carries them on a private function of a generic class and on
# the functions, the fields and a constant of a private class. The source
# under private_plain has `//` in their place on the same lines, so the two
# files are one. T422 of docs/audit/tests-findings.md.
add_test(NAME antl_private_docs_with
    COMMAND antic -c -I "${MODULES}/private_docs"
            -o "${LIBS}/private_docs.antl"
            "${MODULES}/private_docs/com/example/notes.anti")
set_tests_properties(antl_private_docs_with PROPERTIES
    FIXTURES_SETUP private_docs_with)
add_test(NAME antl_private_docs_without
    COMMAND antic -c -I "${MODULES}/private_plain"
            -o "${LIBS}/private_plain.antl"
            "${MODULES}/private_plain/com/example/notes.anti")
set_tests_properties(antl_private_docs_without PROPERTIES
    FIXTURES_SETUP private_docs_without)
add_test(NAME antl_private_docs_left_out
    COMMAND "${CMAKE_COMMAND}" -E compare_files "${LIBS}/private_docs.antl"
            "${LIBS}/private_plain.antl")
set_tests_properties(antl_private_docs_left_out PROPERTIES
    FIXTURES_REQUIRED "private_docs_with;private_docs_without")

# A library with a generic carries the checked tree of its body, which
# every host writes byte for byte the same. pick.antl.hex lists them.
add_test(NAME antl_generic
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DSOURCE=${MODULES}/generics/com/example/pick.anti"
        "-DROOT=${MODULES}/generics"
        "-DOUTPUT=${LIBS}/pick.antl"
        "-DEXPECTED=${MODULES}/generics/pick.antl.hex"
        -P "${ANTIC_RUNNERS}/run_antl.cmake")

add_test(NAME antl_twice
    COMMAND antic -c -I "${MODULES}" -I "${LIBS}"
            -o "${LIBS}/com/example/twice.antl"
            "${MODULES}/com/example/twice.anti")
set_tests_properties(antl_twice PROPERTIES
    FIXTURES_REQUIRED scale_antl FIXTURES_SETUP twice_antl)

# A library whose interface holds a class and an enum: the file carries
# the layout, the chain, the table and the descriptor of the class, and
# the public functions of its body.
add_test(NAME classlib
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/modules/classlib"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/classlib"
        -P "${ANTIC_RUNNERS}/run_classlib.cmake")

# The `trace` marking of a class crosses a module boundary in the library
# file, so a write to a field of that class calls `changed` where the
# write stands. The `enter` and `leave` of a function stand in its body,
# so the build of the module that holds the body decides them. The
# library here is built with --trace and without --trace writes, and the
# program with both.
antic_modules_test(hooks
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/hooks"
    LIBRARIES store
    PROGRAM client
    STD lang
    OPTIONS --trace --trace writes
    LIB_OPTIONS --trace
    WORK "${CMAKE_CURRENT_BINARY_DIR}/hooks-modules")

# The pattern of `--trace` names a package above the module of a class
# that asks for no call hooks. The library is built with `--trace com`,
# and the program without the option.
antic_modules_test(trace_package
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/trace_package"
    LIBRARIES plain
    PROGRAM client
    STD lang
    LIB_OPTIONS --trace com
    WORK "${CMAKE_CURRENT_BINARY_DIR}/trace-package-modules")

# A pattern of `--trace` that stands where a package above the module
# would and names another, `org` for `com.example.plain`, reaches no class.
# The library is built with `--trace org`, and the program without the
# option.
antic_modules_test(trace_other_package
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/trace_package"
    LIBRARIES plain
    PROGRAM untraced
    STD lang
    LIB_OPTIONS --trace org
    WORK "${CMAKE_CURRENT_BINARY_DIR}/trace-other-package-modules")

# A program of two modules holds one descriptor and one table per class,
# so `is`, `==`, `equals` and `reflect.new` agree whichever module made
# the object, in release mode and in dev mode
antic_modules_test(shared_class
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/shared"
    LIBRARIES points
    PROGRAM client
    STD lang mem text reflect
    WORK "${CMAKE_CURRENT_BINARY_DIR}/shared")
# reflect.call of a function of a class of a library whose parameter is
# an enum of the library, with numbers that the enum does not declare
antic_modules_test(reflect_enum
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/reflect_enum"
    LIBRARIES fans
    PROGRAM client
    STD lang mem text reflect
    WORK "${CMAKE_CURRENT_BINARY_DIR}/reflect-enum")
# reflect.call of a function whose parameter is an enum of a library whose
# name starts with the name of an enum of another library and a dot
antic_modules_test(reflect_enum_names
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/reflect_enum_names"
    LIBRARIES fans fans/speed
    PROGRAM client
    STD lang mem text reflect
    WORK "${CMAKE_CURRENT_BINARY_DIR}/reflect-enum-names")
# Two modules declare a class of one name, and `reflect.new` finds it by
# its module path alone
antic_modules_test(same_name
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/same_name"
    LIBRARIES left right
    PROGRAM pick
    STD lang mem text reflect
    WORK "${CMAKE_CURRENT_BINARY_DIR}/same-name")
# A chain of classes over three modules, each naming its base with the
# module it comes from
antic_modules_test(inherits
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/chain"
    LIBRARIES animal dog
    PROGRAM chain
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/chain")
# A class of a library module fills the table of its base and that of its
# interface, each a class of another module, so its library file records
# two writes of tables
antic_modules_test(two_tables
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/two_tables"
    LIBRARIES animal tally dog
    PROGRAM two_tables
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/two-tables")
# Ownership over two modules: the teardown and the copy of a class call
# those of the base, the inline field and the elements that another module
# declares
antic_modules_test(owned
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/owned"
    LIBRARIES parts
    PROGRAM crate
    WORK "${CMAKE_CURRENT_BINARY_DIR}/owned")

# Generics over a module boundary: a program and a second library use the
# generics of a library with their own arguments. Each makes its copies
# from the checked tree the library file carries, and a copy two modules
# make is one type and one symbol. Release mode and dev mode print the
# same.
antic_modules_test(generics
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generics"
    LIBRARIES gen mid
    PROGRAM client
    STD lang mem text
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generics")

# The constants of copies of a generic class of a library, named outside
# the class as `Name.CONST`. T202 of docs/audit/tests-findings.md: the
# library file carries no constant of a generic.
antic_modules_test(generic_constant
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_constant"
    LIBRARIES lib
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic_constant")

# A generic of a library whose constraint names its own parameter, `T:
# Before<T>`, which a class of the program meets. T261 of
# docs/audit/tests-findings.md: the library file of such a generic.
antic_modules_test(constraint_own_parameter
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/constraint_own_parameter"
    LIBRARIES order
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/constraint_own_parameter")

# Direct imports. A program and a library name the items of another
# library without its module name, and reach the module by its name as
# well. A generic among them has its copy made in the program.
antic_modules_test(direct
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/direct"
    LIBRARIES shapes frame
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/direct")

# `may fail` over a module boundary: the library file records the flag, so
# the program handles the error, `try` forwards it and `undo` runs on the
# fail path alone.
antic_modules_test(failing
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/failing"
    LIBRARIES counter
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/failing")

# Default values over a module boundary: the library file carries the
# default of each parameter, and `here` is the position of the call in the
# program.
antic_modules_test(default
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/defaults"
    LIBRARIES greeter
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/defaults")

# A tuple over a module boundary: the library file carries the tuple of
# each signature, so the two modules name one type and the program takes
# the elements apart.
antic_modules_test(tuple
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/tuples"
    LIBRARIES pairs
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/tuples")

# A variant of a library, which another module builds and switches on
# with every case named. It tests one with `is` and `if let` and passes
# it back inside a struct of the library.
antic_modules_test(variant
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/variants"
    LIBRARIES geo
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/variants")

# A variant of a library whose cases hold no fields, so its library file
# carries the tag alone and no union.
antic_modules_test(variant_without_fields
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/variant_without_fields"
    LIBRARIES modes
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/variant_without_fields")

# A public class of a library whose layout holds types nested in it,
# which another module lays out, builds and calls.
antic_modules_test(nested
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/nested"
    LIBRARIES people
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/nested")

# The hash of the types of a library and its generics that hash and order,
# which another module uses and hashes inside a struct of its own.
antic_modules_test(hashing
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/hashing"
    LIBRARIES keys
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/hashing")

# The operators of a library reach the private fields and functions of its
# classes, a generic one among them, in the copies another module makes.
antic_modules_test(access
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/access"
    LIBRARIES ledger
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/access")

# A generic class with operator hooks in a library, which another module
# compares, adds, indexes and walks. The library file carries the mark of
# each hook, in the class and at module level.
antic_modules_test(generic_hooks
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_hooks"
    LIBRARIES row
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-hooks")

# A collection, its iterator and a struct with the language hooks in a
# library, which another module walks, indexes and collects.
antic_modules_test(iteration
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/iteration"
    LIBRARIES bag
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/iteration")

# Closures and functions passed to the parameters of a library.
# The library file carries each parameter in its form. A `concurrent` one
# reaches the workers of `parallel`, and a `keep` one stores a C function
# pointer.
antic_modules_test(closures
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/closures"
    LIBRARIES walk
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/closures")

# The constructs of the flow area in the functions of a library module,
# plain and generic. The library file carries the checked tree of each
# generic one, and the client compiles its copy.
# docs/notes/test-matrix.md names the cells.
antic_modules_test(flow
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/flow"
    LIBRARIES flow
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/flow")

# The types of the area types in a library module: a packed struct, an
# aligned one, bitfields, a union, an enum over a base, two variants, two
# aliases, a generic packed struct and the marks `keep` and `concurrent`
# of a parameter. The client reads, writes and measures each across the
# module boundary. docs/notes/test-matrix.md names the cells.
antic_modules_test(types
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/types"
    LIBRARIES types
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/types")

# The constructs of the values area in the functions of a library module,
# plain and generic, as modules_flow holds those of the flow area. The
# library writes `f"..."` and a pattern literal, so its dev link takes the
# dev objects of anti.text and anti.regex.
antic_modules_test(values
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/values"
    LIBRARIES values
    PROGRAM client
    STD lang mem text regex
    WORK "${CMAKE_CURRENT_BINARY_DIR}/values")

# The constructs of the ownership area in the functions of a library
# module, plain and generic, as modules_flow holds those of the flow area.
# The client makes, copies and deletes an object of a class of the library
# as well, so the teardown and the copy of that class run across the
# module boundary.
antic_modules_test(ownership
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/ownership"
    LIBRARIES ownership
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/ownership")

# The constructs of the errors area in the functions of a library module,
# plain and generic, as modules_flow holds those of the flow area. The
# client handles the errors of the library and tests the class of one that
# the library declares.
antic_modules_test(errors
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/errors"
    LIBRARIES errors
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/errors-modules")

# The constructs of the threads area in the functions of a library module,
# plain and generic, as modules_flow holds those of the flow area. The
# client runs four workers of the library: two named through a direct
# import, and two named by their module after the arrow.
antic_modules_test(threads
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/threads"
    LIBRARIES threads
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/threads-modules")

# The constructs of the classes area in a library module: the classes with
# their members, and each construct in a function, plain and generic, as
# modules_flow holds those of the flow area. The client inherits a class
# of the library and implements an interface of it, and reaches the
# constants, the static fields, the operators and the generics from there.
antic_modules_test(classes
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/classes"
    LIBRARIES classes
    PROGRAM client
    STD lang mem reflect text
    WORK "${CMAKE_CURRENT_BINARY_DIR}/classes-modules")

# A public static field and a public constant of a class of a library
# module, reached from the client as `counter.Counter.total` and
# `counter.Counter.STEP`. T076 of docs/audit/tests-findings.md.
antic_modules_test(class_members
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/class_members"
    LIBRARIES counter
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/class-members-modules")

# A constant of a class read in a generic function of a library module,
# whose copy the client compiles. T029 of docs/audit/tests-findings.md,
# which modules_generic_atomic shows for a static field.
antic_modules_test(generic_class_constant
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_class_constant"
    LIBRARIES limits
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-class-constant-modules")

# The forms of a library file that no other library holds: a constant that
# is the negative and one that is the complement of a size, a struct that
# names its own copy, a singleton, a `provides` line and an `inject final`
# field.
antic_modules_test(library_forms
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/library_forms"
    LIBRARIES parts
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/library-forms-modules")

# `dispatch`, `join` and `join_all` in a generic function of a library
# module, whose copy the client compiles. T061 of
# docs/audit/tests-findings.md.
antic_modules_test(generic_dispatch
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_dispatch"
    LIBRARIES jobs
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-dispatch-modules")

# A range without a name and a walk through a pointer to a type parameter,
# each in a generic function of a library module, whose copies the client
# compiles from the library file.
antic_modules_test(generic_loops
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_loops"
    LIBRARIES loops
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-loops-modules")

# `supports` of a library of plugins in a generic function of a library
# module, whose copy the client compiles. The checked tree in the library
# file carries the descriptor of the interface the call names.
antic_modules_test(generic_plugin
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_plugin"
    LIBRARIES hosts
    PROGRAM client
    STD plugin lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-plugin-modules")

# The origin of a `fail` and the position of a `here` in a generic function
# of a library module, whose copy the client compiles. T043 of
# docs/audit/tests-findings.md.
antic_modules_test(generic_origin
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_origin"
    LIBRARIES origin
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-origin")

# A generic function and a generic class of a library module that change
# a `static atomic` field. The client makes its copies from the library
# file, and so does a second library, mid, whose library file then names
# the field of the first. T029 of docs/audit/tests-findings.md.
antic_modules_test(generic_atomic
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_atomic"
    LIBRARIES tally mid
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic_atomic")

# The `get` of a copy of a generic singleton of a library module. The
# library file holds the copy of `int`, and the client and a second
# library, mid, make the copy of `u8` each, which gives one instance.
# T440 of docs/audit/tests-findings.md.
antic_modules_test(generic_singleton
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_singleton"
    LIBRARIES registry mid
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic_singleton")

# A generic list of a library module whose nodes own their successor, and
# whose functions move a node with `take`. The client makes its copies
# from the tree the library file carries, by Q17 of "Answers of
# 2026-10-24".
antic_modules_test(generic_take
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_take"
    LIBRARIES chain
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic_take")

# T367 of docs/audit/tests-findings.md. A literal of the copy that a
# library module names with `export type` leaves out the fields with
# defaults, which the library file carries.
antic_modules_test(copy_defaults
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/copy_defaults"
    LIBRARIES boxes
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/copy_defaults")

# 3 of "Answers of 2026-11-21" in docs/decisions.md. The client refers to
# the symbols of the copy that the library names with `export type`, so an
# object the library made is an object of the same copy there.
antic_modules_test(copy_symbols
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/copy_symbols"
    LIBRARIES boxes
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/copy_symbols")

# A class of a library module built with arguments under the name of its
# module, `built.Built(4)` and `alloc built.Built(5)`. T030 of
# docs/audit/tests-findings.md.
antic_modules_test(qualified_arguments
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/qualified_arguments"
    LIBRARIES built
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/qualified_arguments")

# A Mutex in a struct of a library and channels that pass between the
# program and a library, which drains one and selects over two.
antic_modules_test(sync
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/sync"
    LIBRARIES queue
    PROGRAM client
    TIMEOUT 120
    WORK "${CMAKE_CURRENT_BINARY_DIR}/sync")

# The area modules of docs/notes/test-matrix.md: what crosses the boundary
# of a module. Each test below holds one side of that boundary, and the
# note names the test of each cell.

# Every kind of item a module makes public, reached by the name of the
# module, by an alias of the module and by a direct import.
antic_modules_test(items
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/items"
    LIBRARIES items
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/items-modules")

# Every kind of item at the level `internal`, reached from a module of the
# same package, and the protected members of a class of the library from a
# class below it.
antic_modules_test(levels
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/levels"
    LIBRARIES levels
    PROGRAM near
    OPTIONS --package-name com.example
    LIB_OPTIONS --package-name com.example
    WORK "${CMAKE_CURRENT_BINARY_DIR}/levels-modules")

# One function of a library per kind of value, which takes the kind and
# gives it back to another module.
antic_modules_test(kinds
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/kinds"
    LIBRARIES kinds
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/kinds-modules")

# The default of a bitfield of a class of a library, which a client writes
# into the unit the bitfields share.
antic_modules_test(bitfield_defaults
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/bitfield_defaults"
    LIBRARIES bits
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/bitfield-defaults-modules")

# A function of a library as the default of a field of its class.
antic_modules_test(function_default
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/function_default"
    LIBRARIES handlers
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/function-default-modules")

# The default of a field of a class of a library, one field per kind of
# value a default takes, read by a client that names no field.
antic_modules_test(field_defaults
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/field_defaults"
    LIBRARIES defaults
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/field-defaults-modules")

# Fields of a class of a library whose defaults hold a class value or a
# function: a `?T` of a class value with the default `none` and with a
# handle, a struct of a class value and bitfields in two units and an
# `own fn`, read by a client that derives from the class and by one that
# builds it.
antic_modules_test(optional_class_field
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/optional_class_field"
    LIBRARIES held
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/optional-class-field-modules")

# `exit` of C that a library declares to never return and the client
# declares without `never`, so the call of the client ends its path too.
antic_modules_test(never_extern
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/never_extern"
    LIBRARIES ends
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/never-extern-modules")

# A generic class of a library that inherits a class of the library. The
# reader of the library file takes the base into the digest of the
# generic, and a copy of the client replaces a function of the base.
antic_modules_test(generic_base
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_base"
    LIBRARIES shapes
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-base-modules")

# A field `own ?fn` of a class of a library with the default `none`, which
# a client that derives from the class and one that builds it take from
# the library file and free at `delete`. T239 of
# docs/audit/tests-findings.md.
antic_modules_test(own_function_default
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/own_function_default"
    LIBRARIES held
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/own-function-default-modules")

# A field of a class of a library whose default is a literal of a class
# that the library declares after it.
antic_modules_test(later_class_default
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/later_class_default"
    LIBRARIES later
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/later-class-default-modules")

# The defaults of a class of a library over a length computed from
# `size_of`, by R043 of "Rules of 2026-10-13". The library file holds the
# value once, and the client fills the elements of its target.
antic_modules_test(default_lengths
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/default_lengths"
    LIBRARIES rooms
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/default-lengths-modules")

# A library file carries the lengths of a struct that shift and compare a
# size the target decides, and a bitfield of a `u16` unit.
antic_modules_test(symbolic_lengths
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/symbolic_lengths"
    LIBRARIES sizes
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/symbolic-lengths-modules")

# A `construct` that fails tears down the base whose `construct` finished,
# by R114 and R025 of "Rules of 2026-10-13", where the base is a class of
# the library and where the failing class is one.
antic_modules_test(construct_fails
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/construct_fails"
    LIBRARIES parts
    STD lang
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/construct-fails-modules")

# The defaults of a generic class of a library that name its constant
# parameter, by R045 of "Rules of 2026-10-13". Each copy of the client
# takes them with its own number in place.
antic_modules_test(generic_defaults
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_defaults"
    LIBRARIES rows
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-defaults-modules")

# The default of a field whose type is an optional value, in a class of a
# library. T085 of docs/audit/tests-findings.md.
antic_modules_test(optional_default
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/optional_default"
    LIBRARIES holder
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/optional-default-modules")

# A literal of a case of a generic variant of a library, written under the
# name of the module with its type arguments. T091 of
# docs/audit/tests-findings.md.
antic_modules_test(generic_variant
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_variant"
    LIBRARIES maybe
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-variant-modules")

# A diamond of four modules: two libraries import a third, and the program
# imports the two. The program holds one descriptor per class, one static
# field, one singleton and one copy of a generic per type argument, and
# three modules declare a struct and a class of one name.
antic_modules_test(diamond
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/diamond"
    LIBRARIES base left right
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/diamond-modules")

# Generics of a library whose bodies reach the private items of their
# module. The client compiles the copies.
antic_modules_test(generic_private
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/generic_private"
    LIBRARIES hidden
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/generic-private-modules")

# Every kind of item that `export` marks, reached from a module of Anti as
# a public item of the library.
antic_modules_test(exports
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/exports"
    LIBRARIES exports
    PROGRAM client
    STD lang
    WORK "${CMAKE_CURRENT_BINARY_DIR}/exports-modules")

# The constants of a library where the language takes a constant
# expression: the length of an array, a constant, the value of an enum, the
# width of a bitfield, `align(N)`, the defaults of a parameter and of a
# field, and the arms of a `switch`.
antic_modules_test(constants
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/constants"
    LIBRARIES limits
    PROGRAM client
    WORK "${CMAKE_CURRENT_BINARY_DIR}/constants-modules")

# A constant of a library as the argument of a type parameter `N: int`.
# T094 of docs/audit/tests-findings.md.
antic_modules_test(constant_argument
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/constants"
    LIBRARIES limits
    PROGRAM argument
    WORK "${CMAKE_CURRENT_BINARY_DIR}/constant-argument-modules")

# A constant of a library named with its module and followed by a call, a
# field, a field and a call, the hook `hash` and a method of a `str`, in a
# client and in a library that imports it. T210 of
# docs/audit/tests-findings.md.
antic_modules_test(qualified_constants
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/qualified_constants"
    LIBRARIES tone mix
    PROGRAM client
    STD text regex
    WORK "${CMAKE_CURRENT_BINARY_DIR}/qualified-constants")

# The items library once more, written with --strip-docs. A library file
# without its doc text gives the client the same program.
antic_modules_test(items_stripped
    ROOT "${CMAKE_CURRENT_SOURCE_DIR}/modules/items"
    LIBRARIES items
    PROGRAM client
    LIB_OPTIONS --strip-docs
    WORK "${CMAKE_CURRENT_BINARY_DIR}/items-stripped-modules")

# The library files of the refusals below, each tree under its own
# directory of ${LIBS}. The libraries of a tree compile in the order given,
# each after the ones it imports. A library below a directory of
# com/example, `shop/app`, names its test with `_` for each `/`.
#   antic_library_files(<tree> [OPTIONS <option>...] LIBRARIES <module>...)
# The fixture <tree>_antl stands when the last one is written.
function(antic_library_files tree)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "LIBRARIES;OPTIONS")
    file(MAKE_DIRECTORY "${LIBS}/${tree}/com/example")
    set(before "")
    list(LENGTH arg_LIBRARIES count)
    set(at 0)
    foreach(library IN LISTS arg_LIBRARIES)
        math(EXPR at "${at} + 1")
        string(REPLACE "/" "_" id "${library}")
        get_filename_component(below "${library}" DIRECTORY)
        file(MAKE_DIRECTORY "${LIBS}/${tree}/com/example/${below}")
        add_test(NAME antl_${tree}_${id}
            COMMAND antic -c -I "${MODULES}/${tree}" -I "${LIBS}/${tree}"
                    --runtime "${ANTIC_RUNTIME_DIR}" ${arg_OPTIONS}
                    -o "${LIBS}/${tree}/com/example/${library}.antl"
                    "${MODULES}/${tree}/com/example/${library}.anti")
        set(fixture ${tree}_antl_${id})
        if(at EQUAL count)
            set(fixture ${tree}_antl)
        endif()
        set_tests_properties(antl_${tree}_${id} PROPERTIES
            FIXTURES_SETUP ${fixture})
        if(before)
            set_tests_properties(antl_${tree}_${id} PROPERTIES
                FIXTURES_REQUIRED ${before})
        endif()
        set(before ${fixture})
    endforeach()
endfunction()
antic_library_files(levels OPTIONS --package-name com.example
    LIBRARIES levels)
antic_library_files(diamond LIBRARIES base left right)
antic_library_files(items LIBRARIES items)
antic_library_files(exports LIBRARIES exports)
antic_library_files(generic_limits LIBRARIES gen)
antic_library_files(externs LIBRARIES first second)
antic_library_files(lock_orders LIBRARIES locks)
antic_library_files(lock_sides LIBRARIES pairs left right top)
antic_library_files(waits LIBRARIES waits)
antic_library_files(moves LIBRARIES moves)
antic_library_files(symbols LIBRARIES shop shop/app shop/till shop/shelf shop/cart
    shop/desk)

# The refusals at the boundary of a module, one message each. A case names
# the program of tests/errors, the tree of its library files and the
# package of the build. An internal item is asked for from the package
# org.other, and every other case names no package.
foreach(case
        "modules_constant_assigned|items|"
        "modules_constraint_with_an_interface_not_met|items|"
        "modules_direct_import_clash|diamond|"
        "modules_export_class_under_a_class|exports|"
        "modules_export_constant_twice|exports|"
        "modules_export_enum_under_a_struct|exports|"
        "modules_export_struct_twice|exports|"
        "modules_export_struct_under_a_class|exports|"
        "modules_export_struct_under_a_constant|exports|"
        "modules_export_struct_under_a_type|exports|"
        "modules_export_symbol_twice|exports|"
        "modules_export_union_twice|exports|"
        "modules_export_variant_under_a_union|exports|"
        "modules_function_as_a_type|items|"
        "modules_generic_class_built_without_its_argument|items|"
        "modules_generic_function_of_a_class|generic_limits|"
        "modules_generic_function_of_a_generic_class|generic_limits|"
        "modules_generic_variant_case_with_two_arguments|items|"
        "modules_generic_variant_literal_with_two_arguments|items|"
        "modules_generic_without_its_two_arguments|items|"
        "modules_internal_alias|levels|org.other"
        "modules_internal_class|levels|org.other"
        "modules_internal_class_as_a_base|levels|org.other"
        "modules_internal_constant|levels|org.other"
        "modules_internal_constraint|levels|org.other"
        "modules_internal_direct_import|levels|org.other"
        "modules_internal_enum|levels|org.other"
        "modules_internal_extern_function|levels|org.other"
        "modules_internal_function|levels|org.other"
        "modules_internal_generic_function|levels|org.other"
        "modules_internal_generic_struct|levels|org.other"
        "modules_internal_interface|levels|org.other"
        "modules_internal_singleton|levels|org.other"
        "modules_internal_struct|levels|org.other"
        "modules_internal_struct_as_a_type|levels|org.other"
        "modules_internal_union|levels|org.other"
        "modules_internal_variant|levels|org.other"
        "modules_blocking_under_lock|waits|"
        "modules_lock_order|lock_orders|"
        "modules_lock_order_of_a_copy_of_a_generic|lock_sides|"
        "modules_lock_order_of_a_direct_import|lock_orders|"
        "modules_lock_order_of_a_direct_import_of_two_types|lock_orders|"
        "modules_lock_order_of_a_module_alias|lock_orders|"
        "modules_lock_order_of_a_module_not_imported|lock_sides|"
        "modules_lock_order_of_a_synchronized_class|lock_orders|"
        "modules_lock_order_of_two_libraries|lock_sides|"
        "modules_lock_order_through_a_call|lock_orders|"
        "modules_member_private_field|levels|"
        "modules_member_private_field_from_a_class_below|levels|"
        "modules_member_private_field_in_a_literal|levels|"
        "modules_member_private_function|levels|"
        "modules_member_private_function_from_a_class_below|levels|"
        "modules_member_private_static_function|levels|"
        "modules_member_protected_field|levels|"
        "modules_member_protected_field_in_a_literal|levels|"
        "modules_member_protected_field_of_another_class|levels|"
        "modules_member_protected_function|levels|"
        "modules_member_protected_static_function|levels|"
        "modules_module_of_a_dependency|diamond|"
        "modules_nested_type_with_the_symbol_of_a_class|symbols|"
        "modules_private_alias|levels|"
        "modules_private_class|levels|"
        "modules_private_class_as_a_base|levels|"
        "modules_private_constant|levels|"
        "modules_private_constraint|levels|"
        "modules_private_direct_import|levels|"
        "modules_private_enum|levels|"
        "modules_private_extern_function|levels|"
        "modules_private_function|levels|"
        "modules_private_generic_function|levels|"
        "modules_private_generic_struct|levels|"
        "modules_private_interface|levels|"
        "modules_private_struct|levels|"
        "modules_private_struct_as_a_type|levels|"
        "modules_private_union|levels|"
        "modules_private_variant|levels|"
        "modules_singleton_as_a_base|items|"
        "modules_singleton_copied_by_dup|items|"
        "modules_type_called|items|"
        "modules_type_nested_in_a_generic_class|generic_limits|"
        "modules_type_nested_in_a_generic_class_passed_on|generic_limits|"
        "modules_use_after_free_of_a_field_moved_into_a_library_function|moves|"
        "modules_variadic_function_as_a_value|items|")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 tree)
    list(GET parts 2 package)
    set(options "")
    if(package)
        set(options --package-name ${package})
    endif()
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/${name}.err"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/${tree}"
                --runtime "${ANTIC_RUNTIME_DIR}" ${options}
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED ${tree}_antl)
endforeach()

# R127 of "Rules of 2026-10-13": one C function that two declarations of
# one program give two signatures. The first case holds two library
# files, whose message names the second of them, and the second a library
# file and the module that compiles.
add_expect_test(error_modules_extern_function_with_two_signatures STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "second\\.antl declares `extern fn labs` with another signature than a library before it"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/externs"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_extern_function_with_two_signatures.s"
            modules_extern_function_with_two_signatures.anti)
add_expect_test(error_modules_extern_function_with_another_signature_than_a_library STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/modules_extern_function_with_another_signature_than_a_library.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/externs"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_extern_function_with_another_signature_than_a_library.s"
            modules_extern_function_with_another_signature_than_a_library.anti)
# --dump-ir reaches the same check of the program and prints no IR.
add_expect_test(error_modules_extern_function_with_another_signature_than_a_library_dump STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/modules_extern_function_with_another_signature_than_a_library.err"
    COMMAND "$<TARGET_FILE:antic>" --dump-ir -I "${LIBS}/externs"
            --runtime "${ANTIC_RUNTIME_DIR}"
            modules_extern_function_with_another_signature_than_a_library.anti)
set_tests_properties(error_modules_extern_function_with_two_signatures
    error_modules_extern_function_with_another_signature_than_a_library
    error_modules_extern_function_with_another_signature_than_a_library_dump
    PROPERTIES FIXTURES_REQUIRED externs_antl)

# "Answers of 2026-11-12": every function a program uses stands in the
# library file of its module. The users of tests/modules/stale/before
# compile against the first file of `counter`, and the later file of
# tests/modules/stale/after takes its place beside them. Each program
# imports one user, whose read names the function the later file lacks.
set(STALE "${MODULES}/stale")
file(MAKE_DIRECTORY "${LIBS}/stale_before/com/example" "${LIBS}/stale/com/example")
add_test(NAME antl_stale_counter_before
    COMMAND antic -c -I "${STALE}/before" --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${LIBS}/stale_before/com/example/counter.antl"
            "${STALE}/before/com/example/counter.anti")
set_tests_properties(antl_stale_counter_before PROPERTIES
    FIXTURES_SETUP stale_before_antl)
set(stale_users "")
foreach(user item final static table bound moved reach gone pusher filler
        keeper grower copy copy_read tin pick tally jar changer turner half
        halver doubler thrice can)
    add_test(NAME antl_stale_${user}_user
        COMMAND antic -c -I "${STALE}/before" -I "${LIBS}/stale_before"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${LIBS}/stale/com/example/${user}_user.antl"
                "${STALE}/before/com/example/${user}_user.anti")
    set_tests_properties(antl_stale_${user}_user PROPERTIES
        FIXTURES_REQUIRED stale_before_antl
        FIXTURES_SETUP stale_users_antl)
    list(APPEND stale_users antl_stale_${user}_user)
endforeach()
add_test(NAME antl_stale_counter_after
    COMMAND antic -c -I "${STALE}/after" --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${LIBS}/stale/com/example/counter.antl"
            "${STALE}/after/com/example/counter.anti")
set_tests_properties(antl_stale_counter_after PROPERTIES
    FIXTURES_REQUIRED stale_users_antl FIXTURES_SETUP stale_antl)
foreach(case
        "modules_later_file_without_a_function|item_user|com\\.example\\.counter\\.next"
        "modules_later_file_without_a_final_function|final_user|com\\.example\\.counter\\.Counter\\.step"
        "modules_later_file_without_a_static_function|static_user|com\\.example\\.counter\\.Counter\\.start"
        "modules_later_file_without_a_function_of_the_table|table_user|com\\.example\\.counter\\.Counter\\.bump"
        "modules_later_file_without_a_bound_function|bound_user|com\\.example\\.counter\\.Counter\\.bump"
        "modules_later_file_without_a_function_of_a_base|keeper_user|com\\.example\\.counter\\.Shrinker\\.gone"
        "modules_later_file_without_a_function_of_a_copy|tin_user|com\\.example\\.counter\\.Tin\\.fin")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    list(GET parts 2 function)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl needs function `${function}`"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
# The second answer of "Answers of 2026-11-12": a later file whose class
# holds the function at another slot is refused as well. The later file of
# `counter` adds a function before `Mover.bump` and one before `Source.get`.
foreach(case
        "modules_later_file_with_a_function_at_another_slot|moved_user|com\\.example\\.counter\\.Mover\\.bump"
        "modules_later_file_with_a_function_of_an_interface_at_another_slot|reach_user|com\\.example\\.counter\\.Source\\.get")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    list(GET parts 2 function)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl calls `${function}` at slot 17 of its table, and the library holds it at slot 18"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
# The same answers reach a table that a library file writes. A class of the
# user inherits `Mover` or `Grower`, or implements `Source`, of the first
# file of `counter`. The later file moves a function of `Mover` and of
# `Source` to the next slot and adds one at the end of `Grower`.
foreach(case
        "modules_later_file_with_a_function_of_a_base_at_another_slot|pusher_user|Pusher|com\\.example\\.counter\\.Mover\\.bump"
        "modules_later_file_with_a_function_of_an_implemented_interface_at_another_slot|filler_user|Filler|com\\.example\\.counter\\.Source\\.get")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    list(GET parts 2 class)
    list(GET parts 3 function)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl fills the table of `com\\.example\\.${user}\\.${class}` with `${function}` at slot 17, and the library holds it at slot 18"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
add_expect_test(error_modules_later_file_with_a_new_function_of_a_base STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "grower_user\\.antl fills the table of `com\\.example\\.grower_user\\.Bigger` without `com\\.example\\.counter\\.Grower\\.more`, and the library holds it at slot 18"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_later_file_with_a_new_function_of_a_base.s"
            modules_later_file_with_a_new_function_of_a_base.anti)
set_tests_properties(error_modules_later_file_with_a_new_function_of_a_base
    PROPERTIES FIXTURES_REQUIRED stale_antl)
# A user holds the code and the table of each copy of a generic it uses,
# made from the tree of the first file of `counter`. The later file moves
# `Bag.get` to the next slot and lacks `Tin.fin` and the generic `pick`.
# fresh_user holds a copy of `Bag` made from the later tree, which the
# program keeps when it reads that file first.
add_test(NAME antl_stale_fresh_user
    COMMAND antic -c -I "${STALE}/after" -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${LIBS}/stale/com/example/fresh_user.antl"
            "${STALE}/after/com/example/fresh_user.anti")
set_tests_properties(antl_stale_fresh_user PROPERTIES
    FIXTURES_REQUIRED stale_antl FIXTURES_SETUP stale_fresh_antl)
foreach(case
        "modules_later_file_with_a_function_of_a_copy_at_another_slot|copy_user"
        "modules_later_file_with_a_function_of_a_copy_read_at_another_slot|copy_read_user")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl fills the table of `com\\.example\\.counter\\.Bag<int>` with `com\\.example\\.counter\\.Bag\\.get` at slot 17, and the library holds it at slot 18"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED "stale_antl;stale_fresh_antl")
endforeach()
add_expect_test(error_modules_later_file_without_a_generic_function STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "pick_user\\.antl needs generic `com\\.example\\.counter\\.pick`"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_later_file_without_a_generic_function.s"
            modules_later_file_without_a_generic_function.anti)
set_tests_properties(error_modules_later_file_without_a_generic_function
    PROPERTIES FIXTURES_REQUIRED stale_antl)
# The third answer of "Answers of 2026-11-12": a library file carries a
# digest of the tree of each generic it copied, and the signature of each
# function it reaches in another library. The later file of `counter`
# changes the bodies of `tally` and `Jar.get` alone, and gives `Changer.get`
# and `half` an `f64` in place of an `int`. It changes the default of a
# field of `Can` alone, which the digest refuses as it refuses a body.
foreach(case
        "modules_later_file_with_another_tree_of_a_generic_function|tally_user|tally"
        "modules_later_file_with_another_tree_of_a_generic_class|jar_user|Jar"
        "modules_later_file_with_another_default_of_a_generic_class|can_user|Can")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    list(GET parts 2 generic)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl holds a copy of `com\\.example\\.counter\\.${generic}` made from another tree than the library holds"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
add_expect_test(error_modules_later_file_with_another_signature_of_a_function_of_the_table STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "changer_user\\.antl calls `com\\.example\\.counter\\.Changer\\.get` as `fn\\(\\) -> int`, and the library holds it as `fn\\(\\) -> float`"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_later_file_with_another_signature_of_a_function_of_the_table.s"
            modules_later_file_with_another_signature_of_a_function_of_the_table.anti)
add_expect_test(error_modules_later_file_with_another_signature_of_a_function_of_a_base STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "turner_user\\.antl fills the table of `com\\.example\\.turner_user\\.Turner` with `com\\.example\\.counter\\.Changer\\.get` as `fn\\(\\) -> int`, and the library holds it as `fn\\(\\) -> float`"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_later_file_with_another_signature_of_a_function_of_a_base.s"
            modules_later_file_with_another_signature_of_a_function_of_a_base.anti)
foreach(case
        "modules_later_file_with_another_signature_of_a_function|half_user"
        "modules_later_file_with_another_signature_of_a_function_of_a_generic|halver_user")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl needs function `com\\.example\\.counter\\.half` as `fn\\(int\\) -> int`, and the library holds it as `fn\\(int\\) -> float`"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
set_tests_properties(
    error_modules_later_file_with_another_signature_of_a_function_of_the_table
    error_modules_later_file_with_another_signature_of_a_function_of_a_base
    PROPERTIES FIXTURES_REQUIRED stale_antl)
# A generic of the user calls a function of a class without `self`, which
# the read finds among the functions of the classes of `counter` past the
# alias `Twin`, or a generic function of `counter`. The later file gives
# each an `f64` in place of an `int`.
foreach(case
        "modules_later_file_with_another_signature_of_a_function_of_a_class|doubler_user|counter\\.Doubler\\.first|fn\\(\\)"
        "modules_later_file_with_another_signature_of_a_generic_function|thrice_user|counter\\.thrice|fn\\(int\\)")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 user)
    list(GET parts 2 function)
    list(GET parts 3 params)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${user}\\.antl needs function `com\\.example\\.${function}` as `${params} -> int`, and the library holds it as `${params} -> float`"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED stale_antl)
endforeach()
# A class that no signature of the user names stands in no type table, so
# the read of the table finds that the later file lacks it.
add_expect_test(error_modules_later_file_without_a_class_of_the_table STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "gone_user\\.antl needs struct `com\\.example\\.counter\\.Gone`"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/stale"
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_later_file_without_a_class_of_the_table.s"
            modules_later_file_without_a_class_of_the_table.anti)
set_tests_properties(error_modules_later_file_without_a_class_of_the_table
    PROPERTIES FIXTURES_REQUIRED stale_antl)

# A library file whose own import no search root holds. The command names
# the file of the left side of the diamond and no root, so the base is
# missing, and the driver says which module the file needs.
add_expect_test(error_modules_missing_dependency STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "left\\.antl needs module `com\\.example\\.base`"
    COMMAND "$<TARGET_FILE:antic>" -S --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_missing_dependency.s"
            modules_missing_dependency.anti
            "${LIBS}/diamond/com/example/left.antl")
set_tests_properties(error_modules_missing_dependency PROPERTIES
    FIXTURES_REQUIRED diamond_antl)

# Item 12 of "Answers of 2026-11-29": a nested struct of the class <class>
# of com.example.shop and the <kind> <type> of com.example.shop.<class>
# have one symbol. The read of the second library file refuses its type
# and names both.
#   "<program>|<class>|<type>|<kind>"
foreach(case
        "modules_nested_struct_with_the_symbol_of_a_class|till|drawer|class"
        "modules_nested_struct_with_the_symbol_of_a_struct|shelf|slot|struct"
        "modules_nested_struct_with_the_symbol_of_a_union|cart|line|union"
        "modules_nested_struct_with_the_symbol_of_a_variant|desk|lamp|variant")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 class)
    list(GET parts 2 type)
    list(GET parts 3 kind)
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        PATTERN "${class}\\.antl the nested type `${class}\\.${type}` of module `com\\.example\\.shop` and the ${kind} `${type}` of module `com\\.example\\.shop\\.${class}` have the one symbol `com\\.example\\.shop\\.${class}\\.${type}`"
        COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/symbols"
                --runtime "${ANTIC_RUNTIME_DIR}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/${name}.s" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED symbols_antl)
endforeach()

# What the driver refuses of a library for C: a module with `main`, a kind
# of library that is neither `static` nor `shared`, and `--soname` without
# the version it writes into the name. A wrong value of an option ends
# antic with 2, as a wrong command line does.
add_expect_test(error_modules_library_with_main STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "a library for C has no function `main`"
    COMMAND "$<TARGET_FILE:antic>" --lib static
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_library_with_main.a"
            modules_library_with_main.anti)
# R131 of "Rules of 2026-10-13": a library for C of a module that exports
# nothing gives the warning `nothing-exported`, which the release build of
# the library refuses. tests/antic_messages.cmake holds the clause that
# silences it.
add_expect_test(error_modules_library_exports_nothing STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/modules_library_exports_nothing.err"
    COMMAND "$<TARGET_FILE:antic>" --lib static
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_library_exports_nothing.a"
            modules_library_exports_nothing.anti)
# A function of a class that the module exports is enough, and the
# library builds without the warning: antic prints the line of the link
# alone.
add_expect_test(modules_library_exports_a_member STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "^(cc main\\.c )?[^ ]*modules_library_exports_a_member\\.a [^ ]*anti_rt_license_stub\\.(o|obj) [^ ]*anti_rt_tables_stub\\.(o|obj) [^ ]*anti_rt\\.(a|lib)[^a-z]*$"
    COMMAND "$<TARGET_FILE:antic>" --lib static
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_library_exports_a_member.a"
            modules_library_exports_a_member.anti)

# A plugin needs a `provides` line, and a module without a class has
# none to give.
add_expect_test(error_modules_plugin_without_a_class STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "modules_plugin_without_a_class\\.anti: error: a plugin has at least one `provides` line"
    COMMAND "$<TARGET_FILE:antic>" --lib shared --no-runtime
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_plugin_without_a_class${plugin_suffix}"
            modules_plugin_without_a_class.anti)

add_expect_test(error_modules_library_kind STATUS 2
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "--lib takes static or shared[^a-z]+not bundled"
    COMMAND "$<TARGET_FILE:antic>" --lib bundled
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_library_kind.a"
            modules_library_options.anti)
add_expect_test(error_modules_soname_without_a_version STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "--soname needs --package-version"
    COMMAND "$<TARGET_FILE:antic>" --lib shared --soname
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_soname${plugin_suffix}"
            modules_library_options.anti)

# An import that forms a cycle. The library file of `one` imports `two`,
# which stood without an import when `one` was compiled, and `two` now
# imports `one`. The message stands at the import. T088 of
# docs/audit/tests-findings.md.
file(MAKE_DIRECTORY "${LIBS}/cycle/first/com/example"
     "${LIBS}/cycle/second/com/example")
add_test(NAME antl_cycle_two
    COMMAND antic -c -I "${MODULES}/cycle/first"
            -o "${LIBS}/cycle/first/com/example/two.antl"
            "${MODULES}/cycle/first/com/example/two.anti")
set_tests_properties(antl_cycle_two PROPERTIES FIXTURES_SETUP cycle_two)
add_test(NAME antl_cycle_one
    COMMAND antic -c -I "${MODULES}/cycle" -I "${LIBS}/cycle/first"
            -o "${LIBS}/cycle/second/com/example/one.antl"
            "${MODULES}/cycle/com/example/one.anti")
set_tests_properties(antl_cycle_one PROPERTIES
    FIXTURES_REQUIRED cycle_two FIXTURES_SETUP cycle_one)
add_expect_test(error_modules_import_cycle STATUS 1
    DIRECTORY "${MODULES}/cycle"
    EXPECTED "${MODULES}/cycle/two.err"
    COMMAND "$<TARGET_FILE:antic>" -c -I "${MODULES}/cycle"
            -I "${LIBS}/cycle/second"
            -o "${CMAKE_CURRENT_BINARY_DIR}/cycle_two.antl"
            com/example/two.anti)
set_tests_properties(error_modules_import_cycle PROPERTIES
    FIXTURES_REQUIRED cycle_one)
# The same cycle from a source whose imports before the one that closes it
# name modules that no root holds, one of another length and one of the
# length of `com.example.one`, so the message passes them and stands at
# the import of the cycle, cycle of src/antic/driver_search.c.
add_expect_test(error_modules_import_cycle_after_other_imports STATUS 1
    DIRECTORY "${MODULES}/cycle/after"
    EXPECTED "${MODULES}/cycle/after/two.err"
    COMMAND "$<TARGET_FILE:antic>" -c -I "${MODULES}/cycle/after"
            -I "${LIBS}/cycle/second"
            -o "${CMAKE_CURRENT_BINARY_DIR}/cycle_after_two.antl"
            com/example/two.anti)
set_tests_properties(error_modules_import_cycle_after_other_imports
    PROPERTIES FIXTURES_REQUIRED cycle_one)

# The internal level: a module of the same package sees an internal item
# of a library, and a module of another package does not.
add_test(NAME internal_package
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/modules/internal"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/internal"
        -P "${ANTIC_RUNNERS}/run_internal.cmake")

# Dev mode: one object per module, linked into the same program.
add_test(NAME dev_modules
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DMODULES=${MODULES}"
        "-DLIBS=${LIBS}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/dev"
        "-DOBJECT=${anti_object}"
        -P "${ANTIC_RUNNERS}/run_dev.cmake")
set_tests_properties(dev_modules PROPERTIES FIXTURES_REQUIRED twice_antl)

add_executable(poke_byte modules/poke_byte.c)
target_link_libraries(poke_byte PRIVATE antic_core)
add_test(NAME dev_library_verify
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DPOKE=$<TARGET_FILE:poke_byte>"
        "-DLIBS=${LIBS}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/dev-verify"
        -P "${ANTIC_RUNNERS}/run_antl_verify.cmake")
set_tests_properties(dev_library_verify PROPERTIES FIXTURES_REQUIRED scale_antl)

# The singleton check follows a worker into another module, in release
# mode and in the dev compilation of the module that links.
add_test(NAME antl_board
    COMMAND antic -c -I "${MODULES}" -o "${LIBS}/com/example/board.antl"
            "${MODULES}/com/example/board.anti")
set_tests_properties(antl_board PROPERTIES FIXTURES_SETUP board_antl)
foreach(mode release dev)
    set(flag "")
    if(mode STREQUAL "dev")
        set(flag --dev)
    endif()
    add_expect_test(error_worker_reach_${mode} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/worker_reach.err"
        COMMAND "$<TARGET_FILE:antic>" ${flag} -S -I "${LIBS}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/worker_reach.s" worker_reach.anti)
    set_tests_properties(error_worker_reach_${mode} PROPERTIES
        FIXTURES_REQUIRED board_antl)
endforeach()

# The forms of the parameters of a library reach its importer.
# A closure never reaches a `keep` parameter of the library. A function
# that is not `concurrent` never reaches a `concurrent` one.
file(MAKE_DIRECTORY "${LIBS}/closures/com/example")
add_test(NAME antl_walk
    COMMAND antic -c -I "${MODULES}/closures"
            -o "${LIBS}/closures/com/example/walk.antl"
            "${MODULES}/closures/com/example/walk.anti")
set_tests_properties(antl_walk PROPERTIES FIXTURES_SETUP walk_antl)
add_expect_test(error_closures_modules STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/closures_modules.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/closures"
            -o "${CMAKE_CURRENT_BINARY_DIR}/closures_modules.s" closures_modules.anti)
set_tests_properties(error_closures_modules PROPERTIES
    FIXTURES_REQUIRED walk_antl)

# The `final` marks of a library reach its importer: a replacement of a
# `final fn` and a class below a `final class` are refused there.
file(MAKE_DIRECTORY "${LIBS}/sealed/com/example")
add_test(NAME antl_sealed
    COMMAND antic -c -I "${MODULES}/sealed"
            -o "${LIBS}/sealed/com/example/sealed.antl"
            "${MODULES}/sealed/com/example/sealed.anti")
set_tests_properties(antl_sealed PROPERTIES FIXTURES_SETUP sealed_antl)
add_expect_test(error_final_modules STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/final_modules.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/sealed"
            -o "${CMAKE_CURRENT_BINARY_DIR}/final_modules.s" final_modules.anti)
set_tests_properties(error_final_modules PROPERTIES
    FIXTURES_REQUIRED sealed_antl)

# The `own` and `lent` parameters of a library reach the importer through
# the library file.
file(MAKE_DIRECTORY "${LIBS}/owned/com/example")
add_test(NAME antl_parts
    COMMAND antic -c -I "${MODULES}/owned"
            -o "${LIBS}/owned/com/example/parts.antl"
            "${MODULES}/owned/com/example/parts.anti")
set_tests_properties(antl_parts PROPERTIES FIXTURES_SETUP parts_antl)
add_expect_test(error_own_modules STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/own_modules.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/owned"
            -o "${CMAKE_CURRENT_BINARY_DIR}/own_modules.s" own_modules.anti)
set_tests_properties(error_own_modules PROPERTIES
    FIXTURES_REQUIRED parts_antl)
# A function of the library whose `own` parameter needs a teardown is no
# function value, by "Answers of 2026-11-13" in docs/decisions.md.
add_expect_test(error_modules_own_parameter_function_value STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/modules_own_parameter_function_value.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/owned"
            -o "${CMAKE_CURRENT_BINARY_DIR}/modules_own_parameter_function_value.s"
            modules_own_parameter_function_value.anti)
set_tests_properties(error_modules_own_parameter_function_value PROPERTIES
    FIXTURES_REQUIRED parts_antl)

# The kinds of the fields of a concurrent class and the fields of a
# synchronized class reach the importer through the library file.
file(MAKE_DIRECTORY "${LIBS}/sync/com/example")
add_test(NAME antl_queue
    COMMAND antic -c -I "${MODULES}/sync"
            -o "${LIBS}/sync/com/example/queue.antl"
            "${MODULES}/sync/com/example/queue.anti")
set_tests_properties(antl_queue PROPERTIES FIXTURES_SETUP queue_antl)
add_expect_test(error_concurrent_modules STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/concurrent_modules.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/sync"
            -o "${CMAKE_CURRENT_BINARY_DIR}/concurrent_modules.s" concurrent_modules.anti)
set_tests_properties(error_concurrent_modules PROPERTIES
    FIXTURES_REQUIRED queue_antl)

# The private fields and functions of a library's classes stay closed to
# the operators and functions of the importer.
file(MAKE_DIRECTORY "${LIBS}/access/com/example")
add_test(NAME antl_ledger
    COMMAND antic -c -I "${MODULES}/access"
            -o "${LIBS}/access/com/example/ledger.antl"
            "${MODULES}/access/com/example/ledger.anti")
set_tests_properties(antl_ledger PROPERTIES FIXTURES_SETUP ledger_antl)
add_expect_test(error_operator_access_modules STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/operator_access_modules.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}/access"
            -o "${CMAKE_CURRENT_BINARY_DIR}/operator_access_modules.s" operator_access_modules.anti)
set_tests_properties(error_operator_access_modules PROPERTIES
    FIXTURES_REQUIRED ledger_antl)

# A qualified base that the module does not declare as a public class
add_expect_test(error_inherits_module STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/inherits_module.err"
    COMMAND "$<TARGET_FILE:antic>" -S -I "${LIBS}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/inherits_module.s" inherits_module.anti)
set_tests_properties(error_inherits_module PROPERTIES
    FIXTURES_REQUIRED board_antl)

add_expect_test(error_missing_library STATUS 1
    PATTERN "twice\\.antl needs module `com\\.example\\.scale`"
    COMMAND "$<TARGET_FILE:antic>" --dump-ir "${MODULES}/main.anti"
            "${LIBS}/com/example/twice.antl")
set_tests_properties(error_missing_library PROPERTIES
    FIXTURES_REQUIRED twice_antl)
# The library file that lacks its import stands after two that loaded,
# each with an import of its own, so the report passes over them and
# names the import that no file provides, report_blocked of
# src/antic/driver_search.c.
add_expect_test(error_missing_library_after_loaded_libraries STATUS 1
    PATTERN "twice\\.antl needs module `com\\.example\\.scale`"
    COMMAND "$<TARGET_FILE:antic>" --runtime "${ANTIC_RUNTIME_DIR}"
            --dump-ir "${MODULES}/main.anti"
            "${LIBS}/diamond/com/example/right.antl"
            "${LIBS}/diamond/com/example/base.antl"
            "${LIBS}/com/example/twice.antl")
set_tests_properties(error_missing_library_after_loaded_libraries PROPERTIES
    FIXTURES_REQUIRED "twice_antl;diamond_antl")

add_expect_test(error_library_cycle STATUS 1
    PATTERN "twice\\.antl depends on `com\\.example\\.scale`, so the import forms a cycle"
    COMMAND "$<TARGET_FILE:antic>" -c -I "${MODULES}" -o "${LIBS}/cycle.antl"
            "${MODULES}/com/example/scale.anti"
            "${LIBS}/com/example/twice.antl")
set_tests_properties(error_library_cycle PROPERTIES
    FIXTURES_REQUIRED twice_antl)

add_test(NAME antl_one
    COMMAND antic -c -I "${MODULES}" -o "${LIBS}/com/example/one.antl"
            "${MODULES}/com/example/one.anti")
set_tests_properties(antl_one PROPERTIES FIXTURES_SETUP one_antl)

# The first library loads, and the second one is stuck on the cycle.
add_expect_test(error_library_cycle_later STATUS 1
    PATTERN "twice\\.antl depends on `com\\.example\\.scale`, so the import forms a cycle"
    COMMAND "$<TARGET_FILE:antic>" -c -I "${MODULES}" -o "${LIBS}/cycle.antl"
            "${MODULES}/com/example/scale.anti"
            "${LIBS}/com/example/one.antl" "${LIBS}/com/example/twice.antl")
set_tests_properties(error_library_cycle_later PROPERTIES
    FIXTURES_REQUIRED "one_antl;twice_antl")

add_expect_test(error_duplicate_library STATUS 1
    PATTERN "scale\\.antl and .*scale\\.antl both hold module `com\\.example\\.scale`"
    COMMAND "$<TARGET_FILE:antic>" --dump-ir "${MODULES}/main.anti"
            "${LIBS}/com/example/scale.antl" "${LIBS}/com/example/scale.antl")
set_tests_properties(error_duplicate_library PROPERTIES
    FIXTURES_REQUIRED scale_antl)
# The second file of the module stands third, so the check of the pairs
# stops at the first file before it reaches the second,
# driver_load_libraries of src/antic/driver_search.c.
add_expect_test(error_duplicate_library_after_another STATUS 1
    PATTERN "scale\\.antl and .*scale\\.antl both hold module `com\\.example\\.scale`"
    COMMAND "$<TARGET_FILE:antic>" --dump-ir "${MODULES}/main.anti"
            "${LIBS}/com/example/scale.antl" "${LIBS}/com/example/twice.antl"
            "${LIBS}/com/example/scale.antl")
set_tests_properties(error_duplicate_library_after_another PROPERTIES
    FIXTURES_REQUIRED "scale_antl;twice_antl")

# The messages of antic: its refusals, its warnings, its usage and its
# options.

# The version stands in tools/version alone, and both programs print
# that one. Step 10 of the release reads them from a fresh install.
# Each prints its line and nothing else, which the files below hold.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_version"
     "antic ${PROJECT_VERSION}\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/expect/anti_version"
     "anti ${PROJECT_VERSION}\n")
add_expect_test(antic_version STATUS 0
    EXPECTED "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_version"
    COMMAND "$<TARGET_FILE:antic>" --version)

# The usage. `--help`, and `-h` of anti, print it on the standard output
# and end with 0, and the tool without an argument prints the same bytes
# on the standard error and ends with 2.
add_test(NAME antic_help
    COMMAND "${CMAKE_COMMAND}" "-DCOMMAND=$<TARGET_FILE:antic>,--help"
            -DNAME=antic -P "${ANTIC_RUNNERS}/run_usage.cmake")

set(usage_source "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
add_usage_test(antic option_unknown FIRST "antic: unknown option --bogus"
    ARGS --bogus "${usage_source}")
add_usage_test(antic second_input FIRST "antic: one input file only"
    ARGS "${usage_source}" "${usage_source}")
add_usage_test(antic options_without_an_input ARGS -S --dev)
# Decision 2 of "Decisions of 2026-10-11" in docs/decisions.md: the option
# --llvm-mc is gone, so antic refuses it as an option it does not know.
add_usage_test(antic llvm_mc_gone FIRST "antic: unknown option --llvm-mc"
    ARGS --llvm-mc llvm-mc "${usage_source}")
# R141 of "Rules of 2026-10-13" in docs/decisions.md: the usage of antic
# lists the options of the modes, the checks and the hooks.
add_test(NAME antic_usage_lists_options
    COMMAND "${CMAKE_COMMAND}" "-DCOMMAND=$<TARGET_FILE:antic>,--help"
            "-DLISTS=--help|--no-reflect|--asserts|--no-asserts|--checks|--no-checks|--no-hooks|--trace|--no-trace"
            -DNAME=antic -P "${ANTIC_RUNNERS}/run_usage.cmake")
# R142 of "Rules of 2026-10-13" in docs/decisions.md: `--help` of antic
# among other arguments prints the usage and ends with 0, and antic
# compiles nothing.
add_test(NAME antic_help_among_arguments
    COMMAND "${CMAKE_COMMAND}"
            "-DCOMMAND=$<TARGET_FILE:antic>,-S,--dev,--help,${usage_source}"
            -DNAME=antic -P "${ANTIC_RUNNERS}/run_usage.cmake")

# A wrong value of an option of antic, and an option that takes a value as
# the last word. antic writes one line and ends with 2.
function(add_antic_refusal name line)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_option_${name}"
         "${line}\n")
    add_expect_test(antic_option_${name} STATUS 2
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/programs"
        EXPECTED "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_option_${name}"
        COMMAND "$<TARGET_FILE:antic>" ${ARGN})
endfunction()
add_antic_refusal(linker_value "antic: --linker takes lld or platform"
    --linker gold return42.anti)
add_antic_refusal(inject_value
    "antic: --inject takes an interface and its provider, as --inject Interface=Provider, found Logger"
    --inject Logger return42.anti)
add_antic_refusal(target_value "antic: unknown target plan9"
    --runtime "${ANTIC_RUNTIME_DIR}" --target plan9 return42.anti)
add_antic_refusal(input_suffix "antic: return42.expected: expected a .anti file"
    --runtime "${ANTIC_RUNTIME_DIR}" return42.expected)
add_antic_refusal(input_suffix_dev
    "antic: return42.expected: expected a .anti file"
    --runtime "${ANTIC_RUNTIME_DIR}" --dev return42.expected)
add_antic_refusal(input_shorter_than_a_suffix_dev "antic: x: expected a .anti file"
    --runtime "${ANTIC_RUNTIME_DIR}" --dev x)
add_antic_refusal(lto_memory_checks_macos
    "antic: --lto links no macOS program of --memory-checks"
    --runtime "${ANTIC_RUNTIME_DIR}" --target macos-arm64 --lto full
    --memory-checks -o "${CMAKE_CURRENT_BINARY_DIR}/lto_memory_checks"
    return42.anti)
foreach(option --lib --linker --lto --framework --linux-lib --inject
        --dependency --attribution -I --llvm-ar --profile-use
        --package-name --package-version --license --license-text -o
        --target --cpu --opt --llc --runtime)
    string(REGEX REPLACE "^-+" "" word "${option}")
    string(REPLACE "-" "_" word "${word}")
    if(option STREQUAL "-o")
        set(word "output")
    elseif(option STREQUAL "-I")
        set(word "root")
    endif()
    add_antic_refusal(${word}_without_a_value
        "antic: ${option} needs a value" return42.anti ${option})
endforeach()

# Options of antic that the driver reads together, one test per case of
# tests/runners/run_antic_options.cmake, whose header names what each shows.
set(antic_option_cases checks_by_mode checks_last_decides asserts_by_mode
    asserts_text_dropped trace_before_the_source
    trace_before_the_source_and_a_library
    trace_before_the_source_and_an_object
    trace_before_the_source_and_an_output trace_before_the_source_dev
    warn_undocumented
    strict_library strict_front_end strict_dev bundle_static bundle_shared
    output_assembly output_library output_program keep_llvm
    output_static output_shared output_dev_library output_plugin
    output_native_library output_native_plugin linker_lld framework_static
    bundle_package_name)
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/linux-x86_64")
    list(APPEND antic_option_cases soname_linux bundle_static_linux)
endif()
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/windows-x86_64")
    list(APPEND antic_option_cases windows_library_reproducible)
endif()
foreach(case IN LISTS antic_option_cases)
    add_test(NAME antic_option_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            -DCASE=${case}
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DEXE=${CMAKE_EXECUTABLE_SUFFIX}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/antic-options/${case}"
            -P "${ANTIC_RUNNERS}/run_antic_options.cmake")
endforeach()
# --cpu beside --target, for each target: its three levels, its default
# and the three levels of the other architecture, which it refuses.
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME antic_option_target_cpu_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            -DCASE=target_cpu
            -DTARGET=${target}
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/antic-options/target_cpu_${target}"
            -P "${ANTIC_RUNNERS}/run_antic_options.cmake")
endforeach()

# The host target name has two spellings: ANTIC_HOST_TARGET here and the
# detection in src/antic/target.c. This test fails when they disagree.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_host_target"
     "${ANTIC_HOST_TARGET}\n")
add_expect_test(antic_host_target STATUS 0
    EXPECTED "${CMAKE_CURRENT_BINARY_DIR}/expect/antic_host_target"
    COMMAND "$<TARGET_FILE:antic>" --print-host-target)

# antic runs its passes on a stack of its own size, whatever stack the
# main thread has. The limit of the main thread is a POSIX one too.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME antic_stack
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DOPT=${ANTIC_OPT}"
            "-DLLC=${ANTIC_LLC}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/antic-stack"
            -P "${ANTIC_RUNNERS}/run_antic_stack.cmake")
endif()

# Diagnostics. A refusal of a program exits with 1, and its messages
# equal the .err file beside it.
add_expect_test(error_missing_semicolon STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/missing_semicolon.err"
    COMMAND "$<TARGET_FILE:antic>" -S
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/missing_semicolon.s"
            missing_semicolon.anti)

# A call the checker writes against a library of the language that lacks
# what the call names, as an older library file would. A test without a
# tree reads the library of regex_damaged, and every other one the library
# of its own tree under tests/modules.
#   <program>|<tree>|<module>
foreach(case
        "lang_error_maker|lang_code_alone|lang"
        "lang_error_text_maker|lang_code_alone|lang"
        "lang_error_origin|lang_no_origin|lang"
        "lang_trace_capture|lang_no_capture|lang"
        "regex_find_all_damaged||"
        "regex_group_older||"
        "regex_older||"
        "regex_patch_bytes_older||"
        "regex_patch_older||"
        "regex_split_damaged||"
        "text_builder_older|text_older|text"
        "text_equal_older|text_older|text"
        "text_equal_three|text_equal_three|text"
        "text_equal_int_first|text_equal_int_first|text"
        "text_equal_int_second|text_equal_int_second|text"
        "text_to_bytes_older|text_older|text")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 tree)
    list(GET parts 2 module)
    set(root "${CMAKE_CURRENT_BINARY_DIR}/damaged")
    set(fixture regex_damaged)
    if(tree)
        set(root "${CMAKE_CURRENT_BINARY_DIR}/older/${tree}")
        set(fixture ${tree}_antl)
        if(NOT TEST antl_${tree})
            file(MAKE_DIRECTORY "${root}/anti")
            add_test(NAME antl_${tree}
                COMMAND antic -c --anti-internal
                        -I "${CMAKE_CURRENT_SOURCE_DIR}/modules/${tree}"
                        -o "${root}/anti/${module}.antl"
                        "${CMAKE_CURRENT_SOURCE_DIR}/modules/${tree}/anti/${module}.anti")
            set_tests_properties(antl_${tree} PROPERTIES
                FIXTURES_SETUP ${fixture})
        endif()
    endif()
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/${name}.err"
        COMMAND "$<TARGET_FILE:antic>" --front-end
                --runtime "${ANTIC_RUNTIME_DIR}" -I "${root}" ${name}.anti)
    set_tests_properties(error_${name} PROPERTIES
        FIXTURES_REQUIRED ${fixture})
endforeach()
# A group of `patch` is compared as the u64 its literal holds.
add_expect_test(error_patch_group_wide STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/patch_group_wide.err"
    COMMAND "$<TARGET_FILE:antic>" --front-end --runtime "${ANTIC_RUNTIME_DIR}"
            patch_group_wide.anti)

# A `may fail` function without a `fail` and without a `try` is a warning,
# not an error, because an interface function may fail in one
# implementation and not in another. A dev build prints it and carries on.
add_expect_test(warning_never_fails STATUS 0
    PATTERN "never_fails.anti:3:21: warning: `close_it` may fail and never does \\[never-fails\\]"
    COMMAND "$<TARGET_FILE:antic>" --runtime "${ANTIC_RUNTIME_DIR}" --dev -S
            -o "${CMAKE_CURRENT_BINARY_DIR}/never_fails.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/never_fails.anti")

# A release build accepts no warning, and --warnings-as-errors gives a dev
# build the same behaviour. The warning is then an error with its name.
foreach(mode "release|-S" "strict|--dev,--warnings-as-errors,-S")
    string(REPLACE "|" ";" parts "${mode}")
    list(GET parts 0 name)
    list(GET parts 1 flags)
    string(REPLACE "," ";" flags "${flags}")
    add_expect_test(error_never_fails_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/never_fails.err"
        COMMAND "$<TARGET_FILE:antic>" --runtime "${ANTIC_RUNTIME_DIR}" ${flags}
                -o "${CMAKE_CURRENT_BINARY_DIR}/never_fails_${name}.s"
                never_fails.anti)
endforeach()

# `allow` at every level silences its warning, so a release build and a
# build of the `tests` block both accept the program without a word.
foreach(mode "release|-S" "tests|--tests,--dev,-S")
    string(REPLACE "|" ";" parts "${mode}")
    list(GET parts 0 name)
    list(GET parts 1 flags)
    string(REPLACE "," ";" flags "${flags}")
    add_test(NAME silent_allow_levels_${name}
        COMMAND antic --runtime "${ANTIC_RUNTIME_DIR}" ${flags}
                -o "${CMAKE_CURRENT_BINARY_DIR}/allow_levels_${name}.s"
                "${CMAKE_CURRENT_SOURCE_DIR}/errors/allow_levels.anti")
    set_tests_properties(silent_allow_levels_${name} PROPERTIES
        FAIL_REGULAR_EXPRESSION "warning|error")
endforeach()

# The warnings antic prints for a program of tests/errors/ it accepts,
# through run_warnings.cmake. command holds the arguments of antic,
# separated by commas. needles holds the messages it must print, and the
# optional fourth argument those it must not, each separated by
# semicolons. Without the fourth, ABSENT is empty.
#   antic_warnings_test(<name> <command> <needles> [<absent>])
function(antic_warnings_test name command needles)
    set(absent "")
    if(ARGC GREATER 3)
        set(absent "${ARGV3}")
    endif()
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DDIRECTORY=${CMAKE_CURRENT_SOURCE_DIR}/errors"
            "-DCOMMAND=${command}"
            "-DNEEDLES=${needles}"
            "-DABSENT=${absent}"
            -P "${ANTIC_RUNNERS}/run_warnings.cmake")
endfunction()

# A clause that silences nothing is a warning, which a dev build prints and
# carries on. The listing `allow_unused` holds the release build, which
# refuses each. A clause of a doc warning waits for --doc-warnings.
antic_warnings_test(warning_unused_clauses
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/allow_unused.s,allow_unused.anti"
    "allow_unused.anti:8:1: warning: `allow(assert-call)` silences nothing [unused-allow];allow_unused.anti:16:19: warning: `unchecked(unguarded-field)` overrules nothing [unused-unchecked];allow_unused.anti:34:2: warning: `allow(shadowed-catch)` silences nothing [unused-allow]"
    "allow(undocumented)")
antic_warnings_test(warning_unused_doc_clause
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,--doc-warnings,--warn-undocumented,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/allow_unused_doc.s,allow_unused.anti"
    "allow_unused.anti:10:1: warning: `allow(undocumented)` silences nothing [unused-allow]")
# A clause may name `unused-allow` or `unused-unchecked`, and the second
# round lets it silence the warning of a clause inside it. One that
# silences nothing is a warning of its own.
antic_warnings_test(warning_unused_clauses_second_round
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/allow_unused_rounds.s,allow_unused_rounds.anti"
    "allow_unused_rounds.anti:21:2: warning: `allow(unused-allow)` silences nothing [unused-allow]"
    "allow_unused_rounds.anti:7:;allow_unused_rounds.anti:9:;allow_unused_rounds.anti:14:;allow_unused_rounds.anti:16:")
# A clause of `unused-allow` around a clause of a doc warning waits for the
# build that runs the doc warnings, as the clause inside it does, so a
# release build refuses neither. T383 of docs/audit/tests-findings.md.
antic_warnings_test(warning_unused_clause_waits_for_its_inner_clause
    "--runtime,${ANTIC_RUNTIME_DIR},-S,-o,${CMAKE_CURRENT_BINARY_DIR}/allow_unused_waits.s,allow_unused_waits.anti"
    ""
    "[unused-allow]")
# It waits for a clause inside it alone, so one that covers none is a
# warning beside clauses of a doc warning before it and after it.
antic_warnings_test(warning_unused_clause_waits_for_a_clause_inside_alone
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/allow_unused_waits_apart.s,allow_unused_waits_apart.anti"
    "allow_unused_waits_apart.anti:8:2: warning: `allow(unused-allow)` silences nothing [unused-allow]"
    "allow_unused_waits_apart.anti:5:;allow_unused_waits_apart.anti:15:;allow_unused_waits_apart.anti:17:")

# The warning `blocking-under-lock` in a dev build, which goes on. It
# names the innermost lock, and an `allow` before a statement and in the
# header of a function silences it.
antic_warnings_test(warning_blocking_under_lock
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/blocking_under_lock.s,blocking_under_lock.anti"
    "blocking_under_lock.anti:26:3: warning: `send` may wait while the `sync` of line 25 holds its lock [blocking-under-lock];blocking_under_lock.anti:33:3: warning: `send` may wait while the `sync` of line 32 holds its locks [blocking-under-lock];blocking_under_lock.anti:41:4: warning: `send` may wait while the `sync` of line 40 holds its lock [blocking-under-lock]"
    "blocking_under_lock.anti:50:;blocking_under_lock.anti:58:")

# The warning `unused-result` in a dev build, which goes on. It names the
# function whose call has no effects, and an `allow` before a statement
# and in the header of a function silences it.
antic_warnings_test(warning_unused_result
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/unused_result.s,unused_result.anti"
    "unused_result.anti:12:2: warning: `hash` has no effects and its result is dropped, so the call does nothing [unused-result];unused_result.anti:13:2: warning: `mul_high` has no effects and its result is dropped, so the call does nothing [unused-result];unused_result.anti:14:2: warning: `anti_rt_hash_bytes` has no effects and its result is dropped, so the call does nothing [unused-result];unused_result.anti:43:2: warning: `anti_rt_f16_to_f32` has no effects and its result is dropped, so the call does nothing [unused-result]"
    "unused_result.anti:20:;unused_result.anti:26:;unused_result.anti:44:")

# Doc warnings come only with --doc-warnings, which anti check passes.
add_expect_test(warning_note STATUS 0
    PATTERN "note.anti:2:8: warning: the pub item `warm` has a `//#` note and no `///` comment"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings -S
            --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/note.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/note.anti")
add_test(NAME silent_note
    COMMAND antic -S --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/note_silent.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/note.anti")
set_tests_properties(silent_note PROPERTIES FAIL_REGULAR_EXPRESSION "warning")

add_expect_test(warning_dropped STATUS 0
    PATTERN "dropped.anti:3:2: warning: the `/\\*\\*` comment is dropped, because no item or field follows it"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings -S
            --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/dropped.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/dropped.anti")
# A `//#!` note that stands in a function is dropped like a doc comment.
add_expect_test(warning_dropped_module_note STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/dropped_module_note.err"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            dropped_module_note.anti)
# A `///` comment of its marker alone is dropped with the same message, and
# the marker it names is its three bytes, marker_length of parser.c.
add_expect_test(warning_dropped_empty_doc STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/dropped_empty_doc.err"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            dropped_empty_doc.anti)
# The note of a variant case and the comments of the fields of a case are
# checked as every other comment is.
add_expect_test(warning_variant_case_comments STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/variant_case_comments.err"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            variant_case_comments.anti)
add_test(NAME silent_dropped
    COMMAND antic -S --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/dropped_silent.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/dropped.anti")
set_tests_properties(silent_dropped PROPERTIES FAIL_REGULAR_EXPRESSION "warning")

# A doc comment names each type the compiler declares in `anti.lang`
# without a warning.
add_test(NAME silent_doc_declared
    COMMAND antic --doc-warnings -S
            --opt "${ANTIC_OPT}" --llc "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/doc_declared.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/doc_declared.anti")
set_tests_properties(silent_doc_declared PROPERTIES
    FAIL_REGULAR_EXPRESSION "warning")

# A doc comment names an alias, a module path, a case and a field of a case
# without a warning, and a star or a `<` that opens no markup gets none.
add_expect_test(silent_doc_names STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            --runtime "${ANTIC_RUNTIME_DIR}" doc_names.anti)
# The whole path of the one module a file imports. No other import stands
# before it whose first part answers for the name.
add_expect_test(silent_doc_whole_path STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            --runtime "${ANTIC_RUNTIME_DIR}" doc_whole_path.anti)
add_expect_test(silent_doc_plain_marks STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            doc_plain_marks.anti)
# Emphasis before each character that may follow it, and the two forms of
# an HTML tag that hold a `/`.
add_expect_test(warning_doc_emphasis_closers STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/doc_emphasis_closers.err"
    COMMAND "$<TARGET_FILE:antic>" --doc-warnings --front-end
            doc_emphasis_closers.anti)

# A doc comment inside `{ }` of `f"..."` is dropped with a warning, as one
# inside any other expression is.
antic_warnings_test(warning_format_doc
    "--doc-warnings,--runtime,${ANTIC_RUNTIME_DIR},-S,-o,${CMAKE_CURRENT_BINARY_DIR}/format_doc.s,format_doc.anti"
    "format_doc.anti:10:15: warning: the `///` comment is dropped, because no item or field follows it [doc-dropped];format_doc.anti:12:13: warning: the `/**` comment is dropped, because no item or field follows it [doc-dropped]")

# A doc comment names the functions of a class of a library without a
# warning, as it names those of a struct.
add_test(NAME silent_doc_library_class
    COMMAND antic --doc-warnings --runtime "${ANTIC_RUNTIME_DIR}" -S
            -o "${CMAKE_CURRENT_BINARY_DIR}/doc_library_class.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/doc_library_class.anti")
set_tests_properties(silent_doc_library_class PROPERTIES
    FAIL_REGULAR_EXPRESSION "warning")

# `catch e` shadowing a name of an outer scope is a warning. The three
# forms that bind a name each report it, and a handler whose name is free
# reports nothing.
antic_warnings_test(warning_catch_shadow
    "--runtime,${ANTIC_RUNTIME_DIR},--dev,-S,-o,${CMAKE_CURRENT_BINARY_DIR}/catch_shadow.s,catch_shadow.anti"
    "catch_shadow.anti:22:25: warning: `e` shadows the outer `e` [shadowed-catch];catch_shadow.anti:26:21: warning: `e` shadows the outer `e` [shadowed-catch];catch_shadow.anti:31:10: warning: `e` shadows the outer `e` [shadowed-catch]")
add_test(NAME silent_catch_no_shadow
    COMMAND antic --runtime "${ANTIC_RUNTIME_DIR}" -S
            -o "${CMAKE_CURRENT_BINARY_DIR}/catch_exits.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/catch_exits.anti")
set_tests_properties(silent_catch_no_shadow PROPERTIES
    FAIL_REGULAR_EXPRESSION "shadows")

# Markup outside the doc subset, a backtick name that resolves nowhere
# and, with --warn-undocumented, a `pub` item without a `///` comment.
# Every one of them comes with --doc-warnings and with nothing else.
set(MARKUP "the doc comment")
antic_warnings_test(warning_doc_markup
    "--doc-warnings,--runtime,${ANTIC_RUNTIME_DIR},-S,-o,${CMAKE_CURRENT_BINARY_DIR}/doc_markup.s,doc_markup.anti"
    "doc_markup.anti:1:1: warning: ${MARKUP} of the module holds HTML, which the doc markup has not;doc_markup.anti:6:1: warning: ${MARKUP} of `heads` holds a heading, which the doc markup has not;${MARKUP} of `tables` holds a table, which the doc markup has not;${MARKUP} of `stars` holds emphasis, which the doc markup has not;${MARKUP} of `numbers` holds a numbered list, which the doc markup has not;${MARKUP} of `images` holds an image, which the doc markup has not;doc_markup.anti:28:1: warning: `nowhere` in ${MARKUP} of `unresolved` resolves to nothing"
    "${MARKUP} of `plus` holds;${MARKUP} of `bars` holds;in ${MARKUP} of `plus` resolves;has no `///` comment")
antic_warnings_test(warning_undocumented
    "--doc-warnings,--warn-undocumented,--runtime,${ANTIC_RUNTIME_DIR},-S,-o,${CMAKE_CURRENT_BINARY_DIR}/doc_undocumented.s,doc_markup.anti"
    "warning: the pub item `undocumented` has no `///` comment"
    "the pub item `plus` has no;the pub item `heads` has no")
# The `get` of a singleton and a function of a `tests` block are items the
# compiler writes, which --warn-undocumented leaves out.
add_expect_test(silent_doc_undocumented_written STATUS 0
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:antic>" --tests --doc-warnings
            --warn-undocumented --front-end doc_undocumented_written.anti)
add_test(NAME silent_doc_markup
    COMMAND antic --runtime "${ANTIC_RUNTIME_DIR}" -S
            -o "${CMAKE_CURRENT_BINARY_DIR}/doc_markup_silent.s"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/doc_markup.anti")
set_tests_properties(silent_doc_markup PROPERTIES FAIL_REGULAR_EXPRESSION "warning")

# The front end alone, which `anti check` runs on every source. It writes
# no assembly, no object and no library file.
add_test(NAME front_end_only
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DGOOD=${CMAKE_CURRENT_SOURCE_DIR}/programs/catch_exits.anti"
        "-DBAD=${CMAKE_CURRENT_SOURCE_DIR}/errors/errors.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/front-end"
        -P "${ANTIC_RUNNERS}/run_front_end.cmake")

add_expect_test(warning_one_segment STATUS 0
    PATTERN "geometry.anti:1:1: warning: the module path `geometry` has one segment, which is for a program's own files \\[single-segment-path\\]"
    COMMAND "$<TARGET_FILE:antic>" -c -o "${CMAKE_CURRENT_BINARY_DIR}/geometry.antl"
            "${CMAKE_CURRENT_SOURCE_DIR}/errors/geometry.anti")

add_expect_test(error_no_main STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/no_main.err"
    COMMAND "$<TARGET_FILE:antic>" --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/no_main" no_main.anti)

# Without --runtime, antic takes the runtime archive of the user's data
# directory, which is where an install puts it.
add_test(NAME runtime_from_data_dir
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/datadir"
        -P "${ANTIC_RUNNERS}/run_runtime_from_data_dir.cmake")

antic_test_area(compiler runtime std tool)
# Paths outside ASCII on the command line, in the place of antic, in the
# data directory of the user and in a project of anti. Windows reads each
# through UTF-16.
add_test(NAME unicode_paths
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/unicode-paths"
        -P "${ANTIC_RUNNERS}/run_unicode_paths.cmake")
antic_test_area(compiler runtime std)

# The platform linker links only for the operating system it runs on.
if(ANTIC_HOST_OS STREQUAL "linux")
    set(foreign_target macos-arm64)
else()
    set(foreign_target linux-x86_64)
endif()
add_expect_test(error_foreign_link STATUS 2
    PATTERN "^antic: linking for ${foreign_target} with the platform linker needs a host with the same operating system"
    COMMAND "$<TARGET_FILE:antic>" --target ${foreign_target} --linker platform
            --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/return42"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
# A dev build compiles the module first and refuses the link after it,
# with the status of a failed build. A library refuses before it.
add_expect_test(error_foreign_link_dev STATUS 1
    PATTERN "^antic: linking for ${foreign_target} with the platform linker needs a host with the same operating system"
    COMMAND "$<TARGET_FILE:antic>" --target ${foreign_target} --linker platform
            --dev --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/return42_dev"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
add_expect_test(error_foreign_link_library STATUS 2
    PATTERN "^antic: linking for ${foreign_target} with the platform linker needs a host with the same operating system"
    COMMAND "$<TARGET_FILE:antic>" --target ${foreign_target} --linker platform
            --lib shared --runtime "${ANTIC_RUNTIME_DIR}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/libr42"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")

# The back end folds an array length from size_of and names the target.
add_expect_test(error_array_length STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/zero_length.err"
    COMMAND "$<TARGET_FILE:antic>" -S --target linux-x86_64
            -o "${CMAKE_CURRENT_BINARY_DIR}/errors/zero_length.s"
            zero_length.anti)

add_expect_test(error_missing_runtime STATUS 2
    PATTERN "^antic: linking needs --runtime"
    COMMAND "$<TARGET_FILE:antic>" -o "${CMAKE_CURRENT_BINARY_DIR}/errors/return42"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")

add_expect_test(error_lexical STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/lexical.err"
    COMMAND "$<TARGET_FILE:antic>" -S -o "${CMAKE_CURRENT_BINARY_DIR}/errors/lexical.s"
            lexical.anti)

# A source of 64 MiB passes the front end, and one a byte longer is
# refused when it is read, before the lexer sees it.
add_test(NAME error_source_cap
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/source-cap"
        -P "${ANTIC_RUNNERS}/run_source_cap.cmake")

# The lexer refuses a NUL byte outside a literal, wherever it stands
# among the blocks the reader takes, and takes one inside a bytes
# literal.
add_test(NAME error_source_nul
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DNUL=${CMAKE_CURRENT_SOURCE_DIR}/errors/nul_byte.bin"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/source-nul"
        -P "${ANTIC_RUNNERS}/run_source_nul.cmake")

# Two mistakes produce exactly two messages.
add_expect_test(error_syntax STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/syntax.err"
    COMMAND "$<TARGET_FILE:antic>" -S -o "${CMAKE_CURRENT_BINARY_DIR}/errors/syntax.s"
            syntax.anti)

# The refusals of the programs of tests/errors, error_<name>. A message
# names the file alone, so each runs in the directory of its program.
set(LISTINGS "${CMAKE_CURRENT_BINARY_DIR}/listings")
file(MAKE_DIRECTORY "${LISTINGS}")
foreach(case "layout|-S,--target,linux-x86_64,-o,${LISTINGS}/layout.s,layout.anti"
        "layout_unit|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_unit.s,layout_unit.anti"
        "layout_size|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_size.s,layout_size.anti"
        "layout_shift|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_shift.s,layout_shift.anti"
        "layout_divide|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_divide.s,layout_divide.anti"
        "layout_divide_argument|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_divide_argument.s,layout_divide_argument.anti"
        "layout_divide_operand|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_divide_operand.s,layout_divide_operand.anti"
        "layout_constant_divide|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_constant_divide.s,layout_constant_divide.anti"
        "generic_length_divide|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_divide.s,generic_length_divide.anti"
        "generic_length_shift|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_shift.s,generic_length_shift.anti"
        "generic_length_shift_past_its_width|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_shift_past_its_width.s,generic_length_shift_past_its_width.anti"
        "generic_length_least|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_least.s,generic_length_least.anti"
        "generic_length_overflow|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_overflow.s,generic_length_overflow.anti"
        "generic_length_minus_least|-S,--target,linux-x86_64,-o,${LISTINGS}/generic_length_minus_least.s,generic_length_minus_least.anti"
        "layout_text_wrapping|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_text_wrapping.s,layout_text_wrapping.anti"
        "layout_text_saturating|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_text_saturating.s,layout_text_saturating.anti"
        "layout_text_mul_high|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_text_mul_high.s,layout_text_mul_high.anti"
        "layout_sum|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_sum.s,layout_sum.anti"
        "layout_span|-S,--target,linux-x86_64,-o,${LISTINGS}/layout_span.s,layout_span.anti"
        "frame_limit|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,linux-x86_64,-o,${LISTINGS}/frame_limit.s,frame_limit.anti"
        "frame_limit_arm64|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_arm64.s,frame_limit_arm64.anti"
        "frame_limit_sum|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_sum.s,frame_limit_sum.anti"
        "frame_limit_twice|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_twice.s,frame_limit_twice.anti"
        "frame_limit_align|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_align.s,frame_limit_align.anti"
        "frame_limit_first|-S,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_first.s,frame_limit_first.anti"
        "frame_limit_lines|-S,-g,--runtime,${ANTIC_RUNTIME_DIR},--target,macos-arm64,-o,${LISTINGS}/frame_limit_lines.s,frame_limit_lines.anti"
        "sizeof|-S,-o,${LISTINGS}/sizeof.s,sizeof.anti"
        "modifiers|-S,-o,${LISTINGS}/modifiers.s,modifiers.anti"
        "geo|-S,-o,${LISTINGS}/geo.s,geo.anti"
        "tail|-S,--target,windows-x86_64,-o,${LISTINGS}/tail.s,tail.anti"
        "loops|-S,-o,${LISTINGS}/loops.s,loops.anti"
        "loop_name|-S,-o,${LISTINGS}/loop_name.s,loop_name.anti"
        "visibility|-S,-o,${LISTINGS}/visibility.s,visibility.anti"
        "errors|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/errors.s,errors.anti"
        "workers|-S,-o,${LISTINGS}/workers.s,workers.anti"
        "own_copy|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/own_copy.s,own_copy.anti"
        "inline_required|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/inline_required.s,inline_required.anti"
        "construct_sets|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/construct_sets.s,construct_sets.anti"
        "construct_forms|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/construct_forms.s,construct_forms.anti"
        "construct_unknown|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/construct_unknown.s,construct_unknown.anti"
        "catch_place|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/catch_place.s,catch_place.anti"
        "failing|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/failing.s,failing.anti"
        "own_moves|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/own_moves.s,own_moves.anti"
        "own_params|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/own_params.s,own_params.anti"
        "if_let_moves|-S,-o,${LISTINGS}/if_let_moves.s,if_let_moves.anti"
        "owning_destruct|-S,-o,${LISTINGS}/owning_destruct.s,owning_destruct.anti"
        "literal_moves|-S,-o,${LISTINGS}/literal_moves.s,literal_moves.anti"
        "variant_owning|-S,-o,${LISTINGS}/variant_owning.s,variant_owning.anti"
        "generic_moves|-S,-o,${LISTINGS}/generic_moves.s,generic_moves.anti"
        "caller_params|-S,-o,${LISTINGS}/caller_params.s,caller_params.anti"
        "deref_new|-S,-o,${LISTINGS}/deref_new.s,deref_new.anti"
        "collection_copy|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/collection_copy.s,collection_copy.anti"
        "collection_objects|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/collection_objects.s,collection_objects.anti"
        "lent_params|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/lent_params.s,lent_params.anti"
        "lent_slices|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/lent_slices.s,lent_slices.anti"
        "index_several|-S,-o,${LISTINGS}/index_several.s,index_several.anti"
        "for_patterns|-S,-o,${LISTINGS}/for_patterns.s,for_patterns.anti"
        "lent_derived|-S,-o,${LISTINGS}/lent_derived.s,lent_derived.anti"
        "owning_values|-S,-o,${LISTINGS}/owning_values.s,owning_values.anti"
        "destroy_locals|-S,-o,${LISTINGS}/destroy_locals.s,destroy_locals.anti"
        "lent_tuples|-S,-o,${LISTINGS}/lent_tuples.s,lent_tuples.anti"
        "walk_copy|-S,-o,${LISTINGS}/walk_copy.s,walk_copy.anti"
        "walk_lent|-S,-o,${LISTINGS}/walk_lent.s,walk_lent.anti"
        "fn_may_fail|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/fn_may_fail.s,fn_may_fail.anti"
        "concrete_signature|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/concrete_signature.s,concrete_signature.anti"
        "final_replace|-S,-o,${LISTINGS}/final_replace.s,final_replace.anti"
        "refused_base_uses|-S,-o,${LISTINGS}/refused_base_uses.s,refused_base_uses.anti"
        "worker_walk|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/worker_walk.s,worker_walk.anti"
        "assert_call|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/assert_call.s,assert_call.anti"
        "qualified_bodies|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/qualified_bodies.s,qualified_bodies.anti"
        "qualified_calls|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/qualified_calls.s,qualified_calls.anti"
        "abstract_call|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/abstract_call.s,abstract_call.anti"
        "quiet_constant|-S,-o,${LISTINGS}/quiet_constant.s,quiet_constant.anti"
        "link_framework|-S,-o,${LISTINGS}/link_framework.s,link_framework.anti"
        "link_framework_syntax|-S,-o,${LISTINGS}/link_framework_syntax.s,link_framework_syntax.anti"
        "link_linux|-S,-o,${LISTINGS}/link_linux.s,link_linux.anti"
        "link_linux_syntax|-S,-o,${LISTINGS}/link_linux_syntax.s,link_linux_syntax.anti"
        "inherits_body|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/inherits_body.s,inherits_body.anti"
        "fail_forms|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/fail_forms.s,fail_forms.anti"
        "fail_no_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/fail_no_import.s,fail_no_import.anti"
        "defaults|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/defaults.s,defaults.anti"
        "tuples|-S,-o,${LISTINGS}/tuples.s,tuples.anti"
        "switch_fallthrough|-S,-o,${LISTINGS}/switch_fallthrough.s,switch_fallthrough.anti"
        "variant_cover|-S,-o,${LISTINGS}/variant_cover.s,variant_cover.anti"
        "switch_str|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/switch_str.s,switch_str.anti"
        "switch_str_no_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/switch_str_no_import.s,switch_str_no_import.anti"
        "hex_bytes|-S,-o,${LISTINGS}/hex_bytes.s,hex_bytes.anti"
        "half|-S,-o,${LISTINGS}/half.s,half.anti"
        "format_literal|-S,-o,${LISTINGS}/format_literal.s,format_literal.anti"
        "format_spec|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/format_spec.s,format_spec.anti"
        "format_types|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/format_types.s,format_types.anti"
        "format_no_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/format_no_import.s,format_no_import.anti"
        "format_call|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/format_call.s,format_call.anti"
        "deserialize_alloc|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/deserialize_alloc.s,deserialize_alloc.anti"
        "deserialize_no_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/deserialize_no_import.s,deserialize_no_import.anti"
        "destroy_from|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/destroy_from.s,destroy_from.anti"
        "destroy_from_no_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/destroy_from_no_import.s,destroy_from_no_import.anti"
        "transient|-S,-o,${LISTINGS}/transient.s,transient.anti"
        "member_keywords|-S,-o,${LISTINGS}/member_keywords.s,member_keywords.anti"
        "simd_decl|-S,-o,${LISTINGS}/simd_decl.s,simd_decl.anti"
        "simd_ops|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/simd_ops.s,simd_ops.anti"
        "inject_type|-S,-o,${LISTINGS}/inject_type.s,inject_type.anti"
        "inject_literal|-S,-o,${LISTINGS}/inject_literal.s,inject_literal.anti"
        "inject_missing|-S,-o,${LISTINGS}/inject_missing.s,inject_missing.anti"
        "dump_opt_without_a_provider|--dump-opt,dump_opt_without_a_provider.anti"
        "inject_wrong|-S,--inject,inject_wrong.Clock=inject_wrong.Console.get,-o,${LISTINGS}/inject_wrong.s,inject_wrong.anti"
        "inject_provider|-S,--inject,inject_provider.Logger=inject_provider.nowhere,--inject,inject_provider.Clock=inject_provider.ticks,-o,${LISTINGS}/inject_provider.s,inject_provider.anti"
        "inject_no_pointer|-S,--inject,inject_no_pointer.Clock=inject_no_pointer.ticks,-o,${LISTINGS}/inject_no_pointer.s,inject_no_pointer.anti"
        "inject_prefix|-S,--inject,inject_prefix.Logger=inject_prefix.Console.get,-o,${LISTINGS}/inject_prefix.s,inject_prefix.anti"
        "inject_cycle|-S,--inject,inject_cycle.Logger=inject_cycle.Console.get,--inject,inject_cycle.Clock=inject_cycle.Watch.get,-o,${LISTINGS}/inject_cycle.s,inject_cycle.anti"
        "inject_cycle_outside|-S,--inject,inject_cycle_outside.Store=inject_cycle_outside.Disk.get,--inject,inject_cycle_outside.Logger=inject_cycle_outside.Console.get,--inject,inject_cycle_outside.Clock=inject_cycle_outside.Watch.get,-o,${LISTINGS}/inject_cycle_outside.s,inject_cycle_outside.anti"
        "inject_plugin_empty|-S,--inject,inject_plugin_empty.Logger=plugin:,-o,${LISTINGS}/inject_plugin_empty.s,inject_plugin_empty.anti"
        "provides_lines|-S,-o,${LISTINGS}/provides_lines.s,provides_lines.anti"
        "plugin_calls|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/plugin_calls.s,plugin_calls.anti"
        "no_hooks_plugins|-S,--no-hooks,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/no_hooks_plugins.s,no_hooks_plugins.anti"
        "compound_wrapping|-S,-o,${LISTINGS}/compound_wrapping.s,compound_wrapping.anti"
        "long_float|-S,-o,${LISTINGS}/long_float.s,long_float.anti"
        "allow_names|-S,-o,${LISTINGS}/allow_names.s,allow_names.anti"
        "allow_places|-S,-o,${LISTINGS}/allow_places.s,allow_places.anti"
        "allow_unused|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/allow_unused.s,allow_unused.anti"
        "escaping_local|--dev,-S,-o,${LISTINGS}/escaping_local.s,escaping_local.anti"
        "use_after_free|--dev,-S,-o,${LISTINGS}/use_after_free.s,use_after_free.anti"
        "uninitialized_read|--dev,-S,-o,${LISTINGS}/uninitialized_read.s,uninitialized_read.anti"
        "index_out_of_range|--dev,-S,-o,${LISTINGS}/index_out_of_range.s,index_out_of_range.anti"
        "lock_order|--dev,-S,-o,${LISTINGS}/lock_order.s,lock_order.anti"
        "catch_none|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/catch_none.s,catch_none.anti"
        "nested_public|-S,-o,${LISTINGS}/nested_public.s,nested_public.anti"
        "nested_outside|-S,-o,${LISTINGS}/nested_outside.s,nested_outside.anti"
        "nested_forms|-S,-o,${LISTINGS}/nested_forms.s,nested_forms.anti"
        "nested_export|-S,-o,${LISTINGS}/nested_export.s,nested_export.anti"
        "hooks|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/hooks.s,hooks.anti"
        "closures|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/closures.s,closures.anti"
        "worker_params|-S,-o,${LISTINGS}/worker_params.s,worker_params.anti"
        "literal_type_name|-S,-o,${LISTINGS}/literal_type_name.s,literal_type_name.anti"
        "optional_values|-S,-o,${LISTINGS}/optional_values.s,optional_values.anti"
        "snapshots|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/snapshots.s,snapshots.anti"
        "synchronized|-S,-o,${LISTINGS}/synchronized.s,synchronized.anti"
        "sync_pairs|-S,-o,${LISTINGS}/sync_pairs.s,sync_pairs.anti"
        "operator_access|-S,-o,${LISTINGS}/operator_access.s,operator_access.anti"
        "concurrent|-S,-o,${LISTINGS}/concurrent.s,concurrent.anti"
        "concurrent_forms|-S,-o,${LISTINGS}/concurrent_forms.s,concurrent_forms.anti"
        "pointer_leak|-S,-o,${LISTINGS}/pointer_leak.s,pointer_leak.anti"
        "mutex_copy|-S,-o,${LISTINGS}/mutex_copy.s,mutex_copy.anti"
        "compare_swap|-S,-o,${LISTINGS}/compare_swap.s,compare_swap.anti"
        "pattern_malformed|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_malformed.s,pattern_malformed.anti"
        "pattern_exponential|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_exponential.s,pattern_exponential.anti"
        "pattern_exponential_assertions|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_exponential_assertions.s,pattern_exponential_assertions.anti"
        "pattern_exponential_reader|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_exponential_reader.s,pattern_exponential_reader.anti"
        "pattern_import|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_import.s,pattern_import.anti"
        "pattern_level|--target,linux-x86_64,--cpu,v1,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_level,pattern_level.anti"
        "raylib_level|--target,linux-x86_64,--cpu,v1,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/raylib_level,raylib_level.anti"
        "pattern_methods|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_methods.s,pattern_methods.anti"
        "pattern_bytes|-S,--runtime,${ANTIC_RUNTIME_DIR},-o,${LISTINGS}/pattern_bytes.s,pattern_bytes.anti"
        "generics|--front-end,generics.anti"
        "copy_names|--front-end,copy_names.anti"
        "generic_syntax|--front-end,generic_syntax.anti"
        "constraints|--front-end,constraints.anti"
        "hashing|--front-end,hashing.anti"
        "equality|--front-end,equality.anti"
        "enum_values|--front-end,enum_values.anti"
        "switch_arm_values|--front-end,switch_arm_values.anti"
        "overloads|--front-end,overloads.anti"
        "no_reflect|--front-end,--no-reflect,--runtime,${ANTIC_RUNTIME_DIR},no_reflect.anti"
        "no_reflect_after_a_message|--front-end,--no-reflect,--runtime,${ANTIC_RUNTIME_DIR},no_reflect_after_a_message.anti"
        "direct_imports|--front-end,--runtime,${ANTIC_RUNTIME_DIR},direct_imports.anti"
        "walk_interfaces|--front-end,--runtime,${ANTIC_RUNTIME_DIR},walk_interfaces.anti"
        "handles|--front-end,--runtime,${ANTIC_RUNTIME_DIR},handles.anti"
        "sorted|--front-end,--runtime,${ANTIC_RUNTIME_DIR},sorted.anti"
        "shared_handles|--front-end,--runtime,${ANTIC_RUNTIME_DIR},shared_handles.anti"
        "generic_copies|-S,-o,${LISTINGS}/generic_copies.s,generic_copies.anti"
        "copies_deep|-S,-o,${LISTINGS}/copies_deep.s,copies_deep.anti"
        "copies_deep_front_end|--front-end,copies_deep_front_end.anti"
        "copies_many|-S,-o,${LISTINGS}/copies_many.s,copies_many.anti"
        "never_result|--front-end,never_result.anti"
        "call_count_of_a_function_value|--front-end,call_count_of_a_function_value.anti"
        "call_gives_no_value|--front-end,call_gives_no_value.anti"
        "copy_nests_deep|--front-end,copy_nests_deep.anti"
        "copy_nests_deep_field|--front-end,copy_nests_deep_field.anti"
        "enum_value_called|--front-end,enum_value_called.anti"
        "function_not_concurrent|--front-end,function_not_concurrent.anti"
        "function_not_kept|--front-end,function_not_kept.anti"
        "iter_gives_no_iterator|--front-end,iter_gives_no_iterator.anti"
        "lent_result_no_pointer|--front-end,lent_result_no_pointer.anti"
        "moved_into_no_name|--front-end,moved_into_no_name.anti"
        "patch_argument_count|--front-end,patch_argument_count.anti"
        "patch_finds_an_int|--front-end,patch_finds_an_int.anti"
        "plugin_instance_of_a_value|--front-end,--runtime,${ANTIC_RUNTIME_DIR},plugin_instance_of_a_value.anti"
        "plugin_instance_of_a_long_path|--front-end,--runtime,${ANTIC_RUNTIME_DIR},plugin_instance_of_a_long_path.anti"
        "plugin_instance_of_an_optional_path|--front-end,--runtime,${ANTIC_RUNTIME_DIR},plugin_instance_of_an_optional_path.anti"
        "simd_lanes_compared|--front-end,simd_lanes_compared.anti"
        "simd_shuffle_of_a_variable|--front-end,simd_shuffle_of_a_variable.anti"
        "switch_refused_returns|--front-end,switch_refused_returns.anti"
        "expression_operands|--front-end,--runtime,${ANTIC_RUNTIME_DIR},expression_operands.anti"
        "generic_arguments_unbound|--front-end,generic_arguments_unbound.anti"
        "generic_shape_of_an_optional|--front-end,generic_shape_of_an_optional.anti"
        "expression_conversions|--front-end,--runtime,${ANTIC_RUNTIME_DIR},expression_conversions.anti"
        "expression_forms|--front-end,--runtime,${ANTIC_RUNTIME_DIR},expression_forms.anti"
        "construct_paths|--front-end,--runtime,${ANTIC_RUNTIME_DIR},construct_paths.anti"
        "class_members|--front-end,--runtime,${ANTIC_RUNTIME_DIR},class_members.anti"
        "thread_safe_paths|--front-end,--runtime,${ANTIC_RUNTIME_DIR},thread_safe_paths.anti"
        "call_forms|--front-end,--runtime,${ANTIC_RUNTIME_DIR},call_forms.anti"
        "generic_forms|--front-end,--runtime,${ANTIC_RUNTIME_DIR},generic_forms.anti"
        "to_slice_may_be_none|--front-end,to_slice_may_be_none.anti"
        "static_function_named_on_a_value|--front-end,static_function_named_on_a_value.anti"
        "private_function_named_on_a_value|--front-end,private_function_named_on_a_value.anti"
        "protected_function_named_on_a_value|--front-end,protected_function_named_on_a_value.anti"
        "export_type_twice|--front-end,export_type_twice.anti"
        "generic_constant_of_another_type|--front-end,generic_constant_of_another_type.anti"
        "generic_argument_none|--front-end,generic_argument_none.anti"
        "escape_paths|--front-end,--runtime,${ANTIC_RUNTIME_DIR},escape_paths.anti"
        "tests_setup|--front-end,--tests,tests_setup.anti"
        "tests_teardown|--front-end,--tests,tests_teardown.anti"
        "tests_may_fail|--front-end,--tests,--runtime,${ANTIC_RUNTIME_DIR},tests_may_fail.anti"
        "tests_block_holds_a_struct|--front-end,--tests,tests_block_holds_a_struct.anti"
        "tests_block_twice|--front-end,--tests,tests_block_twice.anti"
        "tests_block_without_a_brace|--front-end,--tests,tests_block_without_a_brace.anti"
        "tests_block_function_without_a_name|--front-end,--tests,tests_block_function_without_a_name.anti"
        "tests_block_function_of_an_unknown_parameter_type|--front-end,--tests,tests_block_function_of_an_unknown_parameter_type.anti"
        "checks_escaping_local_in_a_tests_block|--front-end,--tests,checks_escaping_local_in_a_tests_block.anti"
        "checks_use_after_free_in_a_tests_block|--front-end,--tests,checks_use_after_free_in_a_tests_block.anti"
        "checks_uninitialized_read_in_a_tests_block|--front-end,--tests,checks_uninitialized_read_in_a_tests_block.anti"
        "checks_index_out_of_range_in_a_tests_block|--front-end,--tests,checks_index_out_of_range_in_a_tests_block.anti"
        "checks_paths_let_else_in_a_tests_block|--front-end,--tests,checks_paths_let_else_in_a_tests_block.anti"
        "checks_lock_order_in_a_tests_block|--front-end,--tests,checks_lock_order_in_a_tests_block.anti"
        "checks_blocking_under_lock_in_a_tests_block|--front-end,--tests,--warnings-as-errors,checks_blocking_under_lock_in_a_tests_block.anti"
        "checks_unused_result_in_a_tests_block|--front-end,--tests,--warnings-as-errors,checks_unused_result_in_a_tests_block.anti"
        "fixtures_block_holds_a_struct|--front-end,--tests,fixtures_block_holds_a_struct.anti"
        "fixtures_block_twice|--front-end,--tests,fixtures_block_twice.anti"
        "hex_escape_short|--front-end,hex_escape_short.anti"
        "tuple_element_hexadecimal|--front-end,tuple_element_hexadecimal.anti"
        "assert_message_is_a_variable|--front-end,assert_message_is_a_variable.anti")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 arguments)
    string(REPLACE "," ";" arguments "${arguments}")
    add_expect_test(error_${name} STATUS 1
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
        EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/${name}.err"
        COMMAND "$<TARGET_FILE:antic>" ${arguments})
endforeach()
# An `if` whose statement stands at the last level the parser takes.
# DESIGN: finding T103 of docs/audit/tests-findings.md. antic 0.2.0 never
# ends on this source and takes about two gigabytes of memory per second,
# so the test stops it after two seconds, where a matrix test would let it
# run for sixty. An antic that refuses the source needs a few
# milliseconds.
add_expect_test(error_if_at_the_depth_limit STATUS 1
    TIMEOUT 2
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/if_at_the_depth_limit.err"
    COMMAND "$<TARGET_FILE:antic>" --front-end if_at_the_depth_limit.anti)

# Semantic analysis reports every error it finds.
add_expect_test(error_types STATUS 1
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/errors"
    EXPECTED "${CMAKE_CURRENT_SOURCE_DIR}/errors/types.err"
    COMMAND "$<TARGET_FILE:antic>" -S -o "${CMAKE_CURRENT_BINARY_DIR}/errors/types.s"
            types.anti)

# The back end and the targets: the IR, the LLVM text, the dumps, the
# assembly, the processor levels, the links and the pinned bytes of the
# output.

# The processor levels. src/antic/cpu.c holds the table for antic and
# tools/cpu-levels holds it for the build, so the two are compared.
add_test(NAME cpu_levels_pin
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DLEVELS=${PROJECT_SOURCE_DIR}/tools/cpu-levels"
        -P "${ANTIC_RUNNERS}/run_cpu_pin.cmake")

# The data layout of every target and the CPU attributes of every level that
# the LLVM back end writes are the ones the pinned clang writes.
add_test(NAME llvm_datalayout_pin
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DCLANG=${ANTIC_CLANG_DIR}/bin/clang"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm_datalayout_pin"
        -P "${ANTIC_RUNNERS}/run_llvm_datalayout_pin.cmake")

# The text of the LLVM back end passes the verifier of opt for every program
# of tests/dump, tests/asm and tests/programs, in release and dev mode, one test per
# target. From the step emit-wide on the translator takes every operation
# of the IR, so a program it refuses fails the test.
# DESIGN: one test per target, since each runs antic twice per program. As
# one test the twelve runs per program took over nine minutes under ASan,
# whose start alone costs a fifth of a second.
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME llvm_verify_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DOPT=${ANTIC_OPT}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/dump,${CMAKE_CURRENT_SOURCE_DIR}/asm,${CMAKE_CURRENT_SOURCE_DIR}/programs"
            "-DTARGETS=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm_verify/${target}"
            -P "${ANTIC_RUNNERS}/run_llvm_verify.cmake")
endforeach()
# run_llvm_verify.cmake fails for an antic that a signal ends, and for a
# refused file that its list of the files that are no program lacks.
add_test(NAME llvm_verify_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_llvm_verify.cmake"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DOPT=${ANTIC_OPT}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DTARGET=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm_verify_runner"
        -P "${ANTIC_RUNNERS}/run_llvm_verify_self.cmake")

# The tool run of the LLVM back end: --keep-llvm, the bitcode of release
# mode alone and -S. A failed opt or llc prints its own message and then
# the line of antic. --opt and --llc name the tool, here one that refuses
# the options antic passes: llc for opt, and llvm-mc for llc, since opt
# takes the options of llc. Every host runs them.
add_test(NAME llvm_run
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm_run"
        -P "${ANTIC_RUNNERS}/run_llvm_run.cmake")
add_expect_test(llvm_opt_failed STATUS 1
    PATTERN "llc(\\.exe)?: error: -passes is for .mir file only.*antic: opt failed"
    COMMAND $<TARGET_FILE:antic>
            --runtime "${ANTIC_RUNTIME_DIR}" --opt "${ANTIC_LLC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/llvm_opt_failed"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
add_expect_test(llvm_llc_failed STATUS 1
    PATTERN "llvm-mc(\\.exe)?: Unknown command line argument .*antic: llc failed"
    COMMAND $<TARGET_FILE:antic> --dev
            --runtime "${ANTIC_RUNTIME_DIR}" --llc "${ANTIC_LLVM_MC}"
            -o "${CMAKE_CURRENT_BINARY_DIR}/llvm_llc_failed"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")

# The test llvm_inline_lines: a release build with -g inlines a small
# callee, and the line table names the line of the callee in the code of
# its caller.
add_test(NAME llvm_inline_lines
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/llvm_inline_lines.anti"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-inline-lines"
        -P "${ANTIC_RUNNERS}/run_llvm_inline_lines.cmake")

# The test of the step tables of docs/work-order-llvm-optimization.md: a
# release build calls the function of an object of a known class
# directly after opt, across the call of the `created` hook. Every host
# builds for every target, so each spelling of the name is read on every
# host. The Windows VM found the COFF one missing.
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME direct_calls_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DOPT=${ANTIC_OPT}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/table_hook.anti"
            "-DFUNCTION=table_hook.main"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/direct-calls/${target}"
            -P "${ANTIC_RUNNERS}/run_direct_calls.cmake")
    set_tests_properties(direct_calls_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A COFF host of plugins exports every name its plugin imports, and the
# plugin lists as many places as its table counts. The VM run runs both.
foreach(target windows-x86_64 windows-arm64)
    add_test(NAME llvm_coff_plugin_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-coff-plugin/${target}"
            -P "${ANTIC_RUNNERS}/run_llvm_coff_plugin.cmake")
    set_tests_properties(llvm_coff_plugin_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()
# A library that keeps an `f16` converts it through two functions of the
# runtime below x86-64-v3, and takes them from its host as it takes every
# other one.
add_test(NAME llvm_coff_plugin_f16
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
        "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
        "-DTARGET=windows-x86_64"
        "-DCPU=v2"
        "-DLIBRARY=halves"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-coff-plugin/f16"
        -P "${ANTIC_RUNNERS}/run_llvm_coff_plugin.cmake")
set_tests_properties(llvm_coff_plugin_f16 PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# The archive holds a runtime per level, so that a program built with --cpu
# below its target's default links a runtime of that level.
add_test(NAME cpu_archive_levels
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DLEVELS=${PROJECT_SOURCE_DIR}/tools/cpu-levels"
        "-DTARGETS=linux-x86_64|linux-arm64|macos-x86_64|macos-arm64|windows-x86_64|windows-arm64"
        -P "${ANTIC_RUNNERS}/run_cpu_archive.cmake")
set_tests_properties(cpu_archive_levels PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# One test per x86_64 level: v3 writes the VEX forms of AVX and the two
# levels below it write the SSE forms. v2 adds no instruction that llc
# writes for the program, so it differs from v1 in the runtime alone.
set(cpu_sse "\taddsd\t|\taddss\t|\tmulss\t|\tucomisd\t|\tcvtss2sd\t|\tmovsd\t")
set(cpu_avx "\tvaddsd\t|\tvaddss\t|\tvmulss\t|\tvucomisd\t|\tvcvtss2sd\t|\tvmovsd\t")
foreach(case "v1,${cpu_sse},${cpu_avx}" "v2,${cpu_sse},${cpu_avx}"
        "v3,${cpu_avx},${cpu_sse}")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 level)
    list(GET parts 1 uses)
    list(GET parts 2 avoids)
    add_test(NAME cpu_level_${level}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DTARGET=linux-x86_64"
            "-DLEVEL=${level}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/dump/floats.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cpu-level"
            "-DUSES=${uses}"
            "-DAVOIDS=${avoids}"
            -P "${ANTIC_RUNNERS}/run_cpu_level.cmake")
endforeach()

# One test per ARM64 level, through the target that defaults to it. The
# level's instructions are the atomics: one instruction at armv8.2 and
# above, a load-store exclusive loop below.
set(cpu_lse "casal|ldaddal|swpal")
set(cpu_exclusive "ldaxr|stlxr")
foreach(case "linux-arm64,armv8.0,${cpu_exclusive},${cpu_lse}"
        "windows-arm64,armv8.2,${cpu_lse},${cpu_exclusive}"
        "macos-arm64,armv8.5,${cpu_lse},${cpu_exclusive}")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 target)
    list(GET parts 1 level)
    list(GET parts 2 uses)
    list(GET parts 3 avoids)
    antic_static_library(library_name anti_rt "${target}")
    set(library "${ANTIC_RUNTIME_DIR}/lib/${target}/${level}/${library_name}")
    add_test(NAME cpu_level_${level}
        COMMAND "${CMAKE_COMMAND}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DLIBRARY=${library}"
            "-DTARGET=${target}"
            "-DLEVEL=${level}"
            "-DUSES=${uses}"
            "-DAVOIDS=${avoids}"
            -P "${ANTIC_RUNNERS}/run_cpu_runtime.cmake")
    set_tests_properties(cpu_level_${level} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# The atomic operations of a program are LLVM atomic instructions on every
# target, and each target and level writes the instructions its runtime
# holds: one instruction with LSE, a load-store exclusive loop on armv8.0,
# and the lock prefix on x86_64. No call of the runtime remains.
add_test(NAME llvm_atomics
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/atomics.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-atomics"
        -P "${ANTIC_RUNNERS}/run_llvm_atomics.cmake")
set(atomic_lse "\tcasal\t|\tldaddal\t|\tswpal\t|\tcasalb\t|\tcasalh\t")
set(atomic_exclusive "\tldaxr\t|\tstlxr\t|\tldaxrb\t|\tstlxrh\t")
set(atomic_x86 "\tlock\t\t|xadd|cmpxchg|\txchg")
set(atomic_calls "anti_rt_atomic|__aarch64_")
foreach(case "linux-arm64,armv8.0,${atomic_exclusive},${atomic_lse}"
        "linux-arm64,armv8.2,${atomic_lse},${atomic_exclusive}"
        "linux-arm64,armv8.5,${atomic_lse},${atomic_exclusive}"
        "windows-arm64,armv8.2,${atomic_lse},${atomic_exclusive}"
        "macos-arm64,armv8.5,${atomic_lse},${atomic_exclusive}"
        "linux-x86_64,v1,${atomic_x86},"
        "linux-x86_64,v3,${atomic_x86},"
        "macos-x86_64,v3,${atomic_x86},"
        "windows-x86_64,v3,${atomic_x86},")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 target)
    list(GET parts 1 level)
    list(GET parts 2 uses)
    list(GET parts 3 avoids)
    if(avoids STREQUAL "")
        set(avoids "${atomic_calls}")
    else()
        set(avoids "${avoids}|${atomic_calls}")
    endif()
    add_test(NAME atomics_${target}_${level}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DTARGET=${target}"
            "-DLEVEL=${level}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/atomics.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/atomics-level"
            "-DUSES=${uses}"
            "-DAVOIDS=${avoids}"
            -P "${ANTIC_RUNNERS}/run_cpu_level.cmake")
endforeach()

# An atomic load of the runtime is sequentially consistent on every ARM64
# target and level, as src/rt/atomic.c promises. Windows compiled it through
# `volatile` once, which is a plain load there.
foreach(target linux-arm64 macos-arm64 windows-arm64)
    foreach(level armv8.0 armv8.2 armv8.5)
        antic_static_library(library_name anti_rt "${target}")
        set(library "${ANTIC_RUNTIME_DIR}/lib/${target}/${level}/${library_name}")
        add_test(NAME atomic_load_${target}_${level}
            COMMAND "${CMAKE_COMMAND}"
                "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                "-DLIBRARY=${library}"
                "-DTARGET=${target}"
                -P "${ANTIC_RUNNERS}/run_atomic_load.cmake")
        set_tests_properties(atomic_load_${target}_${level} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
endforeach()

# The two conversions of f16. ARM64 and x86-64-v3 have one instruction
# for each, and v1 and v2, which lack F16C, call the runtime. No call
# reaches the conversions of compiler-rt.
set(f16_call "anti_rt_f16_to_f32|anti_rt_f32_to_f16")
set(f16_f16c "\tvcvtph2ps\t|\tvcvtps2ph\t")
set(f16_fcvt "\tfcvt\ts|\tfcvt\th")
set(f16_rt "__extendhfsf2|__truncsfhf2")
foreach(case "linux-x86_64,v1,${f16_call},cvtph2ps|cvtps2ph|${f16_rt}"
        "linux-x86_64,v2,${f16_call},cvtph2ps|cvtps2ph|${f16_rt}"
        "linux-x86_64,v3,${f16_f16c},${f16_call}|${f16_rt}"
        "windows-x86_64,v1,${f16_call},cvtph2ps|cvtps2ph|${f16_rt}"
        "windows-x86_64,v3,${f16_f16c},${f16_call}|${f16_rt}"
        "linux-arm64,armv8.0,${f16_fcvt},${f16_call}|${f16_rt}"
        "macos-arm64,armv8.5,${f16_fcvt},${f16_call}|${f16_rt}")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 target)
    list(GET parts 1 level)
    list(GET parts 2 uses)
    list(GET parts 3 avoids)
    add_test(NAME f16_${target}_${level}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DTARGET=${target}"
            "-DLEVEL=${level}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/half.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/f16"
            "-DUSES=${uses}"
            "-DAVOIDS=${avoids}"
            -P "${ANTIC_RUNNERS}/run_cpu_level.cmake")
endforeach()

# The native width of a simd operation: one instruction on the registers
# of 32 bytes at x86-64-v3, and two on the 16 bytes of every other level
# and of ARM64.
foreach(case "linux-x86_64,v3,vaddps[^\n]*%ymm,1"
        "linux-x86_64,v1,addps[^\n]*%xmm,2"
        "linux-x86_64,v2,addps[^\n]*%xmm,2"
        "macos-arm64,armv8.5,fadd.4s\tv,2"
        "linux-arm64,armv8.0,fadd\tv[0-9]+.4s,2")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 target)
    list(GET parts 1 level)
    list(GET parts 2 pattern)
    list(GET parts 3 count)
    add_test(NAME simd_width_${target}_${level}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DTARGET=${target}"
            "-DLEVEL=${level}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/simd_wide.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/simd"
            "-DPATTERN=${pattern}"
            "-DCOUNT=${count}"
            -P "${ANTIC_RUNNERS}/run_simd_width.cmake")
endforeach()

# DESIGN: the start-up check on a real machine below the level. Rosetta
# runs a macos-x86_64 program on a macos-arm64 host and has no AVX2, so a
# program of the default level x86-64-v3 refuses there with the message of
# the section. Every other host runs the check in the unit tests, where
# ANTI_DEV_CPU stands a level in for the processor.
if(ANTIC_HOST_TARGET STREQUAL "macos-arm64")
    add_test(NAME cpu_check_refuses
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DTARGET=macos-x86_64"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cpu-check"
            "-DNEEDS=AVX2 .x86-64-v3, 2013 or later."
            -P "${ANTIC_RUNNERS}/run_cpu_check.cmake")
    set_tests_properties(cpu_check_refuses PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endif()

# A module that writes no function writes no empty CodeView subsection of
# symbols, which lld-link warns of. codeview_empty_refuses_<target> feeds
# the check an object with an empty one, which it must refuse.
foreach(target windows-x86_64 windows-arm64)
    add_test(NAME codeview_empty_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DSTD=${ANTIC_RUNTIME_DIR}/std"
            "-DSOURCE=${ANTIC_RUNTIME_DIR}/std/anti/collection/tree.antl"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/codeview-empty"
            -P "${ANTIC_RUNNERS}/run_codeview_empty.cmake")
    add_test(NAME codeview_empty_refuses_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DCLANG=${CMAKE_C_COMPILER}"
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/codeview-empty"
            -P "${ANTIC_RUNNERS}/run_codeview_empty.cmake")
endforeach()

# A variant of 65536 cases takes a tag of 32 bits. The runner writes the
# source and runs the program.
add_test(NAME variant_wide_tag
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/variant-wide-tag"
        -P "${ANTIC_RUNNERS}/run_variant_wide_tag.cmake")

# lld links a program for every target on this host. The test of a
# target without a sysroot in the runtime archive is skipped. The second
# program holds an aggregate constant with an address in it, which lands
# in the section each format keeps for data the loader writes.
foreach(case "linux-x86_64|elf64-x86-64" "linux-arm64|elf64-littleaarch64"
        "macos-x86_64|mach-o 64-bit x86-64" "macos-arm64|mach-o arm64"
        "windows-x86_64|coff-x86-64" "windows-arm64|coff-arm64")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 target)
    list(GET parts 1 format)
    foreach(program return42 const_data)
        set(suffix "")
        if(NOT program STREQUAL "return42")
            set(suffix "_${program}")
        endif()
        add_test(NAME cross_link_${target}${suffix}
            COMMAND "${CMAKE_COMMAND}"
                "-DANTIC=$<TARGET_FILE:antic>"
                "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/${program}.anti"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cross"
                "-DTARGET=${target}"
                "-DFORMAT=${format}"
                -P "${ANTIC_RUNNERS}/run_cross_link.cmake")
        set_tests_properties(cross_link_${target}${suffix} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
    # The step runtime-lto of docs/work-order-llvm-optimization.md: lld
    # links the bitcode of the program with the runtime as bitcode of
    # each mode for every target.
    foreach(mode full thin)
        add_test(NAME cross_link_lto_${mode}_${target}
            COMMAND "${CMAKE_COMMAND}"
                "-DANTIC=$<TARGET_FILE:antic>"
                "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cross-lto-${mode}"
                "-DTARGET=${target}"
                "-DFORMAT=${format}"
                "-DOPTIONS=--lto,${mode}"
                -P "${ANTIC_RUNNERS}/run_cross_link.cmake")
        set_tests_properties(cross_link_lto_${mode}_${target} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
endforeach()

# Every link drops the code a program never calls. A hello-world program
# calls anti_rt_write of src/rt/io.c and never anti_rt_exit of the same
# file, so the second must be gone from the executable of every target.
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME dead_code_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/link-identity/hello.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/dead-code"
            "-DTARGET=${target}"
            "-DKEPT=anti_rt_write"
            "-DDROPPED=anti_rt_exit"
            -P "${ANTIC_RUNNERS}/run_dead_code.cmake")
    set_tests_properties(dead_code_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# Two functions and two descriptors whose contents could be folded keep
# addresses of their own in a release program of every target, in the
# default LTO link and in the object link of --lto none.
set(distinct_source "${CMAKE_CURRENT_SOURCE_DIR}/link-identity/distinct.anti")
foreach(target IN LISTS ANTIC_TARGETS)
    foreach(lto full none)
        if(lto STREQUAL "full")
            set(name distinct_addresses_${target})
        else()
            set(name distinct_addresses_lto_${lto}_${target})
        endif()
        add_test(NAME ${name}
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${distinct_source}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/distinct-addresses/${lto}"
                "-DTARGET=${target}"
                "-DLTO=${lto}"
                "-DROOT=${CMAKE_SOURCE_DIR}"
                -P "${ANTIC_RUNNERS}/run_distinct_addresses.cmake")
        set_tests_properties(${name} PROPERTIES
            SKIP_REGULAR_EXPRESSION "SKIP: ")
    endforeach()
endforeach()

# Every object of a program and of its runtime carries the
# address-significance table that the safe folding of lld reads.
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME address_tables_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DSOURCE=${distinct_source}"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/address-tables/${target}"
            -P "${ANTIC_RUNNERS}/run_address_tables.cmake")
    set_tests_properties(address_tables_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A windows-x86_64 program holds no 32-bit absolute address, and runs on a
# Windows host.
add_test(NAME windows_addresses
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/link-identity/hello.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/windows-addresses"
        "-DROOT=${CMAKE_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_windows_addresses.cmake")
set_tests_properties(windows_addresses PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# A release build links the runtime as bitcode through full LTO unless it
# is told otherwise or cannot.
add_test(NAME lto_default
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        "-DHOSTING=${CMAKE_CURRENT_SOURCE_DIR}/programs/inject_default.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/lto-default"
        -P "${ANTIC_RUNNERS}/run_lto_default.cmake")

# --lto takes one of its two modes, and links a program in release mode
# alone. A runtime archive without the runtime as bitcode of the mode is
# refused before anything compiles.
add_expect_test(lto_mode STATUS 2
    PATTERN "^antic: --lto takes full, thin or none, not fast"
    COMMAND $<TARGET_FILE:antic> --runtime "${ANTIC_RUNTIME_DIR}"
            --lto fast -o "${CMAKE_CURRENT_BINARY_DIR}/lto_mode"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
foreach(case "dev|--dev" "assembly|-S" "library|-c" "lib|--lib|static"
        "platform|--linker|platform")
    string(REPLACE "|" ";" parts "${case}")
    list(POP_FRONT parts what)
    add_expect_test(lto_refused_${what} STATUS 2
        PATTERN "^antic: --lto links a program in release mode, without --dev, -S, -c, --lib or --linker platform"
        COMMAND $<TARGET_FILE:antic> --runtime "${ANTIC_RUNTIME_DIR}"
                --lto full ${parts}
                -o "${CMAKE_CURRENT_BINARY_DIR}/lto_refused_${what}"
                "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")
endforeach()
# The .def file of a Windows program that hosts plugins lists the COFF
# symbols of its object, which --lto makes bitcode.
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/windows-x86_64")
    add_expect_test(lto_refused_windows_host STATUS 1
        PATTERN "^antic: --lto links no Windows program that hosts plugins"
        COMMAND $<TARGET_FILE:antic> --runtime "${ANTIC_RUNTIME_DIR}"
                --target windows-x86_64 --lto full
                -o "${CMAKE_CURRENT_BINARY_DIR}/lto_refused_windows_host.exe"
                "${CMAKE_CURRENT_SOURCE_DIR}/programs/inject_default.anti")
endif()

add_expect_test(lto_no_bitcode STATUS 2
    PATTERN "^antic: --lto thin needs .*/lib/${ANTIC_HOST_TARGET}/[^/]+/bitcode/thin/[^/]+, the runtime as bitcode"
    COMMAND $<TARGET_FILE:antic> --runtime "${CMAKE_CURRENT_BINARY_DIR}"
            --lto thin -o "${CMAKE_CURRENT_BINARY_DIR}/lto_no_bitcode"
            "${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti")

# A release links its macOS binaries against the pinned Apple SDK, and an
# SDK that changed under that name is refused.
add_test(NAME macos_sdk
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DCLANG=${ANTIC_CLANG_DIR}/bin/clang"
            "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/macossdk"
            -P "${ANTIC_RUNNERS}/run_macos_sdk.cmake")
set_tests_properties(macos_sdk PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")
# run_macos_sdk.cmake skips for a missing SDK alone, and fails for one
# that changed under the pinned name.
add_test(NAME macos_sdk_runner
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DRUNNER=${ANTIC_RUNNERS}/run_macos_sdk.cmake"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/macossdk-runner"
            -P "${ANTIC_RUNNERS}/run_macos_sdk_self.cmake")
set_tests_properties(macos_sdk_runner PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# A Windows executable carries the CodeView record of the PDB that
# lld-link wrote beside it. It holds no path of the machine that linked it
# either, because the link passes /PDBALTPATH:%_PDB%.
foreach(target windows-x86_64 windows-arm64)
    add_test(NAME pdb_guid_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DCHECK=${CMAKE_SOURCE_DIR}/tools/check-pdb.cmake"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/pdb"
            "-DTARGET=${target}"
            -P "${ANTIC_RUNNERS}/run_pdb_guid.cmake")
    set_tests_properties(pdb_guid_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# The PDB of a Windows program names every function of it, in a release
# build and in one with -g, and holds no path of the build. Release mode
# inlines inner, outer and put, which then have no record of their own, as
# the entry on inlined frames in docs/decisions.md says. skipped keeps its
# frame for the skip it passes.
set(pdb_names "stack_trace.skipped;stack_trace.main")
foreach(target windows-x86_64 windows-arm64)
    add_test(NAME pdb_names_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/trace/stack_trace.anti"
            "-DNAMES=${pdb_names}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/pdb-names"
            "-DTARGET=${target}"
            "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_pdb_names.cmake")
    set_tests_properties(pdb_names_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# antic writes the same LLVM text for every test program on every host.
add_test(NAME emit_identity
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DPROGRAMS=${CMAKE_CURRENT_SOURCE_DIR}/programs"
        "-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/emit-identity/programs.sha256"
        "-DVERSION=${PROJECT_VERSION}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/emit-identity"
        "-DPINNED=${CMAKE_CURRENT_BINARY_DIR}/emit-identity-pinned"
        -P "${ANTIC_RUNNERS}/run_emit_identity.cmake")

# The runner keeps the texts of its manifest and names the first line that
# moved in each text that differs. It writes a manifest on the Mac alone.
if(ANTIC_HOST_OS STREQUAL "macos")
    add_test(NAME emit_identity_texts
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DVERSION=${PROJECT_VERSION}"
            "-DRUNNER=${ANTIC_RUNNERS}/run_emit_identity.cmake"
            "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/emit-identity-texts"
            -P "${ANTIC_RUNNERS}/run_emit_identity_self.cmake")
endif()

# One object links to the same bytes for macos-arm64 on every host.
add_test(NAME link_identity_macos-arm64
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/link-identity/return42.macos-arm64.sha256"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/link-identity"
        -P "${ANTIC_RUNNERS}/run_link_identity.cmake")
set_tests_properties(link_identity_macos-arm64 PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# A program that names a framework links against Apple's SDK. The
# macos-x86_64 program runs under Rosetta, which has no AVX2, so it takes
# the v1 level and the v1 runtime of the archive.
foreach(target macos-arm64 macos-x86_64)
    set(framework_options "")
    if(target STREQUAL "macos-x86_64")
        set(framework_options "--cpu,v1")
    endif()
    add_test(NAME framework_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTIC=$<TARGET_FILE:antic>"
            "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DOPTIONS=${framework_options}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/framework/core_foundation.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/framework"
            "-DTARGET=${target}"
            -P "${ANTIC_RUNNERS}/run_framework.cmake")
    set_tests_properties(framework_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A shared library takes the frameworks, the `link linux` libraries, the
# glibc mode and the memory checks of a program of its module.
add_test(NAME shared_inputs
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/shared-inputs"
        -P "${ANTIC_RUNNERS}/run_shared_inputs.cmake")

# Dumps of compiler stages, compared with expected files in tests/dump.
# scale.tokens is the token listing that antic prints for scale.anti.
antic_dump_test(tokens scale
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.tokens"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.anti")

# A doc comment is one token, printed with its first source line.
antic_dump_test(tokens docs
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/docs.tokens"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/docs.anti")

# The groups of a float literal, a character literal, a pattern literal and
# a reserved word.
antic_dump_test(tokens kinds
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/kinds.tokens"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/kinds.anti")

# scale.ast is the syntax tree listing that antic prints for scale.anti.
antic_dump_test(ast scale
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.anti")

# `fallthrough;` is a statement of its own in the tree of an arm.
antic_dump_test(ast switch_fallthrough
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/switch_fallthrough.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/switch_fallthrough.anti")

# Type parameters and type arguments in the tree: `>>` closes two lists,
# and `<` in an expression opens a list by the rule of C#.
antic_dump_test(ast generics_syntax
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/generics_syntax.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/generics_syntax.anti")

# An `f"..."` is one node, with the value of each `{expr}` below it.
antic_dump_test(ast format
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/format.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/format.anti")

# R153 of "Rules of 2026-10-13" in docs/decisions.md: under --tests the
# tree holds the functions of the `tests` and the `fixtures` block.
antic_dump_test(ast test_blocks
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/test_blocks.ast"
    ARGS --tests "${CMAKE_CURRENT_SOURCE_DIR}/dump/test_blocks.anti")

# The nodes of the parsed tree that no other dump holds. The checker would
# refuse nodes.anti, which the parser takes.
antic_dump_test(ast nodes
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/nodes.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/nodes.anti")

# The sides of the tree that no other dump reaches: a `\` in a doc
# comment, `<<%`, `+%`, `+|`, `-%` and `-|`, an anonymous function without
# a result, a byte string, a variant without its types and an enum without
# a base.
antic_dump_test(ast sides
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/sides.ast"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/sides.anti")

# The nodes the checker writes into the tree: an atomic read and write,
# `p?.x`, `to_slice`, the built-ins of a simd struct, `mul_high`, a call
# whose error the `catch` of its block takes, the bound names of the
# arms of a `switch` and of a `select` and the descriptor of the interface
# that `instance` of a library takes.
antic_dump_test(types checked_nodes
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/checked_nodes.types"
    ARGS -I "${ANTIC_RUNTIME_DIR}/std"
         "${CMAKE_CURRENT_SOURCE_DIR}/dump/checked_nodes.anti")

# `alloc T { }` holds its literal alone and `for 0..3` binds no name, in
# the tree and in the typed tree.
foreach(stage ast types)
    antic_dump_test(${stage} alloc_loops
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/alloc_loops.${stage}"
        ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/alloc_loops.anti")
endforeach()

# scale.types is the typed tree listing that antic prints for scale.anti.
antic_dump_test(types scale
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.types"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/scale.anti")

# lanes_and_flags.ir holds a simd operation of one operand and a subtraction that
# gives its flags, which no other listing shows.
antic_dump_test(ir lanes_and_flags
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/lanes_and_flags.ir"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/lanes_and_flags.anti")

# main.ir is the IR listing that antic prints for main.anti.
antic_dump_test(ir main
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/main.ir"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/main.anti")

antic_dump_test(ir modules
    "${MODULES}/main.ir"
    ARGS -I "${LIBS}" "${MODULES}/main.anti")
set_tests_properties(dump_ir_modules PROPERTIES FIXTURES_REQUIRED twice_antl)

# Under --lto none every function of an ARM64 program and of its runtime
# starts on a 16-byte boundary.
foreach(target macos-arm64 linux-arm64 windows-arm64)
    add_test(NAME function_alignment_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/programs/devirtualise.anti"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/function-alignment/${target}"
            -P "${ANTIC_RUNNERS}/run_function_alignment.cmake")
    set_tests_properties(function_alignment_${target} PROPERTIES
        TIMEOUT 120 SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# The test llvm_build_id of docs/work-order-llvm-back-end.md: under the
# LLVM back end a -g build and a plain build of one program give one build
# id, since the digest leaves out every span of the text that -g added.
# The program has several functions, so -g adds a subprogram and lines to
# each. COFF writes subprograms in the plain build too.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    foreach(target ${ANTIC_HOST_TARGET} windows-x86_64)
        add_test(NAME llvm_build_id_${target}
            COMMAND "${CMAKE_COMMAND}"
                ${ANTIC_AND_RUNTIME}
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/trace/stack_trace.anti"
                "-DOTHER=${CMAKE_CURRENT_SOURCE_DIR}/programs/return42.anti"
                "-DOPTIONS=--target|${target}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-build-id/${target}"
                -P "${ANTIC_RUNNERS}/run_build_id.cmake")
    endforeach()
endif()

# A function that may fail and returns a tuple takes one out pointer, the
# last parameter, and not one per element. The header of clib_tuples
# pins the same signature on the C side.
add_test(NAME ir_tuple_out
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DCOMMAND=--runtime,${ANTIC_RUNTIME_DIR},-I,${CMAKE_CURRENT_SOURCE_DIR}/clib,${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/tuples.anti"
        "-DLINE=export fn com.example.tuples.tuples_divide(%0: i64, %1: i64, %2: ptr nonnull deref(size_of (int, int))) -> ptr {"
        -P "${ANTIC_RUNNERS}/run_ir_line.cmake")

# The record of a class names each `inject` field, with `final` where the
# field has it, and an extern function that may free writes its effects
# without `nofree`. tests/dump/ir_marks.anti holds both.
add_test(NAME ir_inject_marks
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DCOMMAND=--runtime,${ANTIC_RUNTIME_DIR},${CMAKE_CURRENT_SOURCE_DIR}/dump/ir_marks.anti"
        "-DLINE=class ir_marks.Holder descriptor @ir_marks.Holder.descriptor:written base @anti_lang_Object_descriptor table @ir_marks.Holder.table:written init @ir_marks.Holder.init:written inject final alloc anti.mem.Allocator by @anti.mem.Allocator.descriptor:written inject clock anti.time.Clock by @anti.time.Clock.descriptor:written"
        -P "${ANTIC_RUNNERS}/run_ir_line.cmake")
add_test(NAME ir_effects_may_free
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DCOMMAND=--runtime,${ANTIC_RUNTIME_DIR},${CMAKE_CURRENT_SOURCE_DIR}/dump/ir_marks.anti"
        "-DLINE=extern fn anti_rt_grow(ptr, i64) -> ptr effects writes"
        -P "${ANTIC_RUNNERS}/run_ir_line.cmake")

# The Windows unwind data of unwind.anti, decoded by llvm-readobj from the
# object that llvm-mc writes.
foreach(target_triple "windows-x86_64,x86_64-pc-windows-msvc"
        "windows-arm64,aarch64-pc-windows-msvc")
    string(REPLACE "," ";" parts "${target_triple}")
    list(GET parts 0 target)
    list(GET parts 1 triple)
    add_test(NAME unwind_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DLLVM_MC=${ANTIC_LLVM_MC}"
            "-DLLVM_READOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DTARGET=${target}"
            "-DTRIPLE=${triple}"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/asm/unwind.anti"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/unwind"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/asm/unwind.${target}.unwind"
            -P "${ANTIC_RUNNERS}/run_unwind.cmake")
endforeach()

# targets.txt is the target matrix that antic --print-targets prints.
add_test(NAME print_targets
    COMMAND "${CMAKE_COMMAND}"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DCOMMAND=--print-targets"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/dump/targets.txt"
        -P "${ANTIC_RUNNERS}/run_dump.cmake")

# The LLVM text of a program of control flow alone: one target of each
# object format, a release build and two objects of one module.
antic_dump_test(llvm control_flow
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/control_flow.macos-arm64.ll"
    TARGET macos-arm64
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/control_flow.anti")
foreach(target linux-x86_64 windows-x86_64)
    antic_dump_test(llvm control_flow
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/control_flow.${target}.ll"
        TARGET ${target}
        ARGS --dev "${CMAKE_CURRENT_SOURCE_DIR}/dump/control_flow.anti")
endforeach()

# The LLVM text of calls through a function with its context, by Q1 of
# "Answers of 2026-11-07, second set": one test of the context word, and
# the select of the canonical NaN in the branch of a null context alone.
antic_dump_test(llvm closure_floats
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/closure_floats.macos-arm64.ll"
    TARGET macos-arm64
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/closure_floats.anti")

# The LLVM text of an exported function with a parameter of two words, by
# Q3 of "Answers of 2026-11-07, third set": C's callback and context in a
# slot of the frame, and the thunk that takes the canonical NaN of each
# float it passes on. By Q2 of "Answers of 2026-11-07, fourth set" the
# thunk returns the callback's result without a select.
antic_dump_test(llvm c_callback
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/c_callback.macos-arm64.ll"
    TARGET macos-arm64
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/c_callback.anti")

# main.opt is the optimized IR listing that antic prints for main.anti.
antic_dump_test(opt main
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/main.opt"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/main.anti")

# The LLVM text of programs of tests/dump, one golden per program and
# target, for the pairs of a program and a target whose machine code had a
# golden before antic wrote LLVM text.
foreach(case "main,macos-arm64" "main,macos-x86_64" "main,linux-x86_64"
        "main,linux-arm64" "main,windows-x86_64" "main,windows-arm64"
        "twice,macos-arm64" "cell,macos-arm64" "spill12,macos-arm64"
        "spill7,linux-x86_64" "sum,linux-x86_64" "sum,macos-arm64"
        "args,linux-x86_64" "args,windows-x86_64" "args,macos-arm64"
        "args,linux-arm64" "x86,linux-x86_64" "x86,linux-arm64"
        "arm64,macos-arm64" "arm64,linux-arm64"
        "floatcalls,linux-x86_64" "floatcalls,windows-x86_64"
        "floatcalls,macos-arm64" "floatcalls,windows-arm64"
        "floatcalls,linux-arm64" "floats,linux-x86_64" "floats,macos-arm64"
        "structs,linux-x86_64" "structs,windows-x86_64" "structs,macos-arm64"
        "structs,linux-arm64" "structs,windows-arm64"
        "fnptr,linux-x86_64" "fnptr,linux-arm64" "fnptr,macos-arm64"
        "loop,linux-arm64" "loop,macos-x86_64"
        "spillweight,linux-x86_64" "measure,linux-arm64"
        "strings,linux-x86_64" "strings,macos-arm64" "strings,windows-x86_64")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 source)
    list(GET parts 1 target)
    antic_dump_test(llvm ${source}
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/${source}.${target}.ll"
        TARGET ${target}
        ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/${source}.anti")
endforeach()
foreach(case "sizes,linux-x86_64" "bitfields,linux-x86_64"
        "bitfields,windows-x86_64" "letters,macos-arm64" "letters,linux-x86_64")
    string(REPLACE "," ";" parts "${case}")
    list(GET parts 0 source)
    list(GET parts 1 target)
    antic_dump_test(llvm ${source}
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/${source}.${target}.ll"
        TARGET ${target}
        ARGS "${CMAKE_CURRENT_SOURCE_DIR}/programs/${source}.anti")
endforeach()

set(DUMP "${CMAKE_CURRENT_SOURCE_DIR}/dump")
# Each case is the stage, the subject, the target or nothing, the expected
# file under tests/dump and the other arguments of antic.
foreach(case "types|symbolic||symbolic.types|${DUMP}/symbolic.anti"
        "types|symbolic_operators||symbolic_operators.types|${DUMP}/symbolic_operators.anti"
        "types|lent_optional||lent_optional.types|${DUMP}/lent_optional.anti"
        "types|generics||generics.types|${DUMP}/generics.anti"
        "types|constraints||constraints.types|${DUMP}/constraints.anti"
        "ir|header_main||header/main.ir|${DUMP}/header/main.anti"
        "ir|size_of_main||size_of/main.ir|${DUMP}/size_of/main.anti"
        "llvm|size_of_main|linux-arm64|size_of/main.linux-arm64.ll|${DUMP}/size_of/main.anti"
        "llvm|c_long_main|linux-x86_64|c_long/main.linux-x86_64.ll|${DUMP}/c_long/main.anti"
        "llvm|c_long_main|windows-x86_64|c_long/main.windows-x86_64.ll|${DUMP}/c_long/main.anti"
        "llvm|wchar_constant|macos-arm64|wchar_constant.macos-arm64.ll|${DUMP}/wchar_constant.anti"
        "llvm|wchar_constant|linux-arm64|wchar_constant.linux-arm64.ll|${DUMP}/wchar_constant.anti"
        "ir|devirt||devirt.ir|${DUMP}/devirt.anti"
        "ir|devirt_dev||devirt.dev.ir|--dev,${DUMP}/devirt.anti"
        "opt|devirt||devirt.opt|${DUMP}/devirt.anti"
        "opt|devirt_dev||devirt.dev.opt|--dev,${DUMP}/devirt.anti"
        "opt|devirt_plugin||devirt_plugin.opt|--lib,shared,--no-runtime,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/devirt_plugin.anti"
        "opt|copies_merge||copies_merge.opt|${DUMP}/copies_merge.anti"
        "opt|copies_merge_dev||copies_merge.dev.opt|--dev,${DUMP}/copies_merge.anti"
        "ir|forward||forward.ir|${DUMP}/forward.anti"
        "opt|forward||forward.opt|${DUMP}/forward.anti"
        "ir|probe||probe.ir|${CMAKE_CURRENT_SOURCE_DIR}/abi/probe.anti"
        "ir|sizes||sizes.ir|${CMAKE_CURRENT_SOURCE_DIR}/programs/sizes.anti"
        "ir|bitfields||bitfields.ir|${CMAKE_CURRENT_SOURCE_DIR}/programs/bitfields.anti"
        "opt|measure||measure.opt|${DUMP}/measure.anti"
        "llvm|scale_dev|macos-arm64|scale.dev.macos-arm64.ll|--dev,-I,${MODULES},${MODULES}/com/example/scale.anti"
        "llvm|scale_dev|windows-x86_64|scale.dev.windows-x86_64.ll|--dev,-I,${MODULES},${MODULES}/com/example/scale.anti"
        "llvm|main_dev|linux-x86_64|main.dev.linux-x86_64.ll|--dev,-I,${LIBS},${MODULES}/main.anti"
        "llvm|doubling|linux-x86_64|doubling.linux-x86_64.ll|--lib,shared,--runtime,${ANTIC_RUNTIME_DIR},-I,${CMAKE_CURRENT_SOURCE_DIR}/clib,${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/doubling.anti"
        "llvm|doubling|macos-arm64|doubling.macos-arm64.ll|--lib,shared,--runtime,${ANTIC_RUNTIME_DIR},-I,${CMAKE_CURRENT_SOURCE_DIR}/clib,${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/doubling.anti"
        "llvm|doubling|windows-arm64|doubling.windows-arm64.ll|--lib,shared,--runtime,${ANTIC_RUNTIME_DIR},-I,${CMAKE_CURRENT_SOURCE_DIR}/clib,${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/doubling.anti"
        "llvm|fatal_guard|macos-arm64|fatal_guard.dev.macos-arm64.ll|--dev,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/fatal_guard.anti"
        "llvm|effects|linux-x86_64|effects.dev.linux-x86_64.ll|--dev,--cpu,v2,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/effects.anti"
        "llvm|tables|macos-arm64|tables.macos-arm64.ll|--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/tables.anti"
        "llvm|params|macos-arm64|params.dev.macos-arm64.ll|--dev,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/params.anti"
        "llvm|arith|macos-arm64|arith.dev.macos-arm64.ll|--dev,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/arith.anti"
        "llvm|tbaa|macos-arm64|tbaa.dev.macos-arm64.ll|--dev,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/tbaa.anti"
        "llvm|init_declared|macos-arm64|init_declared.macos-arm64.ll|--lib,shared,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/init_declared.anti"
        "llvm|plugin_host_f16|macos-x86_64|plugin_host_f16.dev.macos-x86_64.ll|--dev,--cpu,v2,--runtime,${ANTIC_RUNTIME_DIR},${DUMP}/plugin_host_f16.anti")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 stage)
    list(GET parts 1 subject)
    list(GET parts 2 target)
    list(GET parts 3 expected)
    list(GET parts 4 arguments)
    string(REPLACE "," ";" arguments "${arguments}")
    set(target_argument "")
    if(NOT target STREQUAL "")
        set(target_argument TARGET ${target})
    endif()
    antic_dump_test(${stage} ${subject} "${DUMP}/${expected}"
        ${target_argument} ARGS ${arguments})
endforeach()
set_tests_properties(dump_llvm_main_dev_linux-x86_64 PROPERTIES
    FIXTURES_REQUIRED twice_antl)

# Calls through function pointers in the IR.
antic_dump_test(opt fnptr
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/fnptr.opt"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/fnptr.anti")

# String literals as globals in the IR.
antic_dump_test(opt strings
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/strings.opt"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/strings.anti")

# Aggregates in the IR.
antic_dump_test(opt structs
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/structs.opt"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/structs.anti")

# The parameter extensions of ARM64 in the IR.
antic_dump_test(opt arm64
    "${CMAKE_CURRENT_SOURCE_DIR}/dump/arm64.opt"
    ARGS "${CMAKE_CURRENT_SOURCE_DIR}/dump/arm64.anti")

# The assembly that antic -S writes for ${target}, which llvm-mc
# assembles for ${triple}, through run_asm.cmake: asm_<name>_${target}.
# OPTIONS and HOLDS are the values of the runner, separated by |.
#   antic_asm_test(<name> <source> <work> [OPTIONS <options>]
#                  [HOLDS <lines>])
function(antic_asm_test name source work)
    cmake_parse_arguments(PARSE_ARGV 3 arg "" "OPTIONS;HOLDS" "")
    set(values "")
    if(DEFINED arg_OPTIONS)
        list(APPEND values "-DOPTIONS=${arg_OPTIONS}")
    endif()
    if(DEFINED arg_HOLDS)
        list(APPEND values "-DHOLDS=${arg_HOLDS}")
    endif()
    add_test(NAME asm_${name}_${target}
        COMMAND "${CMAKE_COMMAND}"
            ${ANTIC_AND_RUNTIME}
            "-DLLVM_MC=${ANTIC_LLVM_MC}"
            "-DTARGET=${target}"
            "-DTRIPLE=${triple}"
            ${values}
            "-DSOURCE=${source}"
            "-DWORK=${work}"
            -P "${ANTIC_RUNNERS}/run_asm.cmake")
endfunction()

# Every instruction that antic writes assembles with llvm-mc.
foreach(target_triple "linux-x86_64,x86_64-unknown-linux-gnu"
        "windows-x86_64,x86_64-pc-windows-msvc"
        "macos-x86_64,x86_64-apple-macos" "linux-arm64,aarch64-unknown-linux-gnu"
        "macos-arm64,arm64-apple-macos"
        "windows-arm64,aarch64-pc-windows-msvc")
    string(REPLACE "," ";" parts "${target_triple}")
    list(GET parts 0 target)
    list(GET parts 1 triple)
    foreach(source main loop twice cell spill7 sum args x86 arm64 floatcalls
            floats structs strings fnptr)
        antic_asm_test(${source}
            "${CMAKE_CURRENT_SOURCE_DIR}/dump/${source}.anti"
            "${CMAKE_CURRENT_BINARY_DIR}/asm")
    endforeach()
    antic_asm_test(half "${CMAKE_CURRENT_SOURCE_DIR}/asm/half.anti"
        "${CMAKE_CURRENT_BINARY_DIR}/asm")
    # Sizes, C types, unions, bitfields, packed and aligned structs and
    # export, from the program and ABI tests.
    foreach(source programs/sizes programs/c_types programs/bitfields
            abi/abi_structs abi/probe)
        get_filename_component(name "${source}" NAME)
        antic_asm_test(${name}
            "${CMAKE_CURRENT_SOURCE_DIR}/${source}.anti"
            "${CMAKE_CURRENT_BINARY_DIR}/asm")
    endforeach()
    # The directives of the debug information, for the DWARF of ELF and
    # Mach-O and the CodeView of COFF.
    antic_asm_test(debug
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/structs.anti"
        "${CMAKE_CURRENT_BINARY_DIR}/asm-debug"
        OPTIONS "-g")
    # A copy of a generic in dev mode is link-once: a weak definition on
    # ELF and Mach-O and a COMDAT section on COFF.
    if(target MATCHES "^linux")
        set(once "\t.weak\tcopies_merge.pick$3c$2acopies_merge.Person$3e")
    elseif(target MATCHES "^macos")
        set(once "\t.weak_definition\t_copies_merge.pick$3c$2acopies_merge.Person$3e")
    else()
        set(once ".text,\"xr\",discard,_A12copies_merge_pick$3c$2acopies_merge.Person$3e")
    endif()
    antic_asm_test(copies
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/copies_merge.anti"
        "${CMAKE_CURRENT_BINARY_DIR}/asm-copies"
        OPTIONS "--dev"
        HOLDS "${once}")
    # The debug information names a copy as a person reads it, the DWARF
    # entry on ELF and Mach-O and the CodeView record on COFF, and the
    # symbol keeps the escaped name. Release mode inlines the copy, so the
    # build is a dev build.
    antic_asm_test(debug_copies
        "${CMAKE_CURRENT_SOURCE_DIR}/dump/copies_merge.anti"
        "${CMAKE_CURRENT_BINARY_DIR}/asm-debug-copies"
        OPTIONS "--dev|-g"
        HOLDS ".asciz\t\"copies_merge.pick<int>\"|pick$3cint$3e:")
    # A shared library for C, with the constructor section of the target.
    antic_asm_test(clib
        "${CMAKE_CURRENT_SOURCE_DIR}/clib/com/example/geo.anti"
        "${CMAKE_CURRENT_BINARY_DIR}/asm"
        OPTIONS "--lib|shared|-I|${CMAKE_CURRENT_SOURCE_DIR}/clib")
    # The calls of the runtime that convert f16 below x86-64-v3.
    if(target MATCHES "x86_64$")
        antic_asm_test(half_v1
            "${CMAKE_CURRENT_SOURCE_DIR}/asm/half.anti"
            "${CMAKE_CURRENT_BINARY_DIR}/asm-v1"
            OPTIONS "--cpu|v1")
    endif()
endforeach()

# The optimizer examples. Each NAME.anti in tests/opt has its
# IR before optimization in NAME.ir and after optimization in NAME.opt.
file(GLOB opt_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/opt/*.anti")
foreach(source ${opt_sources})
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(dir "${source}" DIRECTORY)
    antic_dump_test(ir ${name} "${dir}/${name}.ir" ARGS "${source}")
    antic_dump_test(opt ${name} "${dir}/${name}.opt" ARGS "${source}")
endforeach()

# The commands of anti.

antic_test_area(tool compiler runtime std)

add_expect_test(anti_version STATUS 0
    EXPECTED "${CMAKE_CURRENT_BINARY_DIR}/expect/anti_version"
    COMMAND "$<TARGET_FILE:anti>" --version)

add_test(NAME anti_help
    COMMAND "${CMAKE_COMMAND}" "-DCOMMAND=$<TARGET_FILE:anti>,--help"
            -DNAME=anti -P "${ANTIC_RUNNERS}/run_usage.cmake")
add_test(NAME anti_help_short
    COMMAND "${CMAKE_COMMAND}" "-DCOMMAND=$<TARGET_FILE:anti>,-h"
            -DNAME=anti -P "${ANTIC_RUNNERS}/run_usage.cmake")
# R155 of "Rules of 2026-10-13" in docs/decisions.md: `--help` of anti
# with a second word prints the usage and ends with 0.
add_test(NAME anti_help_and_a_word
    COMMAND "${CMAKE_COMMAND}" "-DCOMMAND=$<TARGET_FILE:anti>,--help,extra"
            -DNAME=anti -P "${ANTIC_RUNNERS}/run_usage.cmake")

foreach(case
        "command_unknown|bogus"
        "option_unknown|--bogus"
        "version_and_a_word|--version|extra"
        "new_without_a_name|new"
        "new_with_two_names|new|com.example.one|com.example.two"
        "new_with_an_option|new|--bogus"
        "build_option_unknown|build|--bogus"
        "build_word|build|extra"
        "build_lib_kind|build|--lib|bundled"
        "build_llvm_mc_gone|build|--llvm-mc|llvm-mc"
        "run_llvm_mc_gone|run|--llvm-mc|llvm-mc"
        "test_llvm_mc_gone|test|--llvm-mc|llvm-mc"
        "check_option_unknown|check|--bogus"
        "check_targets_value|check|--targets|some"
        "doc_option_unknown|doc|--bogus"
        "fmt_option_unknown|fmt|--bogus"
        "test_option_unknown|test|--bogus"
        "bind_without_an_input|bind"
        "bind_option_unknown|bind|--bogus|api.json"
        "bind_two_inputs|bind|api.json|other.json"
        "bind_header_and_an_input|bind|--header|api.antl|api.json"
        "symbols_without_a_command|symbols"
        "symbols_command_unknown|symbols|bogus|--conf|app.toml"
        "symbols_option_unknown|symbols|check|--conf|app.toml|--bogus"
        "symbols_inventory_without_conf|symbols|inventory"
        "symbols_inventory_with_symbols|symbols|inventory|--conf|app.toml|--symbols|symbols.zip"
        "symbols_inventory_with_a_trace|symbols|inventory|--conf|app.toml|trace.txt"
        "symbols_check_without_conf|symbols|check"
        "symbols_check_with_from|symbols|check|--conf|app.toml|--from|archives"
        "symbols_check_with_a_trace|symbols|check|--conf|app.toml|trace.txt"
        "symbols_resolve_with_from|symbols|resolve|trace.txt|--symbols|symbols.zip|--from|archives"
        "symbols_resolve_with_conf|symbols|resolve|trace.txt|--symbols|symbols.zip|--conf|app.toml"
        "symbols_resolve_without_symbols|symbols|resolve|trace.txt"
        "symbols_resolve_without_a_trace|symbols|resolve|--symbols|symbols.zip"
        "symbols_resolve_two_traces|symbols|resolve|trace.txt|other.txt|--symbols|symbols.zip"
        "sdk_without_a_command|sdk"
        "sdk_command_unknown|sdk|bogus"
        "sdk_export_option_unknown|sdk|export|--bogus"
        "sdk_import_without_a_bundle|sdk|import"
        "sdk_import_option_unknown|sdk|import|bundle.tar.xz|--bogus"
        "license_option_unknown|license|--bogus"
        "license_project_option_unknown|license|--project|--bogus"
        "license_from_twice|license|--from|app|--from|other"
        "license_from_archive_twice|license|--from-archive|a.tar.xz|--from-archive|b.tar.xz"
        "license_runtime_twice|license|--runtime|one|--runtime|two"
        "license_from_and_from_archive|license|--from|app|--from-archive|a.tar.xz"
        "license_from_archive_and_runtime|license|--from-archive|a.tar.xz|--runtime|one")
    string(REPLACE "|" ";" parts "${case}")
    list(POP_FRONT parts name)
    add_usage_test(anti ${name} ARGS ${parts})
endforeach()
# An option of anti that takes a value, as the last word. By R155 of
# "Rules of 2026-10-13" in docs/decisions.md anti writes one line that
# names the option and ends with 2, as antic does.
foreach(case
        "build|--target" "build|--cpu" "build|--lto" "build|--lib"
        "build|--profile-use" "build|--runtime" "build|--llvm-ar"
        "check|--targets" "check|--work" "check|--runtime" "check|-I"
        "doc|-o" "doc|--work" "doc|--runtime" "doc|-I"
        "test|--work" "test|--runtime" "test|-I"
        "bind|--header" "bind|--clang" "bind|-o" "bind|--runtime"
        "bind|--module" "bind|--target" "bind|-I" "bind|-D"
        "symbols|--conf" "symbols|--from" "symbols|--out" "symbols|--symbols"
        "sdk_export|--sdk" "sdk_export|-o" "sdk_import|--sysroot"
        "license|--from" "license|--from-archive" "license|--runtime")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 command)
    list(GET parts 1 option)
    string(REGEX REPLACE "^-+" "" word "${option}")
    string(REPLACE "-" "_" word "${word}")
    if(option STREQUAL "-o")
        set(word "output")
    elseif(option STREQUAL "-I")
        set(word "root")
    elseif(option STREQUAL "-D")
        set(word "define")
    endif()
    set(words ${command})
    if(command STREQUAL "symbols")
        set(words symbols inventory)
    elseif(command STREQUAL "sdk_export")
        set(words sdk export)
    elseif(command STREQUAL "sdk_import")
        set(words sdk import bundle.tar.xz)
    endif()
    set(line "anti: ${option} needs a value")
    file(WRITE
         "${CMAKE_CURRENT_BINARY_DIR}/expect/anti_option_${command}_${word}_without_a_value"
         "${line}\n")
    add_expect_test(anti_option_${command}_${word}_without_a_value STATUS 2
        EXPECTED "${CMAKE_CURRENT_BINARY_DIR}/expect/anti_option_${command}_${word}_without_a_value"
        COMMAND "$<TARGET_FILE:anti>" ${words} ${option})
endforeach()

# The `tests` and `fixtures` blocks, the runner of `anti test` and the
# proof that every other build drops both blocks.
add_test(NAME anti_test
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        ${ANTIC_AND_RUNTIME}
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test"
        -P "${ANTIC_RUNNERS}/run_anti_test.cmake")

# `anti test` in a project finds the library files of its modules without
# -I, by Q4 of "Answers of 2026-11-06, second set" in docs/decisions.md.
# The header of the runner states each case.
set(anti_test_project_cases all_dev all_release file_dev file_release
    import_changed earlier_run include_roots outside dependency_dev
    dependency_release injections links main_dev)
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    list(APPEND anti_test_project_cases unreadable_runtime)
endif()
foreach(case IN LISTS anti_test_project_cases)
    set(project "${CMAKE_CURRENT_SOURCE_DIR}/anti-test/project")
    if(case STREQUAL "injections")
        set(project "${INJECT}/project")
    endif()
    add_test(NAME anti_test_project_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DPROJECT=${project}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-project-${case}"
            "-DCASE=${case}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            -P "${ANTIC_RUNNERS}/run_anti_test_project.cmake")
endforeach()

# A second run of `anti build` and of `anti test` in each mode reuses what
# the first compiled, and compiles again what a change reaches, by Q2 of
# "Answers of 2026-11-06, fourth set" in docs/decisions.md. The case native
# links again after a change of a native library, by Q2 of "Answers of
# 2026-11-07", and the cases same_size and unreadable hold the digests the
# key keeps, by Q4 of "Answers of 2026-11-07, second set". The header of
# the runner states each case.
set(anti_reuse_cases unchanged source import option compiler native
    same_size)
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    list(APPEND anti_reuse_cases unreadable)
endif()
foreach(command build test)
    foreach(mode dev release)
        foreach(case IN LISTS anti_reuse_cases)
            add_test(NAME anti_reuse_${command}_${mode}_${case}
                COMMAND "${CMAKE_COMMAND}"
                    "-DANTI=$<TARGET_FILE:anti>"
                    "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                    "-DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}/anti-test/project"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-reuse-${command}-${mode}-${case}"
                    "-DTOOL=${command}"
                    "-DMODE=${mode}"
                    "-DCASE=${case}"
                    "-DHOST=${ANTIC_HOST_TARGET}"
                    -P "${ANTIC_RUNNERS}/run_anti_reuse.cmake")
        endforeach()
    endforeach()
endforeach()
# The key that cannot be read and the identity of an archive that the file
# of digests holds, for `anti build` in dev mode, cache.c.
foreach(case no_key other_device other_file)
    add_test(NAME anti_reuse_build_dev_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}/anti-test/project"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-reuse-build-dev-${case}"
            "-DTOOL=build"
            "-DMODE=dev"
            "-DCASE=${case}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            -P "${ANTIC_RUNNERS}/run_anti_reuse.cmake")
endforeach()
# A library file of the tests that cannot be read, for `anti test` in dev
# mode, driver_search.c.
add_test(NAME anti_reuse_test_dev_damaged
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}/anti-test/project"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-reuse-test-dev-damaged"
        "-DTOOL=test"
        "-DMODE=dev"
        "-DCASE=damaged"
        "-DHOST=${ANTIC_HOST_TARGET}"
        -P "${ANTIC_RUNNERS}/run_anti_reuse.cmake")

# The constructs of the flow area in a `tests` block and in a `fixtures`
# block, which no program of tests/matrix reaches: every build but
# `anti test` drops both blocks. docs/notes/test-matrix.md names the cells.
add_test(NAME anti_test_flow
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/flow"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-flow"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# A module whose tests call anti.raylib, which `anti test` links with
# raylib, miniaudio and the system libraries of raylib by itself.
add_test(NAME anti_test_media
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/media"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-media"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# A module that declares `main` beside its `tests` block. The runner is
# the program, and the object of the module links into it in dev mode.
add_test(NAME anti_test_program
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/program"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-program"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# A module whose last segment is `main`, the name of the function of the
# runner, T462 of docs/audit/tests-findings.md.
add_test(NAME anti_test_main_module
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/main"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-main-module"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The constructs of the values area in a `tests` block and in a `fixtures`
# block, as anti_test_flow holds those of the flow area.
add_test(NAME anti_test_values
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/values"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-values"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The constructs of the ownership area in a `tests` block and in a
# `fixtures` block, as anti_test_flow holds those of the flow area.
add_test(NAME anti_test_ownership
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/ownership"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-ownership"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The constructs of the errors area in a `tests` block and in a `fixtures`
# block, as anti_test_flow holds those of the flow area. A test takes no
# `may fail`, which error_tests_may_fail holds.
add_test(NAME anti_test_errors
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/errors"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-errors"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The constructs of the threads area in a `tests` block and in a `fixtures`
# block, as anti_test_flow holds those of the flow area. The workers stand
# at module level.
add_test(NAME anti_test_threads
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/threads"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-threads"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The constructs of the classes area in a `tests` block and in a
# `fixtures` block, as anti_test_flow holds those of the flow area. The
# classes stand at module level, since a block holds functions alone.
add_test(NAME anti_test_classes
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/classes"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-classes"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# The forms that each compile-time check of 2026-10-20 lets through, in a
# `tests` block, as anti_test_flow holds the constructs of the flow area.
# The refusals of the checks there are the cases checks_*_in_a_tests_block
# of tests/errors.
add_test(NAME anti_test_checks
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DMODULES=${CMAKE_CURRENT_SOURCE_DIR}/anti-test"
        "-DMODULE=com/example/checks"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-test-checks"
        -P "${ANTIC_RUNNERS}/run_anti_test_module.cmake")

# `anti run --memory-checks` and `anti test --memory-checks` put the report
# of each memory error through Anti's symbolizer, and the dev cache keeps
# the objects with and without the checks apart.
add_test(NAME anti_memory_checks
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks.anti"
        "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}/traps/memory_checks_tests.anti"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-memory-checks"
        "-DHOST=${ANTIC_HOST_TARGET}"
        -P "${ANTIC_RUNNERS}/run_anti_memory_checks.cmake")
set_tests_properties(anti_memory_checks PROPERTIES TIMEOUT 300
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# A Windows program of `anti build --memory-checks` has the DLL of
# AddressSanitizer beside it in dist/.
add_test(NAME anti_memory_dll
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-memory-dll"
        -P "${ANTIC_RUNNERS}/run_anti_memory_dll.cmake")
set_tests_properties(anti_memory_dll PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

# `anti build`, `anti run` and `anti new` over a two-module project: the
# dev cache, release mode, the -g rule, --target, --cpu and the lock file.
if(ANTIC_HOST_CPU STREQUAL "arm64")
    set(anti_build_cpu "armv8.0")
else()
    set(anti_build_cpu "v1")
endif()
if(ANTIC_HOST_TARGET STREQUAL "linux-x86_64")
    set(anti_build_other "macos-arm64")
else()
    set(anti_build_other "linux-x86_64")
endif()
add_test(NAME anti_build
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DOTHER=${anti_build_other}"
        "-DCPU=${anti_build_cpu}"
        "-DCHECK_PDB=${PROJECT_SOURCE_DIR}/tools/check-pdb.cmake"
        "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build"
        "-DOBJECT=${anti_object}"
        -P "${ANTIC_RUNNERS}/run_anti_build.cmake")

# The package name of the manifest reaches every compile of `anti check`,
# `anti build` in both modes, `anti test` and `anti doc`, so a module that
# uses an internal item of another module of its package passes all four.
add_test(NAME anti_internal
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-internal"
        -P "${ANTIC_RUNNERS}/run_anti_internal.cmake")

# `anti symbols` over a deployment of a release program, with a plugin
# on a macOS host. It takes the inventory, the check of present, stale
# and missing symbols and a release trace resolved into names and lines. A
# Windows program keeps its functions in the PDB, which only DbgHelp
# reads, so the test runs on the other hosts.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    if(ANTIC_HOST_OS STREQUAL "macos")
        set(anti_symbols_plugin "-DSUFFIX=.dylib")
    else()
        set(anti_symbols_plugin "-DSUFFIX=")
    endif()
    add_test(NAME anti_symbols
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            ${ANTIC_AND_RUNTIME}
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DPLUGIN=${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "${anti_symbols_plugin}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-symbols"
            -P "${ANTIC_RUNNERS}/run_anti_symbols.cmake")
endif()

# The link of the symbols archive lays an ELF program out as the release
# link does. Under LTO the debug CFI of an Anti function moved into
# .eh_frame when the runtime brought unwind tables, and every address
# after it shifted.
foreach(target linux-x86_64 linux-arm64)
    add_test(NAME symbols_layout_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-layout-${target}"
            -P "${ANTIC_RUNNERS}/run_symbols_layout.cmake")
    set_tests_properties(symbols_layout_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A frame of a release program resolves to its own function and line
# through the symbols archive, where the debug link lays that function out
# at another address. A Windows program keeps its functions in the PDB,
# which only DbgHelp reads, so the test runs on the other hosts.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME symbols_moved_frame
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-moved"
            -P "${ANTIC_RUNNERS}/run_symbols_moved.cmake")
endif()

# The same frame resolves after the build directory is gone, so a frame of
# a macOS program resolves on any machine from the DWARF of the dSYM in its
# archive, by Q1 of "Answers of 2026-11-07, sixth set". The program runs
# here, so the test runs on a macOS host.
if(ANTIC_HOST_OS STREQUAL "macos")
    add_test(NAME symbols_moved_frame_without_build
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DHOST=${ANTIC_HOST_TARGET}"
            -DCLEAN=ON
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-moved-without-build"
            -P "${ANTIC_RUNNERS}/run_symbols_moved.cmake")
    # The same with --lto none, whose object the debug map names below
    # the build directory as well, by the second answer of "Answers of
    # 2026-11-08". T213: the archive of such a program held no line.
    add_test(NAME symbols_moved_frame_without_build_lto_none
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DHOST=${ANTIC_HOST_TARGET}"
            -DCLEAN=ON -DLTO=none
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-moved-without-build-lto-none"
            -P "${ANTIC_RUNNERS}/run_symbols_moved.cmake")
endif()

# A macOS release program is the same bytes whichever directory it was
# built in, its UUID and its signature included, by Q2 of "Answers of
# 2026-11-07, sixth set".
foreach(target macos-arm64 macos-x86_64)
    add_test(NAME symbols_same_bytes_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-same-bytes-${target}"
            -P "${ANTIC_RUNNERS}/run_symbols_same_bytes.cmake")
    set_tests_properties(symbols_same_bytes_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
    # The same with --lto none, by the second answer of "Answers of
    # 2026-11-08".
    add_test(NAME symbols_same_bytes_lto_none_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DTARGET=${target}" -DLTO=none
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-same-bytes-lto-none-${target}"
            -P "${ANTIC_RUNNERS}/run_symbols_same_bytes.cmake")
    set_tests_properties(symbols_same_bytes_lto_none_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# A release program is the link of its symbols archive with the debug
# information stripped, so every section it loads holds the bytes of that
# link at the same address, on every target, by Q1 of "Answers of
# 2026-11-07, fourth set".
foreach(target IN LISTS ANTIC_TARGETS)
    add_test(NAME symbols_same_code_${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
            "-DTARGET=${target}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-same-code-${target}"
            -P "${ANTIC_RUNNERS}/run_symbols_same_code.cmake")
    set_tests_properties(symbols_same_code_${target} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# `anti symbols resolve` reads the names and the lines of a Linux program
# from its debug link, on every host, when the archive holds no map.
add_test(NAME symbols_resolve_elf
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-symbols"
        "-DTARGET=linux-arm64"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/symbols-resolve-elf"
        -P "${ANTIC_RUNNERS}/run_symbols_resolve_elf.cmake")
set_tests_properties(symbols_resolve_elf PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# `anti symbols resolve` refuses a line of a map or a trace whose number
# does not fit 64 bits. The archive is written here, so every host runs it.
add_test(NAME anti_symbols_input
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-symbols-input"
        -P "${ANTIC_RUNNERS}/run_anti_symbols_input.cmake")

# A binding names its framework with `link framework`, and `anti build`
# passes it to antic. A Mac takes the SDK from the Command Line Tools.
if(ANTIC_HOST_OS STREQUAL "macos")
    add_test(NAME anti_build_framework
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-framework"
            -P "${ANTIC_RUNNERS}/run_anti_build_framework.cmake")
endif()

# A binding names its Linux libraries with `link linux`, and `anti build`
# passes them to antic. The program that reaches them links dynamically
# against glibc, and one that does not links statically against musl.
add_test(NAME linux_modes
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/linux-modes"
        -P "${ANTIC_RUNNERS}/run_linux_modes.cmake")

# A program of musl names musl and mimalloc in its notice, and a program
# of glibc or of macOS names neither. `anti license --from` prints the
# notice and NOTICE.txt of `anti build` holds the same.
add_test(NAME license_notice
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DMUSL_VERSION=${ANTIC_MUSL_VERSION}"
        "-DMIMALLOC_VERSION=${ANTIC_MIMALLOC_VERSION}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/license-notice"
        -P "${ANTIC_RUNNERS}/run_license_notice.cmake")
set_tests_properties(license_notice PROPERTIES TIMEOUT 120
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# A program of anti.regex names PCRE2 in its notice, one of anti.raylib
# names raylib and miniaudio, and one of neither names none of them. A
# program of anti.math names musl for every target of the archive.
set(antic_notice_targets "")
foreach(target IN LISTS ANTIC_TARGETS)
    if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/${target}")
        list(APPEND antic_notice_targets "${target}")
    endif()
endforeach()
list(JOIN antic_notice_targets "," antic_notice_targets)
add_test(NAME license_notice_native
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DRAYLIB=${CMAKE_CURRENT_SOURCE_DIR}/std/raylib.anti"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DTARGETS=${antic_notice_targets}"
        "-DMUSL_VERSION=${ANTIC_MUSL_VERSION}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/license-notice-native"
        -P "${ANTIC_RUNNERS}/run_license_native.cmake")
set_tests_properties(license_notice_native PROPERTIES TIMEOUT 400)

# The four forms of `anti license` beside --from, one test each: the
# plain form over licenses/ of the runtime archive, --project over a
# project that links two packages, --project --notice and the NOTICE.txt
# of `anti build`, and --from-archive over a static archive of `--lib
# static`.
foreach(form plain project notice archive)
    set(name "license_${form}")
    if(form STREQUAL "notice")
        set(name license_project_notice)
    elseif(form STREQUAL "archive")
        set(name license_from_archive)
    endif()
    add_test(NAME ${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DFORM=${form}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DVERSION=${PROJECT_VERSION}"
            "-DMUSL_VERSION=${ANTIC_MUSL_VERSION}"
            "-DMIMALLOC_VERSION=${ANTIC_MIMALLOC_VERSION}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/license-form-${form}"
            -P "${ANTIC_RUNNERS}/run_license_forms.cmake")
    set_tests_properties(${name} PROPERTIES TIMEOUT 180
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()

# The two shapes of a dependency, the repository layout over `file://`
# and the two libraries for C.
add_test(NAME anti_build_deps
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DLLVM_AR=${ANTIC_LLVM_AR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-deps"
        -P "${ANTIC_RUNNERS}/run_anti_build_deps.cmake")
# A walk whose pick of a package changes drops the requirements of the
# old pick, and the packages only it needed. Two packages that need a
# third share it, and a lock file changed by hand is written again.
add_test(NAME anti_build_resolve
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-resolve"
        -P "${ANTIC_RUNNERS}/run_anti_build_resolve.cmake")
# A malformed index.toml and anti.lock: names, versions, module paths and
# digests that are not the grammar of their kind are refused before they
# reach a path in the cache, a comparison or the lock file.
add_test(NAME anti_build_inputs
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-inputs"
        -P "${ANTIC_RUNNERS}/run_anti_build_inputs.cmake")
# What `anti build` delivers and caches, one test per case of
# tests/runners/run_anti_build_cases.cmake, whose header names what each shows. A
# Windows library links from every host whose runtime archive holds the
# sysroot. The curl of the redirect and index cases is a shell script.
set(anti_build_cases path_target path_target_cpu lock_dropped
    cache_strip_docs cache_version cache_license cache_license_text
    cache_attribution cache_dependency cache_import_checked
    cache_import_layout lock_path_moved path_chain_mixed
    lock_package_without_a_version lock_package_without_a_name
    lock_module_without_a_digest)
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    list(APPEND anti_build_cases redirect_to_http redirect_followed
         redirect_to_loopback redirect_loop index_unchanged index_absent
         index_gone)
endif()
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/windows-x86_64")
    list(APPEND anti_build_cases windows_import_library)
endif()
foreach(case IN LISTS anti_build_cases)
    add_test(NAME anti_build_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            -DCASE=${case}
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DOTHER=${anti_build_other}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-cases/${case}"
            -P "${ANTIC_RUNNERS}/run_anti_build_cases.cmake")
endforeach()

# The messages of anti, one test per message. A table of the directory of
# its command holds the cases of each, and anti_messages.cmake those of
# `anti new`, `anti license` and `anti sdk`, which have no directory.
# antic_messages.cmake holds the messages of the driver of antic that
# stand at no position of a source, as `antic_message_<case>`.
# run_anti_messages.cmake states the form of a case and prints the names
# of a table, so a case is registered by standing in its table.
foreach(pair "anti_build|anti-build/messages.cmake"
             "anti_test|anti-test/messages.cmake"
             "anti_symbols|anti-symbols/messages.cmake"
             "anti_check|check/messages.cmake"
             "anti_fmt|fmt/messages.cmake"
             "anti_doc|doc/messages.cmake"
             "anti_bind|bind/messages.cmake"
             "anti|anti_messages.cmake"
             "antic|antic_messages.cmake")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 command)
    list(GET pair 1 table)
    # The table of antic runs antic, and every other one anti.
    set(tool anti)
    if(command STREQUAL "antic")
        set(tool antic)
    endif()
    set(table "${CMAKE_CURRENT_SOURCE_DIR}/${table}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${table}"
                 "${ANTIC_RUNNERS}/run_anti_messages.cmake")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -DLIST=ON "-DTABLE=${table}"
                -P "${ANTIC_RUNNERS}/run_anti_messages.cmake"
        RESULT_VARIABLE status
        OUTPUT_VARIABLE names
        ERROR_VARIABLE errors)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "${table} gives no names:\n${errors}")
    endif()
    string(STRIP "${names}" names)
    string(REPLACE "\n" ";" names "${names}")
    foreach(name IN LISTS names)
        # A case of fault injection runs the copy of the tool that holds
        # the seam of src/rt/fault.h, which a tree of ANTIC_FAULTS alone
        # builds. See tools/faults.cmake.
        set(case_tool ${tool})
        if(name MATCHES "^([a-z0-9_]+) fault$")
            set(name "${CMAKE_MATCH_1}")
            if(NOT ANTIC_FAULTS)
                continue()
            endif()
            set(case_tool ${tool}_faults)
        endif()
        # DESIGN: antic keeps the text of --license-text when it refuses
        # the file for a NUL byte, and LeakSanitizer reports the block. A
        # line of tests/known-failures.txt names a test that fails in
        # every tree, and this one fails under AddressSanitizer alone. The
        # case therefore runs in a tree without it, and the report
        # docs/reports/2026-10-13-tests-coverage-rest.md holds the defect.
        string(FIND "${CMAKE_C_FLAGS}" "-fsanitize=address" with_asan)
        if(command STREQUAL "antic" AND
           name STREQUAL "license_text_with_a_nul_byte" AND
           NOT with_asan EQUAL -1)
            continue()
        endif()
        add_test(NAME ${command}_message_${name}
            COMMAND "${CMAKE_COMMAND}"
                "-DANTI=$<TARGET_FILE:${case_tool}>"
                "-DTABLE=${table}"
                "-DCASE=${name}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/messages/${command}-${name}"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DHOST=${ANTIC_HOST_TARGET}"
                "-DEXE=${CMAKE_EXECUTABLE_SUFFIX}"
                "-DVERSION=${PROJECT_VERSION}"
                "-DCLANG_VERSION=${ANTI_CLANG_VERSION}"
                "-DCLANG_TAG=${ANTI_CLANG_TAG}"
                "-DCLANG_PAGE=${ANTI_CLANG_PAGE}"
                "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
                -P "${ANTIC_RUNNERS}/run_anti_messages.cmake")
    endforeach()
endforeach()

# An option of anti beside the run without it, one test per case of
# tests/runners/run_anti_options.cmake, whose header names what each shows.
# --soname writes the version of a library of macOS and of Linux and
# changes nothing of one of Windows. A Mac alone links for macOS, and the
# other two link from every host whose runtime archive holds the sysroot.
set(anti_option_cases strip_docs check_root_library check_root_source
    bind_define_name bind_define_value bind_define_shim
    bind_define_shim_name release_path
    library_root)
if(ANTIC_HOST_OS STREQUAL "macos")
    list(APPEND anti_option_cases soname_macos)
endif()
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/linux-x86_64")
    list(APPEND anti_option_cases soname_linux soname_linux_dist)
endif()
if(EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/windows-x86_64")
    list(APPEND anti_option_cases soname_windows)
endif()
# --target all links a program for each of the six targets.
set(anti_option_six ON)
foreach(target IN LISTS ANTIC_TARGETS)
    if(NOT EXISTS "${ANTIC_RUNTIME_DIR}/sysroot/${target}")
        set(anti_option_six OFF)
    endif()
endforeach()
if(anti_option_six)
    list(APPEND anti_option_cases target_all target_all_cpu targets_default
         symbols_target bind_target)
endif()
# The inventory finds a program by the notice of its file, which
# anti_symbols reads on the hosts other than Windows.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    list(APPEND anti_option_cases symbols_from)
endif()
foreach(case IN LISTS anti_option_cases)
    add_test(NAME anti_option_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DANTIC=$<TARGET_FILE:antic>"
            -DCASE=${case}
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
            "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
            "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-options/${case}"
            -P "${ANTIC_RUNNERS}/run_anti_options.cmake")
endforeach()

# A program run from dist/ and built again at once, fifteen times. Windows
# maps a program that just ran for a moment, and the copy into dist/
# failed there. A turn takes about two seconds on the Windows VM.
if(ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME anti_build_rerun
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-rerun"
            "-DTURNS=15"
            -P "${ANTIC_RUNNERS}/run_anti_build_rerun.cmake")
endif()

# A project that imports anti.raylib, with an empty manifest and no
# binding of its own, builds and runs in both modes.
add_test(NAME anti_build_raylib
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/std/raylib.anti"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/std/raylib.expected"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-raylib"
        -P "${ANTIC_RUNNERS}/run_anti_build_raylib.cmake")

# A project whose manifest is empty, or whose [package] has no `name`, is
# the package of its root module, as a program and as a library project.
# The header of tests/runners/run_anti_build_no_package.cmake names what
# each case shows. Windows makes no directory named after a device, so the
# case of one runs on the other hosts.
set(antic_no_package_cases program named version license library
    directory_space)
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    list(APPEND antic_no_package_cases directory_device)
endif()
foreach(case IN LISTS antic_no_package_cases)
    add_test(NAME anti_build_no_package_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DCASE=${case}"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-no-package-${case}"
            -P "${ANTIC_RUNNERS}/run_anti_build_no_package.cmake")
endforeach()

# A program that runs from dist/ while `anti build` builds it again. The
# build replaces it, the running program ends as it began, and the new
# program runs. Linux refuses a write into a running program.
add_test(NAME anti_build_running
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/anti-build"
        "-DHOST=${ANTIC_HOST_TARGET}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-build-running"
        -P "${ANTIC_RUNNERS}/run_anti_build_running.cmake")

# The rules of the canonical form on one file, the format stability of
# docs/tooling.md and `--check`, which writes nothing.
add_test(NAME anti_fmt
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fmt"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fmt"
        -P "${ANTIC_RUNNERS}/run_anti_fmt.cmake")
# A failed write of `anti fmt` leaves the source as it was. The limit on
# the size of a written file is a POSIX one, and Windows has none.
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    add_test(NAME anti_fmt_write
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti-fmt-write"
            -P "${ANTIC_RUNNERS}/run_anti_fmt_write.cmake")
endif()

# A block doc comment whose ` * ` gutter stands before lines that share an
# indent. One run of `anti fmt` writes the form that a second run keeps.
add_test(NAME anti_fmt_block_doc_indented_gutter
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fmt"
        "-DNAME=block_doc_indented_gutter"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fmt-block-doc-indented-gutter"
        -P "${ANTIC_RUNNERS}/run_anti_fmt.cmake")

# A source whose lines end with CRLF. Its canonical form ends every line
# with LF, the lines of its comments and of a string literal among them.
add_test(NAME anti_fmt_comments_with_crlf
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fmt"
        "-DNAME=comments_with_crlf"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fmt-comments-with-crlf"
        -P "${ANTIC_RUNNERS}/run_anti_fmt.cmake")

# A `type` alias of a function type leaves the functions after it as they
# stand. The source is in the canonical form, so fmt_canonical passes over
# it until `anti fmt` agrees: finding T025 of docs/audit/tests-findings.md.
add_expect_test(fmt_alias_of_function STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/alias_of_function.anti")

# A comment after the brace of an item body, of a block and of an
# anonymous function keeps its place on the line of the brace. The source
# is in the canonical form, and fmt_canonical passes over it until
# `anti fmt` agrees.
add_expect_test(fmt_comment_after_block_brace STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/comment_after_block_brace.anti")

# A comment between a token that a rule of the formatter reads and the
# piece after it: the `fn` of an anonymous function after `=`, the brace
# of a handler after `catch` and the `while` of a `do` block after `}`.
# The source is in the canonical form, and fmt_canonical passes over it
# until `anti fmt` agrees.
add_expect_test(fmt_comment_before_a_token_of_a_rule STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/comment_before_a_token_of_a_rule.anti")

# A line comment between the condition of an `if` and the brace of its
# block. The comment ends its line, so the brace stays on the next one.
# The source is in the canonical form, and fmt_canonical passes over it
# until `anti fmt` agrees.
add_expect_test(fmt_comment_before_block_brace STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/comment_before_block_brace.anti")

# An ordinary comment between a value and a binary operator. The source is
# in the canonical form, and fmt_canonical passes over it until `anti fmt`
# agrees: finding T174 of docs/audit/tests-findings.md.
add_expect_test(fmt_comment_before_operator STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/comment_before_operator.anti")

# A struct literal as the default value of a parameter. The source is in
# the canonical form, and fmt_canonical passes over it until `anti fmt`
# agrees: finding T178 of docs/audit/tests-findings.md.
add_expect_test(fmt_default_struct_literal STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/default_struct_literal.anti")

# A `-` word at the width of a doc comment stays at the end of its line,
# so the fill starts no item of a list. The source is in the canonical
# form, and fmt_canonical passes over it until `anti fmt` agrees.
add_expect_test(fmt_doc_dash_at_the_width STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/doc_dash_at_the_width.anti")

# A code span of a doc comment that holds two spaces keeps them, by item
# 19 of "Answers of 2026-11-19". The source is in the canonical
# form.
add_expect_test(fmt_doc_code_span_with_two_spaces STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/doc_code_span_with_two_spaces.anti")

# A comment after the `(` of a call follows it with no space, by item 20
# of "Answers of 2026-11-19". The source is in the canonical
# form.
add_expect_test(fmt_comment_after_an_open_parenthesis STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/comment_after_an_open_parenthesis.anti")

# A `#` word and a number before `.` or `)` at the width of a doc comment
# stay at the end of their line, so the fill starts no heading and no
# numbered list, by I of "Answers of 2026-11-19".
add_expect_test(fmt_doc_heading_and_number_at_the_width STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/doc_heading_and_number_at_the_width.anti")

# A line of a doc comment that starts with `|` keeps a line of its own,
# as an item of a list does, and a `|` word at the width stays at the end
# of its line, by 6 of "Answers of 2026-11-23". The source is in the
# canonical form.
add_expect_test(fmt_doc_table_rows STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/doc_table_rows.anti")

# A fence of a doc comment whose line starts with a tab, which anti doc
# and anti check read as a fence. The source is in the canonical form, and
# fmt_canonical passes over it until `anti fmt` agrees.
add_expect_test(fmt_doc_fence_after_a_tab STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/doc_fence_after_a_tab.anti")

# A field of a class body without its comma before a function of the
# body, in the canonical form: finding T293 of
# docs/audit/tests-findings.md.
add_expect_test(fmt_field_without_comma_before_function STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/field_without_comma_before_function.anti")

# A handler of more than one statement inside the parentheses of a
# condition, in the canonical form: finding T190 of
# docs/audit/tests-findings.md.
add_expect_test(fmt_handler_in_parentheses STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/handler_in_parentheses.anti")

# A handler on one line in the condition of an `if`, without parentheses.
# The statement after the `if` keeps its indent. The source is in the
# canonical form, and fmt_canonical passes over it until `anti fmt`
# agrees.
add_expect_test(fmt_inline_handler_in_a_condition STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/inline_handler_in_a_condition.anti")

# A struct literal inside the parentheses of a condition. The parentheses
# stay, since without them the `{` of the literal opens the block. The
# source is in the canonical form, and fmt_canonical passes over it until
# `anti fmt` agrees.
add_expect_test(fmt_struct_literal_in_a_condition STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/struct_literal_in_a_condition.anti")

# What ends a value and what opens a type, in the canonical form: a char,
# a bytes literal, a pattern literal, `none` and `here` before an operator,
# a field after `?.` and `::`, anonymous functions after `[`, `yield`, `=>`
# and `??`, lists of types inside angle brackets and block doc comments.
add_expect_test(fmt_value_ends STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/value_ends.anti")

# A type argument in an expression whose array type has a length of more
# than one token. The source is in the canonical form, and fmt_canonical
# passes over it until `anti fmt` agrees: finding T453 of
# docs/audit/tests-findings.md.
add_expect_test(fmt_array_length_in_a_type_argument STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/array_length_in_a_type_argument.anti")

# The type `??int` in a declaration and in a type argument of an
# expression. The source is in the canonical form, and fmt_canonical
# passes over it until `anti fmt` agrees: finding T454 of
# docs/audit/tests-findings.md.
add_expect_test(fmt_optional_of_an_optional STATUS 0
    PATTERN "^$"
    COMMAND "$<TARGET_FILE:anti>" fmt --check
            "${CMAKE_CURRENT_SOURCE_DIR}/fmt/optional_of_an_optional.anti")

# Every source of the standard library and of the tests stands in the
# canonical form, so that `anti fmt` over the checkout writes nothing.
add_test(NAME fmt_canonical
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DSTD=${CMAKE_SOURCE_DIR}/src/std"
        "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_fmt_canonical.cmake")
# run_fmt_canonical.cmake fails for an anti that ends by a signal and
# prints nothing.
add_test(NAME fmt_canonical_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_fmt_canonical.cmake"
        "-DSTD=${CMAKE_SOURCE_DIR}/src/std"
        "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/fmt-canonical-runner"
        -P "${ANTIC_RUNNERS}/run_fmt_canonical_self.cmake")
set_tests_properties(fmt_canonical_runner PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# Every class of `anti check`: the front end on every source of a project,
# the `anti` blocks of the doc comments, the doc warnings and the formatting
# rules.
add_test(NAME anti_check
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DPROJECTS=${CMAKE_CURRENT_SOURCE_DIR}/check"
        "-DSTD=${CMAKE_SOURCE_DIR}/src/std"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check"
        -P "${ANTIC_RUNNERS}/run_anti_check.cmake")

# The documentation generator: the pages of the fixture, the doc
# equivalence of docs/tooling.md, the two forms and the two options that
# need the source.
add_executable(antl_rename doc/antl_rename.c)
target_link_libraries(antl_rename PRIVATE antic_core)
add_test(NAME anti_doc
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DRENAME=$<TARGET_FILE:antl_rename>"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/doc"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/doc"
        -P "${ANTIC_RUNNERS}/run_anti_doc.cmake")

# The page of a module that holds one item per form the fixture above
# lacks: the constants of each kind, the modifiers of a struct and of a
# class, the fields of a class and the signatures of a function. Its doc
# text holds the names anti doc links and the ones it leaves as text. The
# user docs are HTML, and --private shows the fields that are not `pub`.
foreach(pair "html||com.example.forms.html|forms.expected.html"
             "private|--markdown\\|--private|com.example.forms.md|forms.private.expected.md")
    string(REPLACE "\\|" "!" pair "${pair}")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 case)
    list(GET pair 1 options)
    list(GET pair 2 page)
    list(GET pair 3 expected)
    string(REPLACE "!" "|" options "${options}")
    add_test(NAME anti_doc_forms_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/doc/src"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/doc/src/com/example/forms.anti|${CMAKE_CURRENT_SOURCE_DIR}/doc/src/com/example/limits.anti"
            "-DPAGE=${page}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/doc/${expected}"
            "-DOPTIONS=${options}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/doc-forms-${case}"
            -P "${ANTIC_RUNNERS}/run_anti_doc_page.cmake")
endforeach()

# The pages of two modules of doc text. prose holds the forms of the doc
# subset that no other page holds: an item of a list in two lines, an
# empty code span, a bracket that starts no link, a link whose scheme
# stands in capitals, a link to a page beside this one and a code block
# that never closes. It holds the links that a page writes as links or
# leaves as text by their targets, a line that starts with `-` and is no
# item, and code spans that are no names. Its developer's page in Markdown holds the note of the
# module and the note of an item. wrapped holds a link that anti fmt
# breaks after a word of its text. operators holds two `operator fn eq`
# that share their name, each headed by its name and its type. marks has
# no doc text of its module, so the index names it alone, and its item
# names an item of an import by the full path of the module, holds a line
# that starts with a tab and a link with a DEL byte, and ends in an empty
# line, which the Markdown page keeps. cut holds a code span that anti fmt
# cuts over two lines in the first paragraph of the module, which the
# index renders as the page of the module does. fenced holds a fence on
# the line after the first paragraph of the module, which ends the
# paragraph of the index as it ends the one of the page, and listed an
# item of a list there, which ends it as well. signs holds an enum with a
# value below zero, T409 of docs/audit/tests-findings.md. floats holds a
# constant of more digits than six and huge one that printf writes with
# an exponent, T410. single holds a singleton class, T411. foreign holds
# types that other modules declare, which the source spells with the last
# segment of an import, with its alias and bare under a direct import,
# T412, in the user docs and with --private. Its three classes name a
# base that way, by the second set of the answers of 2026-11-23. sides holds the forms that no other page holds: a
# name of a type that is no copy, a function that may fail and gives
# nothing, a function of C that takes a function, the float constants of
# the forms of float_literal, a base of `anti.lang` other than the root,
# and the functions of a synchronized class that run under its lock and
# those that do not. fields holds the four marks of a field that a page
# writes, by 2 of the answers of 2026-11-23.
foreach(pair "prose_html||prose|com.example.prose.html|prose.expected.html"
             "prose_dev|--markdown\\|--dev|prose|com.example.prose.md|prose.dev.expected.md"
             "wrapped_link||wrapped|com.example.wrapped.html|wrapped.expected.html"
             "operators_html||operators|com.example.operators.html|operators.expected.html"
             "operators_private|--markdown\\|--private|operators|com.example.operators.md|operators.private.expected.md"
             "marks_html||marks|com.example.marks.html|marks.expected.html"
             "marks_markdown|--markdown|marks|com.example.marks.md|marks.expected.md"
             "marks_index||marks|index.html|marks.index.expected.html"
             "cut_index||cut|index.html|cut.index.expected.html"
             "fenced_index||fenced|index.html|fenced.index.expected.html"
             "listed_index||listed|index.html|listed.index.expected.html"
             "signs_markdown|--markdown|signs|com.example.signs.md|signs.expected.md"
             "floats_markdown|--markdown|floats|com.example.floats.md|floats.expected.md"
             "huge_markdown|--markdown|huge|com.example.huge.md|huge.expected.md"
             "single_markdown|--markdown|single|com.example.single.md|single.expected.md"
             "foreign_markdown|--markdown|foreign|com.example.foreign.md|foreign.expected.md"
             "foreign_private|--markdown\\|--private|foreign|com.example.foreign.md|foreign.private.expected.md"
             "sides_markdown|--markdown|sides|com.example.sides.md|sides.expected.md"
             "fields_markdown|--markdown|fields|com.example.fields.md|fields.expected.md"
             "sides_private|--markdown\\|--private|sides|com.example.sides.md|sides.private.expected.md")
    string(REPLACE "\\|" "!" pair "${pair}")
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 case)
    list(GET pair 1 options)
    list(GET pair 2 module)
    list(GET pair 3 page)
    list(GET pair 4 expected)
    string(REPLACE "!" "|" options "${options}")
    # The code block of prose never closes, which R179 of "Rules of
    # 2026-10-13" warns of.
    set(warning "")
    if(module STREQUAL "prose")
        set(warning "-DWARNING=the doc comment of `add` holds a fence that nothing closes")
    endif()
    add_test(NAME anti_doc_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/doc/src"
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/doc/src/com/example/${module}.anti"
            ${warning}
            "-DPAGE=${page}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/doc/${expected}"
            "-DOPTIONS=${options}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/doc-${case}"
            -P "${ANTIC_RUNNERS}/run_anti_doc_page.cmake")
endforeach()

# anti bind --header writes the header that antic --lib writes for the
# same module, from the library file alone. raylib_shipped compares the
# probes of C and of anti.raylib of the runtime archive. The other cases bind
# tests/bind/layout.h and raymath through clang and a part of
# raylib_api.json, and check the refusals. headers binds two headers of
# tests/bind into one module. forms binds tests/bind/forms.h
# and values the macros of tests/bind/values.h. functions binds the
# functions of tests/bind/functions.h, and huge_enum and nested_enum each
# bind a header of one enum. api_parts, api_callbacks, api_literals,
# api_types, api_words, api_aliases, api_docs, api_spellings,
# api_many_params and api_binary_length each bind a description of
# tests/bind in the format of rlparser, and miniaudio one whose module
# names a bundled library. words binds the names of tests/bind/words.h that are
# words of Anti, unsigned_bitfield the bitfield of tests/bind/bits.h and
# fixed_enum the enums of tests/bind/fixed.h.
# api_typedef_chain and clang_typedef_chain each bind a chain of aliases
# that names every link three times. clang_of_the_tree runs a copy of anti in a tree whose deps/clang is the
# pinned clang, with no clang on PATH, and clang_of_the_tree_relative runs
# it by a relative path from a directory below its own. enum_declared_first
# binds an enum declared before its definition, shift_types the type of a
# shift, cast_types the casts to a typedef and struct_literal_ranges the
# elements of a compound literal outside the range of their fields.
# clang_sides, macro_sides, ast_sides and ast_refusals reach the sides of
# the conditions of the reader of a header and of the evaluator.
# probe_anonymous_member compares the probes of a record that holds an
# anonymous member of C11, and unnamed_bitfield those of a record with an
# unnamed bitfield. write_sides reaches the sides of the writer of a
# module and of its probes.
set(anti_bind_cc ${ANTIC_TEST_CC})
if(ANTIC_HOST_OS STREQUAL "macos")
    list(APPEND anti_bind_cc -mmacosx-version-min=11.0)
endif()
set(anti_bind_cases header clang headers escaped_path raymath raylib
    raylib_shipped api
    api_malformed clang_malformed forms values functions huge_enum
    nested_enum api_parts api_callbacks api_literals api_types
    api_words words unsigned_bitfield fixed_enum api_typedef_chain
    clang_of_the_tree clang_of_the_tree_relative api_aliases miniaudio
    api_alias_chain_long api_docs enum_declared_first shift_types cast_types
    struct_literal_ranges clang_sides macro_sides tag_beside_function
    probe_anonymous_member unnamed_bitfield write_sides api_spellings
    api_many_params api_binary_length)
if(NOT ANTIC_HOST_OS STREQUAL "windows")
    # The cases refusals, ast_malformed, clang_typedef_chain, ast_sides and
    # ast_refusals stand a shell script in for clang.
    list(APPEND anti_bind_cases refusals ast_malformed clang_typedef_chain
         ast_sides ast_refusals)
endif()
# The headers and the definitions under which the build binds anti.raylib,
# from src/native/raylib-source.cmake.
list(JOIN ANTIC_RAYLIB_BIND_HEADERS "," anti_bind_raylib_headers)
list(JOIN ANTIC_RAYLIB_BIND_DEFINES "," anti_bind_raylib_defines)
foreach(case IN LISTS anti_bind_cases)
    add_test(NAME anti_bind_${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DANTI=$<TARGET_FILE:anti>"
            ${ANTIC_AND_RUNTIME}
            "-DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/clib"
            "-DHEADERS=${CMAKE_CURRENT_SOURCE_DIR}/clib/headers"
            "-DBIND=${CMAKE_CURRENT_SOURCE_DIR}/bind"
            "-DABI=${CMAKE_CURRENT_SOURCE_DIR}/abi"
            "-DRAYLIB=${ANTIC_RAYLIB_SOURCE}"
            "-DRAYLIB_HEADERS=${anti_bind_raylib_headers}"
            "-DRAYLIB_DEFINES=${anti_bind_raylib_defines}"
            "-DCC=${anti_bind_cc}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
            "-DCLANG_VERSION=${ANTI_CLANG_VERSION}"
            "-DCLANG_TAG=${ANTI_CLANG_TAG}"
            "-DCLANG_PAGE=${ANTI_CLANG_PAGE}"
            "-DHOST=${ANTIC_HOST_TARGET}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/bind-${case}"
            -DCASE=${case}
            -P "${ANTIC_RUNNERS}/run_anti_bind.cmake")
endforeach()

add_test(NAME anti_sdk
    COMMAND "${CMAKE_COMMAND}" "-DANTI=$<TARGET_FILE:anti>"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/anti_sdk"
            -P "${ANTIC_RUNNERS}/run_anti_sdk.cmake")

# `anti build` and `anti run` pass --lto to the one antic call of release
# mode, so the option needs --release and a program.
add_expect_test(anti_lto_word STATUS 2
    PATTERN "^anti: --lto takes full, thin or none, not fast"
    COMMAND $<TARGET_FILE:anti> build --release --lto fast)
add_expect_test(anti_lto_dev STATUS 2
    PATTERN "^anti: --lto builds a program with --release, without --lib"
    COMMAND $<TARGET_FILE:anti> run --lto none)
add_expect_test(anti_lto_library STATUS 2
    PATTERN "^anti: --lto builds a program with --release, without --lib"
    COMMAND $<TARGET_FILE:anti> build --release --lto full --lib static)

# The runtime archive, the pins, the packages and the release.

antic_test_area(runtime std)

# The runtime archive holds the licence text of every component.
add_expect_test(runtime_licenses STATUS 0
    PATTERN "^BSD Zero Clause License"
    COMMAND "${CMAKE_COMMAND}" -E cat "${ANTIC_RUNTIME_DIR}/licenses/anti_rt.txt")
# Beside the texts, licenses/sources.txt records the upstream source of
# every pinned component: name, version and the URL of the exact source
# package, written from the pins.
add_test(NAME runtime_sources
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DSOURCES=${ANTIC_RUNTIME_DIR}/licenses/sources.txt"
            -P "${ANTIC_RUNNERS}/run_upstream_sources.cmake")

# The runtime keeps the frame record of every function that calls another
# on Linux and macOS, so a trace walks through its frames.
add_test(NAME runtime_frames
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/runtime-frames.txt"
        -P "${ANTIC_RUNNERS}/run_runtime_frames.cmake")
set_tests_properties(runtime_frames PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

# The runtime of linux-arm64 is the same on every host: neither its
# objects nor its bitcode take the outline atomics that the GCC of a Linux
# host brought.
add_test(NAME runtime_hosts
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DLLVM_AR=${ANTIC_LLVM_AR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/runtime-hosts"
        -P "${ANTIC_RUNNERS}/run_runtime_hosts.cmake")
set_tests_properties(runtime_hosts PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

# The native libraries of linux-arm64 call no outline atomics on any host.
add_test(NAME native_hosts
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/native-hosts.txt"
        -P "${ANTIC_RUNNERS}/run_native_hosts.cmake")
set_tests_properties(native_hosts PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

# Every function of a native library of Linux that calls another keeps
# its frame record, as the runtime does.
add_test(NAME native_frames
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/native-frames.txt"
        -P "${ANTIC_RUNNERS}/run_native_frames.cmake")
set_tests_properties(native_frames PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

antic_test_area(packaging)

# bin/ of the runtime archive is built by the root CMakeLists.txt from
# the directory of the pinned LLVM tools, and by no file of tests/.
add_test(NAME llvm_tools_root
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_llvm_tools_root.cmake")

# The copy into bin/ of the runtime archive takes every tool of the list,
# refuses a directory that lacks one and leaves out the tools no package
# carries.
add_test(NAME llvm_tools_copy
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-tools-copy"
        -P "${ANTIC_RUNNERS}/run_llvm_tools_copy.cmake")

# The triple of the C of a target stands in tools/target-compile.cmake
# alone.
add_test(NAME target_triples
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_target_triples.cmake")

# The link of a Linux program of a release stands in
# tools/host-compile.cmake alone.
add_test(NAME linux_link_recipe
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_linux_link_recipe.cmake")

# The LLVM tools in bin/ of the runtime archive, which the target
# llvm_tools of the root CMakeLists.txt copies there, are those of LLVM
# tools/llvm-version. The directory holds no llvm-cov, which toolchain_pin
# refuses there.
add_test(NAME toolchain_pin
    COMMAND "${CMAKE_COMMAND}" "-DLLVM_BIN=${ANTIC_RUNTIME_DIR}/bin"
        -DRUNTIME_ARCHIVE=ON
        -P "${PROJECT_SOURCE_DIR}/tools/check-llvm.cmake")

# Every tool a build of this tree runs comes from the pinned release, and
# antic and anti were linked by the pinned lld. A reader's build takes the
# tools of the machine on purpose.
if(NOT ANTIC_SYSTEM_COMPILER)
    add_test(NAME pinned_tools
        COMMAND "${CMAKE_COMMAND}"
            "-DCHECK=${PROJECT_SOURCE_DIR}/tools/pinned-tools.cmake"
            "-DCACHE=${CMAKE_BINARY_DIR}/CMakeCache.txt"
            "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
            "-DLLVM_DIR=${ANTIC_LLVM_DIR}"
            "-DOS=${ANTIC_HOST_OS}"
            "-DPROGRAMS=$<TARGET_FILE:antic>,$<TARGET_FILE:anti>"
            -P "${ANTIC_RUNNERS}/run_pinned_tools.cmake")

    # antic and anti compile for every Linux and Windows host with the
    # options of a package and the warning set.
    foreach(host linux-x86_64 linux-arm64 windows-x86_64 windows-arm64)
        add_test(NAME host_sources_${host}
            COMMAND "${CMAKE_COMMAND}"
                "-DROOT=${PROJECT_SOURCE_DIR}"
                "-DHOST=${host}"
                "-DCLANG=${CMAKE_C_COMPILER}"
                "-DSYSROOT=${ANTIC_SYSROOT_DIR}"
                "-DPCRE2_INCLUDE=${ANTIC_PCRE2_INCLUDE}"
                "-DVERSION=${PROJECT_VERSION}"
                -P "${ANTIC_RUNNERS}/run_host_sources.cmake")
    endforeach()
endif()

if(ANTIC_HOST_TARGET STREQUAL "windows-arm64")
    set_tests_properties(program_abi_ctypes_memory_checks PROPERTIES
        DISABLED TRUE)
endif()

# A user receives these files. None of them may name a directory of the
# machine that built it.
# An ordinary build maps its paths away with -ffile-prefix-map. A
# sanitizer writes the path of the module into its own metadata, which no
# flag maps, so the test runs on a build without one.
string(FIND "${CMAKE_C_FLAGS}" "-fsanitize" antic_sanitized)
if(antic_sanitized EQUAL -1)
    add_test(NAME no_paths
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DANTIC=$<TARGET_FILE:antic>"
                "-DREADOBJ=${ANTIC_RUNTIME_READOBJ}"
                -P "${ANTIC_RUNNERS}/run_no_paths.cmake")
endif()

# antic, anti and the runtime of runtime/, which a package carries, hold
# no seam of fault injection, and in a tree of ANTIC_FAULTS the copies of
# tools/faults.cmake hold it. See src/rt/fault.h.
set(faults_copies "")
if(ANTIC_FAULTS)
    antic_static_library(faults_library anti_rt "${ANTIC_HOST_TARGET}")
    string(JOIN "/" faults_library "${ANTIC_FAULTS_RUNTIME_DIR}/lib"
           "${ANTIC_HOST_TARGET}" "${ANTIC_CPU_LEVEL_${ANTIC_HOST_TARGET}}"
           "${faults_library}")
    string(JOIN "," faults_copies "-DWITH=$<TARGET_FILE:antic_faults>"
           "$<TARGET_FILE:anti_faults>" "${faults_library}")
endif()
add_test(NAME faults_not_shipped
    COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAMS=$<TARGET_FILE:antic>,$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            ${faults_copies}
            -P "${ANTIC_RUNNERS}/run_faults_not_shipped.cmake")

# A malformed value of ANTI_FAULT ends the process with status 125 and the
# reason, at the first call of a seam, here the open of the source that
# antic_faults reads. A case names the value and the reason.
if(ANTIC_FAULTS)
    foreach(case "no_entry|open|an entry is not <kind>:<n>:<error>"
            "no_kind|nope:1:EIO|an entry names no kind of fault\\.h"
            "count_zero|open:0:EIO|an entry counts from 1"
            "count_long|open:1234567890:EIO|an entry counts from 1"
            "count_text|open:1x:EIO|an entry counts from 1"
            "count_empty|open::EIO|an entry counts from 1"
            "count_below_digits|open:1-:EIO|an entry counts from 1"
            "no_error|open:1:ENOPE|an entry names no error of fault\\.c")
        string(REPLACE "|" ";" parts "${case}")
        list(GET parts 0 name)
        list(GET parts 1 value)
        list(GET parts 2 reason)
        add_expect_test(faults_variable_${name} STATUS 125
            COMMAND "${CMAKE_COMMAND}" -E env "ANTI_FAULT=${value}"
                    $<TARGET_FILE:antic_faults> nowhere.anti
            PATTERN "^ANTI_FAULT=${value}: ${reason}")
    endforeach()
    # An empty variable names no fault, so antic_faults runs as antic.
    add_expect_test(faults_variable_empty STATUS 1
        COMMAND "${CMAKE_COMMAND}" -E env "ANTI_FAULT="
                $<TARGET_FILE:antic_faults> --front-end nowhere.anti
        PATTERN "^antic: cannot open nowhere\\.anti")
    # Nine entries, one more than the variable holds. A command line holds
    # no `,`, so the value stands in the environment of the test.
    add_expect_test(faults_variable_nine_entries STATUS 125
        COMMAND $<TARGET_FILE:antic_faults> nowhere.anti
        PATTERN "^ANTI_FAULT=open:1:EIO[^ ]*open:9:EIO: more than 8 entries")
    set_tests_properties(faults_variable_nine_entries PROPERTIES ENVIRONMENT
        "ANTI_FAULT=open:1:EIO,open:2:EIO,open:3:EIO,open:4:EIO,open:5:EIO,open:6:EIO,open:7:EIO,open:8:EIO,open:9:EIO")
endif()

antic_test_area(packaging)
add_test(NAME release_pins
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_release_pins.cmake")
add_test(NAME pinned_compiler
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DCACHE=${CMAKE_BINARY_DIR}/CMakeCache.txt"
            -P "${ANTIC_RUNNERS}/run_pinned_compiler.cmake")

add_test(NAME release_key
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_release_key.cmake")
# The permissions of the text step 9 publishes on anti-lang.com.
add_test(NAME release_site
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_release_site.cmake")
# The Windows sysroot of mingw-w64: the headers, the import libraries
# that llvm-dlltool writes from the .def files for the processor of each
# target, the builtins of the pinned clang and the licence, laid out from
# a stand-in source release by the pinned clang and the pinned llvm-ar.
if(NOT ANTIC_SYSTEM_COMPILER)
    add_test(NAME windows_sysroot
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/windows_sysroot"
                "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
                "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
                -P "${ANTIC_RUNNERS}/run_windows_sysroot.cmake")
endif()

# The configure of a fresh checkout installs the sysroots and raylib from
# their archives, as decision 3 of "Decisions of 2026-10-11" asks.
if(NOT ANTIC_SYSTEM_COMPILER)
    add_test(NAME first_build
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DTREE=${CMAKE_BINARY_DIR}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/first_build"
                "-DGENERATOR=${CMAKE_GENERATOR}"
                -P "${ANTIC_RUNNERS}/run_first_build.cmake")
endif()

# A configure leaves the names of lld alone while the suite runs them.
add_test(NAME llvm_names
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DLLVM=${ANTIC_LLVM_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/llvm-names"
            -P "${ANTIC_RUNNERS}/run_llvm_names.cmake")

# llvm-cov and llvm-mc stay out of every directory the packer copies into
# a package, no_llvm_cov_packed and no_llvm_mc_packed.
foreach(tool llvm-cov llvm-mc)
    string(REPLACE "-" "_" word "${tool}")
    add_test(NAME no_${word}_packed
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DTOOL=${tool}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/no-${tool}-packed"
                -P "${ANTIC_RUNNERS}/run_no_tool_packed.cmake")
endforeach()

# The report of the coverage measurement: tools/coverage-report.cmake
# merges the profiles of two runs of a small program and writes the
# summary and the annotated sources of the three directories it measures.
# The program takes the flags of tools/coverage.cmake, as a coverage tree
# gives them to antic.
# DESIGN: the test stands on a Mac alone. The measurement runs on the
# development Mac, and the script that links a program of the host here,
# as release_dry_run does, names the Apple SDK.
if(ANTIC_HOST_OS STREQUAL "macos")
    set(coverage_work "${CMAKE_CURRENT_BINARY_DIR}/coverage-report")
    antic_coverage_compile_flags(coverage_flags "${coverage_work}/root")
    add_test(NAME coverage_report
        COMMAND "${CMAKE_COMMAND}"
                "-DCC=${CMAKE_C_COMPILER}"
                "-DSDK=${ANTIC_MACOS_SDK}"
                "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
                "-DCOMPILE_FLAGS=${coverage_flags}"
                "-DLINK_FLAGS=${ANTIC_COVERAGE_LINK_FLAGS}"
                "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                "-DSCRIPT=${CMAKE_SOURCE_DIR}/tools/coverage-report.cmake"
                "-DWORK=${coverage_work}"
                -P "${ANTIC_RUNNERS}/run_coverage_report.cmake")
endif()

antic_test_area(packaging)

# A Linux program of a release names no glibc symbol above the pinned
# 2.35, which tools/pack-anti.cmake reads before it writes a package
add_test(NAME linux_libc
    COMMAND "${CMAKE_COMMAND}"
        "-DCLANG=${CMAKE_C_COMPILER}"
        "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
        "-DSYSROOT=${ANTIC_SYSROOT_DIR}"
        "-DCHECK=${CMAKE_SOURCE_DIR}/tools/check-libc.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/linux-libc"
        -P "${ANTIC_RUNNERS}/run_linux_libc.cmake")
set_tests_properties(linux_libc PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")
add_executable(raw_bytes_c raw/raw_bytes.c)
add_test(NAME raw_output
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            ${ANTIC_AND_RUNTIME}
            "-DC_PROGRAM=$<TARGET_FILE:raw_bytes_c>"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/raw"
            -P "${ANTIC_RUNNERS}/run_raw_output.cmake")

add_test(NAME macos_sysroot
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/macos_sysroot"
            -P "${ANTIC_RUNNERS}/run_macos_sysroot.cmake")
add_test(NAME glibc_sysroot
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/glibc_sysroot"
            "-DLLVM_AR=${ANTIC_LLVM_AR}"
            -P "${ANTIC_RUNNERS}/run_glibc_sysroot.cmake")
add_test(NAME sysroot_links
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/sysroot_links"
            -P "${ANTIC_RUNNERS}/run_sysroot_links.cmake")
# The package of this host, packed from the antic of this build. It needs
# the sysroots of every target, which every package carries.
# package_pack packs and unpacks it in package/, the tests package_* read
# it there, each in a directory of its own, and package_clean removes it.
set(package_missing "")
foreach(dir IN LISTS ANTIC_TARGETS ITEMS licenses)
    if(NOT EXISTS "${ANTIC_SYSROOT_DIR}/${dir}")
        list(APPEND package_missing "${dir}")
    endif()
endforeach()
set(package_dir "${CMAKE_CURRENT_BINARY_DIR}/package")
if(package_missing)
    # Fail rather than skip, so a missing sysroot cannot pass unnoticed.
    list(JOIN package_missing " " package_missing)
    add_test(NAME package_pack
        COMMAND "${CMAKE_COMMAND}" -E echo
            "sysroots not found in ${ANTIC_SYSROOT_DIR}: ${package_missing}: run tools/get-sysroot.cmake")
    set_tests_properties(package_pack PROPERTIES
        FAIL_REGULAR_EXPRESSION "sysroots not found")
else()
    add_test(NAME package_pack
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DANTIC=$<TARGET_FILE:antic>" "-DANTI=$<TARGET_FILE:anti>"
                "-DHOST=${ANTIC_HOST_TARGET}"
                "-DSYSROOT=${ANTIC_SYSROOT_DIR}" "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                "-DCLANG=${CMAKE_C_COMPILER}"
                "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                "-DWORK=${package_dir}"
                -P "${ANTIC_RUNNERS}/run_package.cmake")
    # PERF DECISION: the package carries the LLVM tools, and xz compresses
    # its 530 MB of them in about three minutes. ctest runs the tests of
    # a fresh tree in the order of their declaration, which put this one
    # last and alone at the end of the suite. The cost puts it first, so
    # the rest of the suite runs beside it.
    set_tests_properties(package_pack PROPERTIES COST 300
        FIXTURES_SETUP package)
    add_test(NAME package_clean
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${package_dir}")
    set_tests_properties(package_clean PROPERTIES FIXTURES_CLEANUP package)
    # package_<part> runs run_package_<part>.cmake over the package, with
    # the values of the cache that the part names after its name.
    function(antic_package_test part)
        set(values "")
        foreach(value IN LISTS ARGN)
            if(value STREQUAL "ANTIC")
                list(APPEND values "-DANTIC=$<TARGET_FILE:antic>")
            elseif(value STREQUAL "ANTI")
                list(APPEND values "-DANTI=$<TARGET_FILE:anti>")
            elseif(value STREQUAL "RUNTIME")
                list(APPEND values "-DRUNTIME=${ANTIC_RUNTIME_DIR}")
            elseif(value STREQUAL "CLANG")
                list(APPEND values "-DCLANG=${CMAKE_C_COMPILER}")
            elseif(value STREQUAL "LLVM_BIN")
                list(APPEND values "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin")
            elseif(value STREQUAL "RAYLIB")
                list(APPEND values "-DRAYLIB=${ANTIC_RAYLIB_SOURCE}")
            else()
                message(FATAL_ERROR "antic_package_test names no value ${value}")
            endif()
        endforeach()
        add_test(NAME package_${part}
            COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                    "-DHOST=${ANTIC_HOST_TARGET}" ${values}
                    "-DPACKAGE=${package_dir}"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/package-${part}"
                    -P "${ANTIC_RUNNERS}/run_package_${part}.cmake")
        set_tests_properties(package_${part} PROPERTIES
            FIXTURES_REQUIRED package)
    endfunction()
    antic_package_test(keys)
    antic_package_test(contents RUNTIME)
    antic_package_test(version)
    antic_package_test(bind ANTI RUNTIME CLANG RAYLIB)
    antic_package_test(targets)
    antic_package_test(license)
    antic_package_test(glibc)
    antic_package_test(build)
    antic_package_test(offline)
    # The record of the upstream sources travels beside the licence texts,
    # with a line for glibc and one for the kernel headers whose URL names
    # the version of tools/sysroot-pins.
    add_test(NAME package_sources
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DSOURCES=${package_dir}/unpacked/anti/licenses/sources.txt"
                -P "${ANTIC_RUNNERS}/run_upstream_sources.cmake")
    set_tests_properties(package_sources PROPERTIES FIXTURES_REQUIRED package)
    # A host that is not Linux packs linux-arm64 as well. It packs a
    # package of its own beside package_pack, which xz takes two minutes
    # for, so its cost starts it early too.
    if(NOT ANTIC_HOST_OS STREQUAL "linux")
        add_test(NAME package_cross
            COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                    "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
                    "-DSYSROOT=${ANTIC_SYSROOT_DIR}"
                    "-DCLANG=${CMAKE_C_COMPILER}"
                    "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/package-cross"
                    -P "${ANTIC_RUNNERS}/run_package_cross.cmake")
        set_tests_properties(package_cross PROPERTIES COST 120)
    endif()
    # The packer refuses a build with the compiler of the machine, before
    # it packs anything.
    add_test(NAME package_system_compiler
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DANTIC=$<TARGET_FILE:antic>" "-DHOST=${ANTIC_HOST_TARGET}"
                "-DSYSROOT=${ANTIC_SYSROOT_DIR}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/package-system-compiler"
                -P "${ANTIC_RUNNERS}/run_package_system_compiler.cmake")
endif()
add_test(NAME package_sdk_pin
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_package_sdk_pin.cmake")
# The release script names the directory of the raylib download, never the
# version of the pin.
add_test(NAME raylib_pin
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}" -DNAME=raylib
            -DSCRIPT=src/native/get-source.cmake
            -DCALLER=src/native/raylib-source.cmake
            -DFILES=src/native/raylib.cmake,tools/release.sh
            -DHASH=SHA256 -DPARTS=2
            -P "${ANTIC_RUNNERS}/run_native_pin.cmake")
# The check of the pins refuses a copy of a version or a digest and passes
# a text one dot short of the version.
add_test(NAME native_pin_self
    COMMAND "${CMAKE_COMMAND}"
            "-DPIN=${ANTIC_RUNNERS}/run_native_pin.cmake"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/native-pin-self"
            -P "${ANTIC_RUNNERS}/run_native_pin_self.cmake")
# antic takes its tools, its libraries and its sysroots from the runtime
# archive alone, and refuses what the archive lacks by its path rather
# than taking it from the search path or from LIB.
add_test(NAME own_tools
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DANTIC=$<TARGET_FILE:antic>" "-DANTI=$<TARGET_FILE:anti>"
            "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
            "-DOPT=${ANTIC_OPT}" "-DLLC=${ANTIC_LLC}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/own_tools"
            -P "${ANTIC_RUNNERS}/run_own_tools.cmake")

antic_test_area(packaging)

# The binaries of a release are assets of its GitHub release, and the
# installers take them from there and from nowhere else.
add_test(NAME installer_github
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/installer-github"
            -P "${ANTIC_RUNNERS}/run_installer_github.cmake")
set_tests_properties(installer_github PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# The installers download the package alone: no CMake, no sysroot step
# and no script of the package, and the check of an install is the
# --version of its two programs.
add_test(NAME installer_alone
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/installer-alone"
            -P "${ANTIC_RUNNERS}/run_installer_alone.cmake")
set_tests_properties(installer_alone PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# The installer trusts no line of SHA256SUMS before it has checked
# SHA256SUMS.sig against the key it carries.
add_test(NAME manifest_signature
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/manifest-signature"
            -P "${ANTIC_RUNNERS}/run_manifest_signature.cmake")
set_tests_properties(manifest_signature PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# The checks of tools/check-release.cmake over the directory of a
# release.
add_test(NAME release_manifest
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/release-manifest"
            -P "${ANTIC_RUNNERS}/run_release_manifest.cmake")
set_tests_properties(release_manifest PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# ./r on a copy of the tree, with the build, the packer and the two VMs
# stood in for on the PATH. tests/release_copy.cmake makes the copy and
# runs ./r --dry-run on it once for each test. release_dry_run checks
# the order of the steps and the output of each, and the other four what
# a rerun of the script does: on a failure of step 5, with each form of
# the signing key, on a version that is a tag and in the preflight. A
# release is made on the development Mac, so they skip elsewhere.
foreach(name dry_run vm_failures signing_key tags preflight)
    add_test(NAME release_${name}
        COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
                "-DCC=${CMAKE_C_COMPILER}"
                "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
                "-DSDK=${ANTIC_MACOS_SDK}"
                "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/release-${name}"
                -P "${ANTIC_RUNNERS}/run_release_${name}.cmake")
    set_tests_properties(release_${name} PROPERTIES
        SKIP_REGULAR_EXPRESSION "SKIP: ")
endforeach()
# The network commands of tools/release.sh against docs/vm-setup.md, and
# tools/check-cpu.cmake over a tree of empty runtimes, on every host.
add_test(NAME release_vm_commands
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_release_vm_commands.cmake")

# run_release_dry_run.cmake fails with the output of a fixture that does
# not compile or link, where it reported the whole test skipped.
add_test(NAME release_dry_run_runner
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DRUNNER=${ANTIC_RUNNERS}/run_release_dry_run.cmake"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DHOST_LINK=${ANTIC_HOST_LINK_OPTIONS}"
            "-DSDK=${ANTIC_MACOS_SDK}"
            "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/release-runner"
            -P "${ANTIC_RUNNERS}/run_release_dry_run_self.cmake")
set_tests_properties(release_dry_run_runner PROPERTIES
    SKIP_REGULAR_EXPRESSION "SKIP: ")

# Checks that read the sources, the documents and the runners.

antic_test_area(repo compiler runtime std tool)

# Every host branch of antic, anti and the runtime stands in their
# platform layers, src/antic/platform.c and src/anti/platform.c with their
# headers and src/rt/platform.h with its two files.
add_test(NAME platform_layer
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_platform_layer.cmake")

# Every compiler extension of the runtime stands in its platform layer or
# in src/rt/atomic.c.
add_test(NAME rt_extensions
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_rt_extensions.cmake")

# Each file of the runtime that M321 of docs/audit/summary.md named has
# one header that declares what it defines, and str.h holds the layout of
# a str.
add_test(NAME rt_headers
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_rt_headers.cmake")

# The runtime calls the UTF-16 entry points of Windows alone.
add_test(NAME rt_wide_text
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_rt_wide_text.cmake")

# anti reaches antic through driver.h, antic.h and the shared helpers
# alone, M02 of the second audit.
add_test(NAME anti_interface
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_anti_interface.cmake")

# run_expect.cmake refuses a program that prints the message of a refusal
# and exits 0, which a pattern of ctest lets pass, and no CMake file of
# the repository sets such a pattern.
add_test(NAME expect_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DEXPECT=${ANTIC_RUNNERS}/run_expect.cmake"
        "-DROOT=${CMAKE_SOURCE_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/expect-runner"
        -P "${ANTIC_RUNNERS}/run_expect_self.cmake")

# expect_same_bytes names the first line where two texts differ, and the
# runners that compare with an expected file fail through it.
add_test(NAME compare_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${CMAKE_SOURCE_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/compare-runner"
        -P "${ANTIC_RUNNERS}/run_compare_self.cmake")

# A runner runs antic through antic_run or antic_build alone.
add_test(NAME antic_calls
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_antic_calls.cmake")

# Every script of `cmake -P` names the minimum version of CMake, so CMake 3
# sets the policies CMake 4 takes for granted.
add_test(NAME script_policies
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_script_policies.cmake")
add_test(NAME script_policies_runner
    COMMAND "${CMAKE_COMMAND}"
            "-DRUNNER=${ANTIC_RUNNERS}/run_script_policies.cmake"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/script-policies"
            -P "${ANTIC_RUNNERS}/run_script_policies_self.cmake")
# Anti runs no CI, so no file stands under .github/workflows/.
add_test(NAME no_workflows
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_no_workflows.cmake")
# The tool that fetched the CRT and SDK of Microsoft is named nowhere but in
# the history of docs/decisions.md and docs/reports/, and no file of the
# code names the variable of the installers that went with it.
add_test(NAME no_sdk_fetcher
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_no_sdk_fetcher.cmake")
# One function downloads for the whole build.
add_test(NAME downloads_once
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_downloads_once.cmake")

# The LLVM tools stand in one list, and tools/check-llvm.cmake checks
# them through the one check.
add_test(NAME llvm_tool_list
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_llvm_tool_list.cmake")

# A message at a position has one printer in antic, and the platform
# layer names the tool that runs.
add_test(NAME message_forms
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_message_forms.cmake")

# The warning flags of the build stand in tools/warnings.cmake and
# src/native/warnings.cmake alone, as docs/c-guidelines.md requires.
add_test(NAME warning_set
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_warning_set.cmake")
add_test(NAME warning_set_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_warning_set.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/warning-set"
        -P "${ANTIC_RUNNERS}/run_warning_set_self.cmake")

# No header of ours hides a header of the C library on an include path.
add_test(NAME header_names
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_header_names.cmake")

# Rule 25: every symbol a runtime library of the archive defines starts
# with anti_rt_, on every target and level.
add_test(NAME rt_names
    COMMAND "${CMAKE_COMMAND}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        "-DRUNTIME=${ANTIC_RUNTIME_DIR}"
        -P "${ANTIC_RUNNERS}/run_rt_names.cmake")
set_tests_properties(rt_names PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")
add_test(NAME rt_names_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_rt_names.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/rt-names"
        "-DLLVM_MC=${ANTIC_LLVM_MC}" "-DLLVM_AR=${ANTIC_LLVM_AR}"
        "-DOBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        -P "${ANTIC_RUNNERS}/run_rt_names_self.cmake")

# Each declaration of antl_io.h, driver_parts.h, parser_parser.h,
# sema_checker.h, lower_lowerer.h and whole_parts.h stands under the file
# that defines it, and the comment of each header names every file.
add_test(NAME header_sections
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_header_sections.cmake")

# Each file of antic and of the runtime opens with the comment of its
# purpose, and each function a public header of them declares has a
# comment of its own. Step 29 of the fix steps of docs/audit/summary.md
# adds the other parts of the tree.
add_test(NAME file_headers
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_file_headers.cmake")
add_test(NAME file_headers_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_file_headers.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/file-headers"
        -P "${ANTIC_RUNNERS}/run_file_headers_self.cmake")

# No file of antic, of the runtime or of anti calls a function that rule 9
# of docs/c-guidelines.md bans. Rule 10 names the test.
add_test(NAME banned_calls
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_banned_calls.cmake")

# No comment of antic gives a reason of the native back end, and the IR
# keeps no field that only its register allocator read (M365).
add_test(NAME native_back_end_gone
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_native_back_end_gone.cmake")

# docs/notes/source-tree.md holds one row per file of the root, src/,
# tests/unit/, tools/ and tests/runners/, per file and script of tests/
# and per directory of tests/, and no row of anything else.
add_test(NAME source_tree
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_source_tree.cmake")
add_test(NAME source_tree_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_source_tree.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/source-tree"
        -P "${ANTIC_RUNNERS}/run_source_tree_self.cmake")

# Every claim of docs/notes/ and docs/decisions.md that a function stands
# in a C file holds, the script of docs/audit/structure.md that found ten
# that moved with the splits.
add_test(NAME note_claims
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_note_claims.cmake")
add_test(NAME note_claims_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_note_claims.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/note-claims"
        -P "${ANTIC_RUNNERS}/run_note_claims_self.cmake")

# A name that the tools and the runtime both spell, the markers of the
# notice, the index of plugins, the suffix of a symbols archive and the
# sysroot directory, stands in one header.
add_test(NAME names_once
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_names_once.cmake")

# The layout rule of "Repository layout" in CLAUDE.md, over git ls-files.
add_test(NAME repo_layout
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_repo_layout.cmake")
add_test(NAME repo_layout_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_repo_layout.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/repo-layout"
        -P "${ANTIC_RUNNERS}/run_repo_layout_self.cmake")

# The pre-commit hook refuses staged .md files that fail the docs-style
# checker, and the configure step installed it in this checkout.
add_test(NAME pre_commit_hook
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DHOOKS=${ANTIC_HOOKS_DIR}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/pre-commit"
        -P "${ANTIC_RUNNERS}/run_pre_commit.cmake")
set_tests_properties(pre_commit_hook PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP: ")

# Every function of the runtime that formats like printf carries the
# format attribute, by rule 1 of docs/c-guidelines.md.
add_test(NAME rt_format_attribute
    COMMAND "${CMAKE_COMMAND}"
        "-DCC=${ANTIC_TEST_CC}"
        "-DFLAGS=${ANTIC_C_WARNINGS};${ANTIC_FORMAT_ATTRIBUTE_WARNINGS}"
        "-DPCRE2=${ANTIC_PCRE2_INCLUDE}"
        "-DSOURCES=${PROJECT_SOURCE_DIR}/src/rt"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/rt-format"
        -P "${ANTIC_RUNNERS}/run_rt_format.cmake")

# Every failing function of src/std/ is written with `may fail`, apart from
# a binding, which refuses it.
add_test(NAME std_may_fail_only
    COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${ANTIC_STD_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_may_fail_only.cmake")

# M330. Every `alloc(T, n)` of src/std/ stops the program when the memory
# runs out, and no module fails for it.
add_test(NAME std_out_of_memory
    COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${ANTIC_STD_SOURCE_DIR}"
        -P "${ANTIC_RUNNERS}/run_std_out_of_memory.cmake")

# So is every failing function of the test programs. The functions the
# listing skips write the form on purpose: construct_forms refuses it on
# a `construct`, failing and error_values check that a function written
# so is ordinary, whose error is a value, and catch_exits returns the
# error of a handler as one, and catch_moves a wrap of it.
add_test(NAME tests_may_fail_only
    COMMAND "${CMAKE_COMMAND}"
        "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DSKIP=errors/construct_forms.anti:construct,errors/failing.anti:by_hand,errors/failing.anti:fail_by_hand,programs/error_values.anti:stored,programs/error_values.anti:maybe,programs/error_values.anti:caught,programs/catch_exits.anti:passed,programs/catch_moves.anti:by_return"
        -P "${ANTIC_RUNNERS}/run_may_fail_only.cmake")

# A pin of tools/ is read through tools/pins.cmake alone, and
# tools/cpu-levels through tools/cpu-levels.cmake.
add_test(NAME pin_readers
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_pin_readers.cmake")
# The host of the machine is worked out in tools/host.cmake alone.
add_test(NAME host_names
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_host_names.cmake")
# The six targets are listed once, in tools/cpu-levels.
add_test(NAME target_lists
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_target_lists.cmake")

# The settings of CMakePresets.json that the answers of 2026-10-24 decide.
add_test(NAME presets
    COMMAND "${CMAKE_COMMAND}" "-DPRESETS=${CMAKE_SOURCE_DIR}/CMakePresets.json"
            -P "${ANTIC_RUNNERS}/run_presets.cmake")

antic_test_area(packaging)
# A configure with -DANTI_DEPS_DIR reads the pinned downloads of another
# directory, and a copy of the sources builds against this tree's.
add_test(NAME deps_dir
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/deps_dir"
            "-DDEPS=${ANTIC_DEPS_DIR}" "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DCLANG=${ANTIC_CLANG_DIR}" "-DLLVM=${ANTIC_LLVM_DIR}"
            "-DSYSROOT=${ANTIC_SYSROOT_DIR}" "-DRAYLIB=${ANTIC_RAYLIB_DIR}"
            -P "${ANTIC_RUNNERS}/run_deps_dir.cmake")

antic_test_area(repo compiler runtime std tool)
add_test(NAME line_endings
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_line_endings.cmake")

# A variable of find_program is empty above the call in a fresh build
# directory, and right in one that a run already filled.
add_test(NAME find_order
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_find_order.cmake")
add_test(NAME installer_options
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_installer_options.cmake")

# Every name of the compiler's table stands in docs/notes/warnings.md with
# its meaning and its fix, and the note names nothing else.
add_test(NAME warning_names
    COMMAND "${CMAKE_COMMAND}"
        "-DTABLE=${CMAKE_SOURCE_DIR}/src/antic/warnings.c"
        "-DNOTE=${CMAKE_SOURCE_DIR}/docs/notes/warnings.md"
        -P "${ANTIC_RUNNERS}/run_warning_names.cmake")

# Every example of the syntax overview passes the front end, apart from a
# block marked as not built.
add_test(NAME overview_examples
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DDOCUMENTS=${PROJECT_SOURCE_DIR}/docs/anti-syntax-overview.md"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/overview"
        -P "${ANTIC_RUNNERS}/run_document_examples.cmake")
# Every example of docs/v2-spec.md compiles, and a program that a `text`
# block follows prints it, apart from the examples that
# spec-examples-open.txt lists. An example is named by its rule id and its
# place under the rule, as the runner states under "The specification".
add_test(NAME spec_examples
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DDOCUMENTS=${PROJECT_SOURCE_DIR}/docs/v2-spec.md"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/spec-examples"
        -DSPECIFICATION=ON
        "-DOPEN=${CMAKE_CURRENT_SOURCE_DIR}/spec-examples-open.txt"
        -P "${ANTIC_RUNNERS}/run_document_examples.cmake")

antic_test_area(compiler runtime std)
# Every page of the developer's guide, through the same runner and its
# marks: every `anti` block compiles, a program prints its `text output`
# block, a `refused` block fails with the error it names, and an `llvm`
# or `asm` excerpt stands in what antic writes for the block it names.
add_test(NAME guide_examples
    COMMAND "${CMAKE_COMMAND}"
        ${ANTIC_AND_RUNTIME}
        "-DDOCUMENTS=${PROJECT_SOURCE_DIR}/docs/site/developers-guide"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/guide"
        "-DLLVM_OPT=${ANTIC_OPT}"
        "-DLLVM_MC=${ANTIC_LLVM_MC}"
        "-DLLVM_OBJDUMP=${ANTIC_RUNTIME_OBJDUMP}"
        -P "${ANTIC_RUNNERS}/run_document_examples.cmake")
antic_test_area(repo compiler runtime std tool)

# The site page of the build tool names the commands of anti and the
# options of anti and antic as their usage gives them (M363).
add_test(NAME build_tool_page
    COMMAND "${CMAKE_COMMAND}"
        "-DANTI=$<TARGET_FILE:anti>"
        "-DANTIC=$<TARGET_FILE:antic>"
        "-DPAGE=${PROJECT_SOURCE_DIR}/docs/site/build-tool/index.md"
        -P "${ANTIC_RUNNERS}/run_build_tool_page.cmake")

# Guards over the whole suite. They read what every section above
# registered, so they stand last.

# A program of tests/errors that no test reads is refused.
add_test(NAME errors_registered
    COMMAND "${CMAKE_COMMAND}" "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}"
            -P "${ANTIC_RUNNERS}/run_errors_registered.cmake")

# A source with neither file, or with both, registers nothing above.
add_test(NAME matrix_files
    COMMAND "${CMAKE_COMMAND}" "-DMATRIX=${MATRIX}"
            -P "${ANTIC_RUNNERS}/run_matrix_files.cmake")

# Every rule id of docs/v2-spec.md is named by a test, as `[<id>]` in a
# file under tests/, or stands in spec-rules-open.txt, and a line leaves
# that list in the commit that adds the test.
add_test(NAME spec_rules_named
    COMMAND "${CMAKE_COMMAND}"
        "-DSPEC=${PROJECT_SOURCE_DIR}/docs/v2-spec.md"
        "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DOPEN=${CMAKE_CURRENT_SOURCE_DIR}/spec-rules-open.txt"
        -P "${ANTIC_RUNNERS}/run_spec_rules.cmake")

# The two guards of the test run. Every message of antic and of anti has
# a test that expects it, and every option of antic and every command and
# option of anti a test that passes it. What has none yet stands in
# diagnostics-open.txt and options-open.txt, and a line leaves its list in
# the commit that adds the test. docs/notes/test-matrix.md states both.
add_test(NAME diagnostics_covered
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
            "-DOPEN=${CMAKE_CURRENT_SOURCE_DIR}/diagnostics-open.txt"
            -P "${ANTIC_RUNNERS}/run_diagnostics_covered.cmake")
add_test(NAME diagnostics_covered_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_diagnostics_covered.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/diagnostics-covered"
        -P "${ANTIC_RUNNERS}/run_diagnostics_covered_self.cmake")
# The guard of the definition of done of docs/v2-spec.md. Every context
# the table requires of a feature has a test that names it with a line
# `// done: <rule id> <context>...` of a .anti file under tests, or a line
# of done-open.txt, which leaves the list in the commit that adds the test.
# docs/notes/test-matrix.md states it.
add_test(NAME done_covered
    COMMAND "${CMAKE_COMMAND}" "-DSPEC=${PROJECT_SOURCE_DIR}/docs/v2-spec.md"
            "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DOPEN=${CMAKE_CURRENT_SOURCE_DIR}/done-open.txt"
            -P "${ANTIC_RUNNERS}/run_done_covered.cmake")
add_test(NAME done_covered_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_done_covered.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/done-covered"
        -P "${ANTIC_RUNNERS}/run_done_covered_self.cmake")
# options_covered reads the command line of every test of this tree, which
# ctest prints, so it sees an option that a variable of this file holds.
add_test(NAME options_covered
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
            "-DOPEN=${CMAKE_CURRENT_SOURCE_DIR}/options-open.txt"
            "-DANTIC=$<TARGET_FILE:antic>" "-DANTI=$<TARGET_FILE:anti>"
            "-DCTEST=${CMAKE_CTEST_COMMAND}" "-DTREE=${CMAKE_BINARY_DIR}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/options-covered/tree"
            -P "${ANTIC_RUNNERS}/run_options_covered.cmake")
add_test(NAME options_covered_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_options_covered.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/options-covered"
        -P "${ANTIC_RUNNERS}/run_options_covered_self.cmake")

# A runner that prints SKIP: and returns ends with status 0, which ctest
# counts as a pass unless the test sets SKIP_REGULAR_EXPRESSION.
# skips_registered reads every test of the tree and refuses one whose
# runner prints the line without the property.
add_test(NAME skips_registered
    COMMAND "${CMAKE_COMMAND}"
        "-DCTEST=${CMAKE_CTEST_COMMAND}" "-DTREE=${CMAKE_BINARY_DIR}"
        -P "${ANTIC_RUNNERS}/run_skips_registered.cmake")
add_test(NAME skips_registered_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_skips_registered.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/skips-registered"
        -P "${ANTIC_RUNNERS}/run_skips_registered_self.cmake")

# Every test carries an area of tests/test-areas.txt, which `./c test
# changed` selects by, and every line of the map names a path of the
# repository, by answer 2 of "Answers of 2026-11-25" in docs/decisions.md.
# test_areas reads every test of the tree.
set(test_areas_compilers "$<TARGET_FILE:antic>")
set(test_areas_tools "$<TARGET_FILE:anti>")
set(test_areas_archives "${ANTIC_RUNTIME_DIR}")
if(ANTIC_FAULTS)
    list(APPEND test_areas_compilers "$<TARGET_FILE:antic_faults>")
    list(APPEND test_areas_tools "$<TARGET_FILE:anti_faults>")
    list(APPEND test_areas_archives "${ANTIC_FAULTS_RUNTIME_DIR}")
endif()
list(JOIN test_areas_compilers "," test_areas_compilers)
list(JOIN test_areas_tools "," test_areas_tools)
list(JOIN test_areas_archives "," test_areas_archives)
add_test(NAME test_areas
    COMMAND "${CMAKE_COMMAND}"
        "-DCTEST=${CMAKE_CTEST_COMMAND}" "-DTREE=${CMAKE_BINARY_DIR}"
        "-DMAP=${ANTIC_TEST_AREAS_MAP}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DCOMPILERS=${test_areas_compilers}" "-DTOOLS=${test_areas_tools}"
        "-DRUNTIME=${test_areas_archives}" "-DSCRIPTS=tools/compile.sh"
        -P "${ANTIC_RUNNERS}/run_test_areas.cmake")
add_test(NAME test_areas_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_test_areas.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/test-areas"
        -P "${ANTIC_RUNNERS}/run_test_areas_self.cmake")
# tests/test_areas.cmake run as a script gives `./c test changed` the
# words of each changed path and the tests of the changed lines of
# tests/known-failures.txt and tests/CMakeLists.txt, by "Answers of
# 2026-11-28" in docs/decisions.md.
add_test(NAME test_areas_selection
    COMMAND "${CMAKE_COMMAND}"
        "-DAREAS=${CMAKE_CURRENT_SOURCE_DIR}/test_areas.cmake"
        "-DMAP=${ANTIC_TEST_AREAS_MAP}"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/test-areas-selection"
        -P "${ANTIC_RUNNERS}/run_test_areas_selection.cmake")

# antic allocates through src/antic/alloc.c alone, and the front end
# includes no header of the IR for its memory. The programs of tests/ that
# link antic_core, itself or through anti_core, take their memory from
# src/antic/alloc.c as well. The list comes from the targets of this
# directory, so the test stands after every add_executable of the file.
get_property(core_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(core_test_sources "")
foreach(target IN LISTS core_test_targets)
    get_target_property(type ${target} TYPE)
    get_target_property(libraries ${target} LINK_LIBRARIES)
    if(NOT type STREQUAL "EXECUTABLE" OR NOT libraries)
        continue()
    endif()
    if("antic_core" IN_LIST libraries OR "anti_core" IN_LIST libraries)
        get_target_property(sources ${target} SOURCES)
        list(APPEND core_test_sources ${sources})
    endif()
endforeach()
list(JOIN core_test_sources "|" core_test_sources)
add_test(NAME one_allocator
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DUNIT_SOURCES=${core_test_sources}"
        -P "${ANTIC_RUNNERS}/run_one_allocator.cmake")

# The known failures, by decision 30 of "Decisions of 2026-10-11" in
# docs/decisions.md. tests/known-failures.txt lists the tests that show a
# defect, each with the id of its finding in docs/audit/tests-findings.md.
# Every listed test is expected to fail, so one that passes fails the
# suite. This block stands after every add_test of this file, since a
# line may name any of them.
#
# DESIGN: WILL_FAIL is set when the tree is configured, and the test
# known_failures runs later. The list is an input of the configure step, so
# a build configures again after a change of it. The configure step also
# writes the names of the tests and of those it marked into the build tree,
# and known_failures compares them with the list it reads, so a suite that
# runs on a tree configured with another list fails and says why.
include("${CMAKE_CURRENT_SOURCE_DIR}/known_failures.cmake")
set(KNOWN_FAILURES "${CMAKE_CURRENT_SOURCE_DIR}/known-failures.txt")
set(KNOWN_FAILURES_WORK "${CMAKE_CURRENT_BINARY_DIR}/known-failures")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${KNOWN_FAILURES}")
add_test(NAME known_failures
    COMMAND "${CMAKE_COMMAND}"
        "-DLIST=${KNOWN_FAILURES}"
        "-DFINDINGS=${PROJECT_SOURCE_DIR}/docs/audit/tests-findings.md"
        "-DTESTS=${KNOWN_FAILURES_WORK}/tests.txt"
        "-DMARKED=${KNOWN_FAILURES_WORK}/marked.txt"
        "-DSYSTEM=${ANTIC_HOST_OS}"
        "-DFAULTS=${ANTIC_FAULTS}"
        -P "${ANTIC_RUNNERS}/run_known_failures.cmake")
# run_known_failures.cmake refuses every list that disagrees with the
# table or with the tree.
add_test(NAME known_failures_runner
    COMMAND "${CMAKE_COMMAND}"
        "-DRUNNER=${ANTIC_RUNNERS}/run_known_failures.cmake"
        "-DWORK=${KNOWN_FAILURES_WORK}/runner"
        -P "${ANTIC_RUNNERS}/run_known_failures_self.cmake")
# The last call gives the tests above it their areas.
antic_test_area()
known_failures_read("${KNOWN_FAILURES}" known_names known_ids known_hosts
                    known_wrong)
get_property(known_tests DIRECTORY PROPERTY TESTS)
set(known_marked "")
foreach(name systems IN ZIP_LISTS known_names known_hosts)
    known_failures_expected(expected "${systems}" "${ANTIC_HOST_OS}")
    if(expected AND TEST ${name} AND NOT name IN_LIST known_marked)
        set_tests_properties(${name} PROPERTIES WILL_FAIL TRUE)
        list(APPEND known_marked ${name})
    endif()
endforeach()
list(JOIN known_tests "\n" known_tests)
list(JOIN known_marked "\n" known_marked)
file(WRITE "${KNOWN_FAILURES_WORK}/tests.txt" "${known_tests}\n")
file(WRITE "${KNOWN_FAILURES_WORK}/marked.txt" "${known_marked}\n")

# DESIGN: a coverage tree instruments antic and the runtime of the targets
# of the host's system on purpose, see tools/coverage.cmake. The tests
# below read the bytes that a package ships of either: the code of an
# atomic load, the address-significance tables, the alignment of the
# functions, the digest of a link, the names of the runtime and the paths
# of the machine. The counters, the members of the profile runtime and
# the patterns of the profiles change each of them, so a coverage tree
# does not run them. Every other tree runs them, the three trees of the
# gates among them. The two cases of anti build that make the map and the
# symbols archive fail count the writes before them, and anti copies the
# program in writes of 64 KiB, so the counters, which make the program
# larger, move the write a case names. libm_symbols of
# src/native/CMakeLists.txt, a directory the configure step reads after
# this one, takes the same property there.
if(ANTIC_COVERAGE)
    get_property(coverage_tests DIRECTORY PROPERTY TESTS)
    set(coverage_bytes no_paths rt_names)
    if(ANTIC_FAULTS)
        list(APPEND coverage_bytes anti_build_message_fault_map_not_written
             anti_build_message_fault_symbols_not_written)
    endif()
    foreach(target IN LISTS ANTIC_TARGETS)
        if(NOT target MATCHES "^${ANTIC_HOST_OS}-")
            continue()
        endif()
        foreach(name IN LISTS coverage_tests)
            if(name MATCHES "^(atomic_load|address_tables|link_identity|function_alignment)_${target}(_|$)")
                list(APPEND coverage_bytes ${name})
            endif()
        endforeach()
    endforeach()
    set_tests_properties(${coverage_bytes} PROPERTIES DISABLED TRUE)
endif()
