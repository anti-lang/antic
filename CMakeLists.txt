cmake_minimum_required(VERSION 3.21)

# The pinned clang compiles antic, the runtime and the libraries, unless
# ANTIC_SYSTEM_COMPILER is on. The file downloads it and the LLVM tools.
include(tools/pinned-compiler.cmake)

# The version of Anti is written in tools/version and nowhere else. The
# packer and the release script read the same file.
file(STRINGS tools/version ANTIC_VERSION_LINE LIMIT_COUNT 1)
string(STRIP "${ANTIC_VERSION_LINE}" ANTIC_VERSION_LINE)

project(antic
    VERSION ${ANTIC_VERSION_LINE}
    DESCRIPTION "Compiler for the Anti language"
    LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# DESIGN: the sysroots and the raylib source are downloads in build/deps,
# and every build tree of a checkout reads the same copy. A host may keep
# them outside the tree, which the host build in build/host records in its
# cache. A second build tree takes the path from there when its own default
# is not on disk, as the one a sanitizer preset makes does. A preset then
# names no path of one machine. Naming one is what broke them on the Linux VM
set(ANTIC_SHARED_LINES "")
set(ANTIC_HOST_TREE "${CMAKE_SOURCE_DIR}/build/host")
if(NOT CMAKE_BINARY_DIR STREQUAL ANTIC_HOST_TREE
   AND EXISTS "${ANTIC_HOST_TREE}/CMakeCache.txt")
    file(STRINGS "${ANTIC_HOST_TREE}/CMakeCache.txt" ANTIC_SHARED_LINES
         REGEX "^ANTIC_[A-Z_]+:[A-Z]+=")
endif()

# Declare a download path as a cache entry. It keeps a value the command
# line gave. Otherwise it takes the default, or the path the default build
# recorded when that default is not on disk
macro(antic_shared_path name default doc)
    if(NOT DEFINED ${name})
        set(antic_shared_value "${default}")
        if(NOT EXISTS "${antic_shared_value}")
            foreach(antic_shared_line IN LISTS ANTIC_SHARED_LINES)
                # CMake expands the condition before it evaluates it, so
                # CMAKE_MATCH_1 of this line is read inside the branch and
                # never beside the MATCHES that sets it.
                if(antic_shared_line MATCHES "^${name}:[A-Z]+=(.+)$")
                    set(antic_shared_found "${CMAKE_MATCH_1}")
                    if(EXISTS "${antic_shared_found}")
                        set(antic_shared_value "${antic_shared_found}")
                    endif()
                endif()
            endforeach()
        endif()
        set(${name} "${antic_shared_value}" CACHE PATH "${doc}")
    endif()
endmacro()

# One warning set for our own code, from tools/warnings.cmake. Warnings
# are errors, as CLAUDE.md requires, so a warning stops the build on every
# host.
# DESIGN: the C runtime of Microsoft deprecates fopen, getenv and other
# functions that C11 defines, for MSVC and for clang with its headers
# alike. No build defines _CRT_SECURE_NO_WARNINGS to hide that. The code
# calls the functions it does not deprecate, through src/antic/platform.c
# in the tools and src/rt/platform_windows.c in the runtime.
include(tools/warnings.cmake)
include(tools/target-compile.cmake)
if(MSVC)
    add_compile_options(${ANTIC_MSVC_WARNINGS} /utf-8)
else()
    add_compile_options(${ANTIC_C_WARNINGS})
    # DESIGN: debug information and __FILE__ carry the absolute path of
    # this checkout into every file a user receives. The map replaces it
    # with a dot, so a program that links anti_rt names no directory of
    # the machine that built it. The test no_paths checks the result.
    add_compile_options("-ffile-prefix-map=${CMAKE_BINARY_DIR}=."
                        "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.")
    # CodeView keeps two paths that the map does not reach. S_OBJNAME names
    # the object, which clang makes absolute against the directory of the
    # compile, and LF_BUILDINFO holds the command line. A compile for
    # Windows keeps the object relative and records no command line, so a
    # PDB that links anti_rt names no directory of this checkout either.
    if(ANTIC_HOST_OS STREQUAL "windows")
        add_compile_options(-fdebug-compilation-dir=. -gno-codeview-command-line)
    endif()
endif()
# DESIGN: a compile that CMake writes for antic, anti or a C test follows its
# sources, headers and flags, and not the file of the compiler. The digest of
# the pinned clang stands among the flags, so a new release at the same path
# compiles them all again. No code reads the macro. The digest is read here, so
# the old objects go at the next configure step. A plain build of another tree
# that shares build/deps keeps them until then. The stamp is no
# CMAKE_CONFIGURE_DEPENDS, since checkouts with different pins would each
# install their own clang again. The rules of the runtime name the stamp itself,
# in antic_target_pins below.
if(EXISTS "${ANTIC_CLANG_DIR}/.installed")
    file(STRINGS "${ANTIC_CLANG_DIR}/.installed" antic_clang_digest LIMIT_COUNT 1)
    add_compile_definitions("ANTIC_CLANG_DIGEST=${antic_clang_digest}")
endif()

# The host target name, in the form of the runtime archive directories
# lib/<os>-<cpu>, which tools/pinned-compiler.cmake sets as
# ANTIC_HOST_TARGET. The file src/antic/target.c detects the same name from
# the compiler's predefined macros. The antic_host_target test compares
# both, and the read of tools/cpu-levels below refuses a host that is no
# target.

# Every tool the build runs is one of the pinned release, and a tool of
# the host stops the configure step here. See tools/pinned-tools.cmake.
antic_use_pinned_tools()
antic_refuse_host_tools()

# The compiler's code is a library so that the unit tests link the same
# objects as the antic executable. It links PCRE2 to check every pattern
# literal, and src/rt/regex.c reads pcre2.h as a system header, as the
# glue of the runtime does, so the flags of the glue never reach it.
include(tools/sources.cmake)
# antic_get_source fetches every pinned source of the runtime archive,
# through antic_download of tools/download.cmake, the one download of the
# build.
include(src/native/get-source.cmake)
include(src/native/pcre2-source.cmake)
add_library(antic_core STATIC ${ANTIC_CORE_SOURCES})
target_include_directories(antic_core PUBLIC ${ANTIC_CORE_INCLUDE_DIRS})
target_include_directories(antic_core SYSTEM PRIVATE "${ANTIC_PCRE2_INCLUDE}")
target_link_libraries(antic_core PUBLIC antic_pcre2)
# antic and anti run their work on a thread of their own, through
# platform_run_on_stack of src/antic/platform.c.
find_package(Threads REQUIRED)
target_link_libraries(antic_core PUBLIC Threads::Threads)

add_executable(antic ${ANTIC_MAIN_SOURCES})
target_link_libraries(antic PRIVATE antic_core)

# DESIGN: anti is the user-facing command. docs/tooling.md places it in
# src/anti/, linked against antic_core, and its commands stand in the
# usage of src/anti/main.c. It reads anti.toml with src/anti/toml.c, the
# one parser that every reader of TOML shares.
# Every file of anti but its main is a library too, so that the unit tests
# link the same objects as the anti executable.
add_library(anti_core STATIC ${ANTI_CORE_SOURCES})
target_link_libraries(anti_core PUBLIC antic_core)
target_include_directories(anti_core PUBLIC ${ANTI_INCLUDE_DIRS})
add_executable(anti ${ANTI_MAIN_SOURCES})
target_link_libraries(anti PRIVATE anti_core)

# A coverage tree instruments the four. See tools/coverage.cmake.
include(tools/coverage.cmake)
antic_coverage(antic_core antic anti_core anti)
# A tree of ANTIC_FAULTS builds copies of the four and of the runtime with
# the seam of src/rt/fault.h. See tools/faults.cmake.
include(tools/faults.cmake)

target_compile_definitions(antic PRIVATE
    ANTIC_VERSION="${PROJECT_VERSION}")
target_compile_definitions(antic_core PRIVATE
    ANTIC_VERSION="${PROJECT_VERSION}")
# anti prints the same version as antic, which step 10 of a release
# reads from a fresh install. tools/pack-anti.cmake defines it for both.
target_compile_definitions(anti PRIVATE
    ANTIC_VERSION="${PROJECT_VERSION}")
target_compile_definitions(anti_core PRIVATE
    ANTIC_VERSION="${PROJECT_VERSION}")

# The versions of musl and mimalloc that the notice of a program of musl
# names, from tools/libc-versions.cmake.
include(tools/libc-versions.cmake)
antic_libc_versions(ANTIC_MUSL_VERSION ANTIC_MIMALLOC_VERSION)
target_compile_definitions(antic_core PRIVATE
    ANTIC_MUSL_VERSION="${ANTIC_MUSL_VERSION}"
    ANTIC_MIMALLOC_VERSION="${ANTIC_MIMALLOC_VERSION}")

# The pinned clang that anti bind --clang names, from
# tools/clang-release.cmake.
include(tools/clang-release.cmake)
antic_clang_release(ANTI_CLANG_VERSION ANTI_CLANG_TAG ANTI_CLANG_PAGE
                    "${ANTIC_HOST_TARGET}")
target_compile_definitions(anti_core PRIVATE
    ANTI_CLANG_VERSION="${ANTI_CLANG_VERSION}"
    ANTI_CLANG_TAG="${ANTI_CLANG_TAG}"
    ANTI_CLANG_PAGE="${ANTI_CLANG_PAGE}")
antic_faults_tools()

# DESIGN: the levels of tools/cpu-levels are the table src/antic/cpu.c holds, and
# the test cpu_levels_pin compares the two. The build reads the file rather
# than repeating the names, so the runtime archive's native libraries are
# built for the level each target defaults to.
set(ANTIC_CPU_LEVELS "${CMAKE_SOURCE_DIR}/tools/cpu-levels")
include(tools/cpu-levels.cmake)
antic_read_cpu_levels("${ANTIC_CPU_LEVELS}")
if(NOT ANTIC_HOST_TARGET IN_LIST ANTIC_TARGETS)
    message(FATAL_ERROR "antic does not support the host ${ANTIC_HOST_TARGET}")
endif()

# The default level of a target, and the -march= value of a level.
function(antic_cpu_level out target)
    set(level "${ANTIC_CPU_LEVEL_${target}}")
    if(level STREQUAL "")
        message(FATAL_ERROR "no default processor level for ${target} in ${ANTIC_CPU_LEVELS}")
    endif()
    set(${out} "${level}" PARENT_SCOPE)
endfunction()

function(antic_cpu_march out level)
    if(ANTIC_CPU_MARCH_${level} STREQUAL "")
        message(FATAL_ERROR "no -march= value for level ${level} in ${ANTIC_CPU_LEVELS}")
    endif()
    set(${out} "-march=${ANTIC_CPU_MARCH_${level}}" PARENT_SCOPE)
endfunction()

# DESIGN: the runtime is what every program links, so the archive holds one
# of it per level the target's architecture has. A program built with --cpu
# below the target's default then links a runtime of its own level. The
# levels of a target are those of its architecture, which its name holds.
function(antic_cpu_levels out target)
    if(target MATCHES "arm64")
        set(${out} "${ANTIC_CPU_LEVELS_arm64}" PARENT_SCOPE)
    else()
        set(${out} "${ANTIC_CPU_LEVELS_x86_64}" PARENT_SCOPE)
    endif()
endfunction()

# anti_rt for the host, laid out as the runtime archive: lib/<target>/ with
# libanti_rt.a, or anti_rt.lib on Windows, and licenses/ with the licence
# of each component.
set(ANTIC_RUNTIME_DIR "${CMAKE_BINARY_DIR}/runtime")
# The files the build writes into lib/ of the archive, one per line, for
# the test runtime_lib_files.
set(ANTIC_RUNTIME_LIB_LIST "${CMAKE_BINARY_DIR}/runtime-lib-files.txt")
include(tools/runtime-lib.cmake)
include(tools/c-names.cmake)
# DESIGN: one list of runtime sources. The cross build of every target
# reads it, so a new source reaches every target at once. license_stub.c
# is not here, because it sits beside the library. The two of
# ANTIC_RUNTIME_WINDOWS_OBJECTS, the entry point of a Windows program and
# the printf family of a Windows target, are members of the Windows
# runtimes alone, and join the bitcode archives as objects: each compiles
# to nothing elsewhere, an empty member changed the bytes of a macOS link,
# which link_identity_macos-arm64 pins, and as bitcode the entry would take
# main into itself under LTO, and the weak printf family would be strong.
set(ANTIC_RUNTIME_SOURCES assert atomic backtrace check conf cpu
    errno fs handle hash init io json json_read json_write leaks libm license
    lock mem object
    platform_entry platform_posix platform_stdio platform_windows
    process start
    symbols sync table text threads trace trap utf)
set(ANTIC_RUNTIME_WINDOWS_OBJECTS platform_entry platform_stdio)
# DESIGN: the runtime library of every target comes from the cross build
# below, on every host and for the host's own target as well. Eddie
# decided this. The pinned clang compiles it against the pinned sysroot of
# the target, musl for Linux, so one target's library is the same bytes
# whichever host built it. A library the host built took the build type
# of the tree, the headers of glibc and the outline atomics of libgcc,
# which a musl program does not link.
configure_file(src/rt/LICENSE "${ANTIC_RUNTIME_DIR}/licenses/anti_rt.txt" COPYONLY)
# The licence of antic and anti stands in the root of the archive, as in
# the root of a package, where `anti license` reads it.
configure_file(LICENSE "${ANTIC_RUNTIME_DIR}/LICENSE" COPYONLY)
# Beside the licence texts, licenses/sources.txt records the upstream
# source of every pinned component, from tools/upstream-sources.cmake. The
# packer copies it with the texts, and `anti license` prints the line of a
# component after its text. RUNTIME_SOURCES_FILE of src/antic/shared.h
# names the file, and the test runtime_sources reads it.
include(tools/upstream-sources.cmake)
antic_write_sources("${ANTIC_RUNTIME_DIR}/licenses/sources.txt")

# The sysroot of each target that lld links against, which
# tools/get-sysroot.cmake installs, goes to sysroot/<target> of the runtime
# archive with the licences of its components.
antic_shared_path(ANTIC_SYSROOT_DIR "${ANTIC_DEPS_DIR}/sysroot"
    "sysroots from tools/get-sysroot.cmake")
# DESIGN: the Linux link mode against glibc takes a sysroot and a runtime
# of its own, named after the target with -glibc, the suffix
# LINUX_GLIBC_SUFFIX of src/antic/linker.h.
set(ANTIC_GLIBC_TARGETS linux-x86_64-glibc linux-arm64-glibc)
# DESIGN: the configure step installs the sysroot of every target, as it
# installs clang and the LLVM tools, so ./c builds a fresh checkout. That
# is decision 3 of "Decisions of 2026-10-11". A sysroot is the work of
# tools/get-sysroot.cmake on its two pins and the two files of the
# triples it includes, so .installed/<target> holds the digest of the five
# files, and a sysroot whose digest is there is left as it is. The script needs the builtins of the pinned clang, so a
# reader's build with the compiler of the machine installs none, and its
# runtime takes the sysroots it finds.
if(NOT ANTIC_SYSTEM_COMPILER)
    set(antic_sysroot_inputs "")
    foreach(file tools/get-sysroot.cmake tools/target-compile.cmake
                 tools/windows-compile.cmake tools/sysroot-pins
                 tools/zig-stubs-pin)
        file(SHA256 "${PROJECT_SOURCE_DIR}/${file}" antic_file_digest)
        string(APPEND antic_sysroot_inputs "${antic_file_digest}  ${file}\n")
    endforeach()
    string(SHA256 antic_sysroot_digest "${antic_sysroot_inputs}")
    set(antic_sysroot_missing "")
    foreach(target IN LISTS ANTIC_TARGETS ANTIC_GLIBC_TARGETS)
        set(antic_stamp "${ANTIC_SYSROOT_DIR}/.installed/${target}")
        set(antic_stamped "")
        if(EXISTS "${antic_stamp}" AND EXISTS "${ANTIC_SYSROOT_DIR}/${target}")
            file(READ "${antic_stamp}" antic_stamped)
        endif()
        if(NOT antic_stamped STREQUAL "${antic_sysroot_digest}\n")
            list(APPEND antic_sysroot_missing "${target}")
        endif()
    endforeach()
    if(antic_sysroot_missing)
        list(JOIN antic_sysroot_missing " " antic_sysroot_names)
        message(STATUS "Installing the sysroots of ${antic_sysroot_names}")
        execute_process(COMMAND "${CMAKE_COMMAND}"
                                "-DDEST=${ANTIC_SYSROOT_DIR}"
                                "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
                                "-DCLANG_DIR=${ANTIC_CLANG_DIR}"
                                "-DTARGETS=${antic_sysroot_missing}"
                                -P "${PROJECT_SOURCE_DIR}/tools/get-sysroot.cmake"
                        RESULT_VARIABLE antic_sysroot_failed)
        if(antic_sysroot_failed)
            message(FATAL_ERROR "tools/get-sysroot.cmake failed, so the build "
                                "has no sysroot of ${antic_sysroot_names}")
        endif()
        foreach(target IN LISTS antic_sysroot_missing)
            file(WRITE "${ANTIC_SYSROOT_DIR}/.installed/${target}"
                 "${antic_sysroot_digest}\n")
        endforeach()
    endif()
endif()
# The raylib source, which the tests and src/native/ both read.
include(src/native/raylib-source.cmake)
foreach(target IN LISTS ANTIC_TARGETS ANTIC_GLIBC_TARGETS)
    if(EXISTS "${ANTIC_SYSROOT_DIR}/${target}")
        file(COPY "${ANTIC_SYSROOT_DIR}/${target}"
            DESTINATION "${ANTIC_RUNTIME_DIR}/sysroot")
    endif()
endforeach()
if(EXISTS "${ANTIC_SYSROOT_DIR}/licenses")
    file(COPY "${ANTIC_SYSROOT_DIR}/licenses/" DESTINATION
        "${ANTIC_RUNTIME_DIR}/licenses")
endif()

# The Apple SDK that the C of the tests compiles against on a Mac. It is
# the pinned SDK that tools/pinned-compiler.cmake sets as
# CMAKE_OSX_SYSROOT. A reader's build of ANTIC_SYSTEM_COMPILER may leave
# that empty, and xcrun names the SDK of the machine there.
if(ANTIC_HOST_OS STREQUAL "macos")
    set(ANTIC_MACOS_SDK "${CMAKE_OSX_SYSROOT}")
    if(ANTIC_MACOS_SDK STREQUAL "")
        execute_process(COMMAND xcrun --show-sdk-path
                        OUTPUT_VARIABLE ANTIC_MACOS_SDK
                        OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif()
endif()

# DESIGN: the runtime as bitcode that --lto links, one archive per mode in
# lib/<target>/<level>/bitcode/<mode>/, as RUNTIME_BITCODE_DIR and
# link_lto_name of src/antic/ name them. The mode is the word of -flto=
# as well. tools/pack-anti.cmake copies bitcode/full/ into every package,
# since a release build links through full LTO by default, which Eddie
# decided on 2026-10-07. The test package_contents checks it.
set(ANTIC_RUNTIME_BITCODE_DIR bitcode)
set(ANTIC_LTO_MODES full)

# DESIGN: clang compiles the runtime for every other target that has a
# sysroot, so that antic links a program for each of them from this host.
# Linux takes the headers of musl, macOS the headers of the Zig release
# that the sysroot holds and Windows the headers of mingw-w64, with the
# triple and the options of tools/target-compile.cmake.
# DESIGN: the runtime and the glue of the runtime archive put every
# function and every datum of an ELF or COFF object into a section of its
# own, so that the link of a program drops the ones it never reaches, as
# --gc-sections and /OPT:REF in src/antic/linker.c do. Eddie decided on
# 2026-10-06 that an executable carries no code it never uses. clang
# splits a Mach-O object per symbol already, and -dead_strip alone gave
# 32.1 percent off hello world, 17.8 off builder, 18.3 off objects, 10.2
# off map_work and 4.3 off mixed_work on macos-arm64 that day. Under --lto
# lld splits the code it generates itself, so the bitcode takes neither
# flag. See the entry on dropped code under "Scope and toolchain" in
# docs/decisions.md.
# DESIGN: the same objects carry the address-significance table, which the
# safe folding of lld reads, so that it folds only what no program compares
# by address. clang writes it for ELF and COFF by default and for Mach-O
# with -faddrsig alone. Eddie decided on 2026-10-08 that every target folds
# in the safe form, see drop_unused in src/antic/linker.c. The LTO of lld
# writes the table for the bitcode itself.
function(antic_runtime_sections out target)
    if(target MATCHES "^macos-")
        set(${out} -faddrsig PARENT_SCOPE)
    else()
        set(${out} -ffunction-sections -fdata-sections PARENT_SCOPE)
    endif()
endfunction()

# Note that the runtime library <name> compiles one object for <target> at
# <level> with the command <argument>..., in the rule whose OUTPUT is
# <output>. The tests runtime_fp_contract and runtime_depfiles read it.
function(antic_runtime_compiled name target level output)
    list(JOIN ARGN " " command)
    set_property(GLOBAL APPEND PROPERTY ANTIC_RUNTIME_COMPILES
        "${name}|${target}/${level}|${command}|${output}")
endfunction()

# The stamps of clang and of the sysroot of <target>, for DEPENDS of a rule
# that compiles C for it. A new pin replaces either one at the same path,
# where the command stays the same, and writes its stamp. <target> names a
# directory of the sysroots, linux-<cpu>-glibc among them, or is empty for
# the stamp of clang alone. A tree of ANTIC_SYSTEM_COMPILER may have none.
function(antic_target_pins out target)
    set(stamps "")
    foreach(stamp IN ITEMS "${ANTIC_CLANG_DIR}/.installed"
            "${ANTIC_SYSROOT_DIR}/.installed/${target}")
        if(EXISTS "${stamp}" AND NOT IS_DIRECTORY "${stamp}")
            list(APPEND stamps "${stamp}")
        endif()
    endforeach()
    set(${out} "${stamps}" PARENT_SCOPE)
endfunction()

# DESIGN: one runtime library per target and level, so that a second root
# can hold the same target at a lower level. The archive that ships holds
# the default level of each target, which antic_cross_runtime builds.
function(antic_cross_runtime_at target triple level root)
    set(objects "")
    set(work "${CMAKE_BINARY_DIR}/cross/${target}-${level}")
    # The level of the library, so that its atomics are one instruction
    # wherever the level has them.
    antic_cpu_march(march "${level}")
    antic_runtime_sections(sections "${target}")
    antic_target_pins(pins "${target}")
    # DESIGN: the objects of an ARM64 runtime align every function at 16
    # bytes, as llc does for every ARM64 object antic writes, so the
    # object link of --lto none and dev mode places the functions of the
    # program and of the runtime alike. The bitcode below keeps the
    # alignment LLVM chooses, since the LTO link stays as it is.
    # run_llc of src/antic/llvm_run.c holds the measurement.
    set(align "")
    if(target MATCHES "arm64")
        set(align -falign-functions=16)
    endif()
    set(out "${root}/lib/${target}/${level}")
    antic_static_library(library_name anti_rt "${target}")
    # The flags and the members of the profile runtime of a coverage tree,
    # both empty in any other. See tools/coverage.cmake.
    antic_coverage_runtime(coverage_flags coverage_members "${target}"
        "${ANTIC_PROFILE_RUNTIME_${target}}")
    set(library "${out}/${library_name}")
    # The compiler names the headers each object includes in a dependency
    # file, so a change of any header rebuilds the objects that read it.
    set(sources ${ANTIC_RUNTIME_SOURCES})
    if(NOT target MATCHES "^windows")
        list(REMOVE_ITEM sources ${ANTIC_RUNTIME_WINDOWS_OBJECTS})
    endif()
    foreach(source IN LISTS sources)
        set(object "${work}/${source}.o")
        set(command "${CMAKE_C_COMPILER}" --target=${triple} -std=c11 -O2
            ${ANTIC_C_WARNINGS} ${sections} ${align}
            "${march}" "-DANTI_CPU_LEVEL_ID=${ANTIC_CPU_ID_${level}}"
            "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." ${ARGN}
            ${coverage_flags} -MMD -MF "${object}.d"
            -c "${PROJECT_SOURCE_DIR}/src/rt/${source}.c" -o "${object}")
        antic_runtime_compiled(anti_rt "${target}" "${level}" "${object}"
            ${command})
        add_custom_command(OUTPUT "${object}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}"
            COMMAND ${command}
            DEPENDS "${PROJECT_SOURCE_DIR}/src/rt/${source}.c" ${pins}
            DEPFILE "${object}.d"
            VERBATIM)
        list(APPEND objects "${object}")
    endforeach()
    # The libm of musl, which the runtime carries for every target, by Q2
    # of "Answers of 2026-11-06". src/native/libm.cmake compiles it.
    antic_libm_objects(libm_objects anti_rt_libm "${target}" "${triple}"
        "${level}" "${work}/libm")
    if(target MATCHES "^windows")
        set(stub "${out}/anti_rt_license_stub.obj")
    else()
        set(stub "${out}/anti_rt_license_stub.o")
    endif()
    set(command "${CMAKE_C_COMPILER}" --target=${triple} -std=c11 -O2
        ${ANTIC_C_WARNINGS} ${sections} ${align}
        "${march}" "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." ${ARGN}
        -MMD -MF "${work}/license_stub.d"
        -c "${PROJECT_SOURCE_DIR}/src/rt/license_stub.c" -o "${stub}")
    antic_runtime_compiled(anti_rt_license_stub "${target}" "${level}"
        "${stub}" ${command})
    add_custom_command(OUTPUT "${stub}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${out}"
        COMMAND ${command}
        DEPENDS "${PROJECT_SOURCE_DIR}/src/rt/license_stub.c" ${pins}
        DEPFILE "${work}/license_stub.d"
        VERBATIM)
    # The stub stays beside the library, never a member of it. `rcs` adds to
    # the archive that stands there and drops no member, so the rule removes
    # the archive first. A source that left the list above then leaves the
    # library as well, and a tree built before holds the bytes of a new one.
    add_custom_command(OUTPUT "${library}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${out}"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${library}"
        COMMAND "${ANTIC_LLVM_AR}" rcs "${library}" ${objects}
            ${libm_objects} ${coverage_members}
        DEPENDS ${objects} ${libm_objects} ${coverage_members}
        VERBATIM)
    # DESIGN: these files of src/rt/ read memory of the program byte by byte or
    # follow the pointers it hands them, and the runtime carries no check of
    # AddressSanitizer: object.c, json_write.c, json.c, json_read.c, hash.c,
    # text.c and utf.c. patterns.c hands memory to PCRE2, which carries none
    # either, and checks it first. A program of
    # --memory-checks therefore links a second object of each file, which
    # clang instruments, before the library. The library then gives none of
    # their symbols, and a read of a freed object is reported, T475 of
    # docs/audit/tests-findings.md. No other program links the objects, so the
    # check costs it nothing. The checks are calls, as those of
    # src/antic/memcheck.h. The objects check neither their own globals nor
    # their own frames, and need no constructor. The frame pointer stays for
    # the walk of a report. The targets are those that carry the runtime of
    # AddressSanitizer, below.
    # DESIGN: every file but object.c is a member of a library, which the
    # linker opens for a program that needs it. json_write.c reads
    # `anti_rt_shapes`, and antic writes that symbol for a program of JSON
    # alone, so as an object it left every other program without a link. A new
    # file that reads memory of the program in a loop of its own goes into
    # the list, T1068 of docs/audit/tests-findings.md. The other files hand it
    # to functions of C, which the runtime of AddressSanitizer checks.
    # patterns.c stands in the glue of anti.regex for every other program, so
    # the linker takes the library before the glue and PCRE2.
    set(checked "")
    if(target MATCHES "^(macos-.*|linux-.*-glibc|windows-x86_64)$")
        set(checked "${out}/anti_rt_object_checks.o")
        set(checked_library "${out}/libanti_rt_checks.a")
        if(target MATCHES "^windows")
            set(checked "${out}/anti_rt_object_checks.obj")
            set(checked_library "${out}/anti_rt_checks.lib")
        endif()
        set(members "")
        foreach(source object json_write json json_read hash text utf
                patterns)
            set(object "${work}/${source}_checks.o")
            if(source STREQUAL "object")
                set(object "${checked}")
            else()
                list(APPEND members "${object}")
            endif()
            set(command "${CMAKE_C_COMPILER}" --target=${triple} -std=c11 -O2
                ${ANTIC_C_WARNINGS} ${sections} ${align}
                "${march}" "-DANTI_CPU_LEVEL_ID=${ANTIC_CPU_ID_${level}}"
                "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." ${ARGN}
                -fsanitize=address -fno-omit-frame-pointer
                -mllvm -asan-globals=0 -mllvm -asan-stack=0
                -mllvm -asan-constructor-kind=none
                -mllvm -asan-instrumentation-with-call-threshold=0
                -isystem "${ANTIC_PCRE2_INCLUDE}"
                ${coverage_flags} -MMD -MF "${work}/${source}_checks.d"
                -c "${PROJECT_SOURCE_DIR}/src/rt/${source}.c" -o "${object}")
            antic_runtime_compiled(anti_rt "${target}" "${level}"
                "${object}" ${command})
            add_custom_command(OUTPUT "${object}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${out}"
                    "${work}"
                COMMAND ${command}
                DEPENDS "${PROJECT_SOURCE_DIR}/src/rt/${source}.c" ${pins}
                DEPFILE "${work}/${source}_checks.d"
                VERBATIM)
        endforeach()
        add_custom_command(OUTPUT "${checked_library}"
            COMMAND "${CMAKE_COMMAND}" -E rm -f "${checked_library}"
            COMMAND "${ANTIC_LLVM_AR}" rcs "${checked_library}" ${members}
            DEPENDS ${members}
            VERBATIM)
        list(APPEND checked "${checked_library}")
    endif()
    # The same sources as bitcode, once per mode of --lto, with the flags
    # of the objects above. The stub stays an object. DESIGN: clang runs
    # in the source tree on the path below it, because bitcode records
    # the path of its source as given and -ffile-prefix-map leaves that
    # name alone. The test no_paths reads every library of the archive.
    # [provisional] DESIGN: the bitcode of a musl target carries the triple
    # antic writes for the target, <arch>-unknown-linux-gnu, and its
    # objects keep -linux-musl. The LTO of lld compiles every module for
    # the triple of the first, the program's, and warned on each module
    # of the runtime whose triple differed. See the entry on the runtime
    # as bitcode under "Compiler behaviour" in docs/decisions.md.
    string(REGEX REPLACE "-musl$" "-gnu" bitcode_triple "${triple}")
    # [provisional] DESIGN: the bitcode of a Windows target carries the
    # msvc triple antic writes for the target, and its objects keep the
    # gnu triple the C compiles for, as the objects of a musl target keep
    # theirs. The LTO of lld warns on each module whose triple differs
    # from the program's. The headers of mingw-w64 refuse the msvc
    # triple, so clang compiles for the gnu one, and then reads its own
    # bitcode as IR and writes it again for the msvc triple. clang warns that the
    # triple of the module is overridden, which is the purpose of the
    # step, so tools/warnings.cmake turns that one warning off there. The
    # IR of the two is
    # one IR: both are COFF of the Win64 convention, and what differs
    # between them, the stack probe and the stubs of the imports, the
    # back end writes from the triple. See the entry on the runtime of a
    # Windows target under "Binary distribution" in docs/decisions.md.
    set(retriple "")
    if(target MATCHES "^windows")
        antic_windows_msvc_triple(retriple "${target}")
    endif()
    # [provisional] DESIGN: the bitcode of a Linux target carries no
    # unwind tables, so its functions are nounwind without uwtable, as
    # "Attributes and metadata" of docs/work-order-llvm-back-end.md gives
    # every Anti function there. Under LTO the program and the runtime
    # are one module, and one function with unwind tables moved the debug
    # CFI of every Anti function into .eh_frame in the link with -g. The
    # link of a symbols archive then laid the program out otherwise than
    # the release link, which symbols_layout_<target> checks. The objects
    # keep the tables, and the C library brings its own.
    set(bitcode_unwind "")
    if(triple MATCHES "-linux-")
        set(bitcode_unwind -fno-asynchronous-unwind-tables -fno-unwind-tables)
    endif()
    set(bitcode_libraries "")
    get_filename_component(library_name "${library}" NAME)
    foreach(mode IN LISTS ANTIC_LTO_MODES)
        set(mode_objects "")
        set(mode_work "${work}/${ANTIC_RUNTIME_BITCODE_DIR}-${mode}")
        set(mode_library
            "${out}/${ANTIC_RUNTIME_BITCODE_DIR}/${mode}/${library_name}")
        set(retriple_commands "")
        if(retriple)
            set(retriple_commands
                COMMAND "${CMAKE_C_COMPILER}" -x ir "--target=${retriple}"
                    -O2 -flto=${mode} ${ANTIC_OVERRIDE_MODULE_WARNINGS}
                    -c "${mode_work}/gnu.o" -o "${mode_work}/msvc.o")
        endif()
        foreach(source IN LISTS sources)
            # [provisional] DESIGN: the members of
            # ANTIC_RUNTIME_WINDOWS_OBJECTS join the bitcode of the runtime
            # as the objects, never as bitcode. Under LTO the start would
            # otherwise take main into itself, where the trace of a program
            # names main, as the expected outputs of the trace tests pin,
            # and the weak printf family would be strong to the LTO of lld,
            # a duplicate of the inline copies of the profile runtime.
            if(source IN_LIST ANTIC_RUNTIME_WINDOWS_OBJECTS)
                list(APPEND mode_objects "${work}/${source}.o")
                continue()
            endif()
            set(object "${mode_work}/${source}.o")
            set(compiled "${object}")
            set(retriple_one "")
            if(retriple)
                set(compiled "${mode_work}/${source}.gnu.o")
                string(REPLACE "${mode_work}/gnu.o" "${compiled}"
                    retriple_one "${retriple_commands}")
                string(REPLACE "${mode_work}/msvc.o" "${object}"
                    retriple_one "${retriple_one}")
            endif()
            # DESIGN: bitcode keeps the path that the compile names, so it
            # is a relative one and no package holds the path of the
            # checkout. The dependency file then holds relative paths too,
            # and the object before the msvc triple where there is one.
            # tools/rule-depfile.cmake writes it for the rule.
            # The step that writes the IR again for the msvc triple
            # compiles no C, so the test reads the compile before it.
            set(command "${CMAKE_C_COMPILER}" --target=${bitcode_triple}
                -std=c11 -O2 -flto=${mode} ${bitcode_unwind}
                ${ANTIC_C_WARNINGS}
                "${march}" "-DANTI_CPU_LEVEL_ID=${ANTIC_CPU_ID_${level}}"
                "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." ${ARGN}
                ${coverage_flags} -MMD -MF "${object}.d"
                -c "src/rt/${source}.c" -o "${compiled}")
            antic_runtime_compiled(anti_rt_bitcode_${mode} "${target}"
                "${level}" "${object}" ${command})
            add_custom_command(OUTPUT "${object}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${mode_work}"
                COMMAND ${command}
                COMMAND "${CMAKE_COMMAND}" "-DDEPFILE=${object}.d"
                    "-DOBJECT=${object}" "-DROOT=${PROJECT_SOURCE_DIR}"
                    -P "${PROJECT_SOURCE_DIR}/tools/rule-depfile.cmake"
                ${retriple_one}
                WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
                DEPENDS "${PROJECT_SOURCE_DIR}/src/rt/${source}.c" ${pins}
                DEPFILE "${object}.d"
                VERBATIM)
            list(APPEND mode_objects "${object}")
        endforeach()
        antic_libm_objects(libm_bitcode anti_rt_libm_bitcode_${mode}
            "${target}" "${bitcode_triple}" "${level}" "${mode_work}/libm"
            MODE ${mode} RETRIPLE "${retriple}")
        list(APPEND mode_objects ${libm_bitcode})
        get_filename_component(mode_out "${mode_library}" DIRECTORY)
        add_custom_command(OUTPUT "${mode_library}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${mode_out}"
            COMMAND "${CMAKE_COMMAND}" -E rm -f "${mode_library}"
            COMMAND "${ANTIC_LLVM_AR}" rcs "${mode_library}" ${mode_objects}
                ${coverage_members}
            DEPENDS ${mode_objects} ${coverage_members}
            VERBATIM)
        list(APPEND bitcode_libraries "${mode_library}")
    endforeach()
    add_custom_target(anti_rt_${target}_${level} ALL
        DEPENDS "${library}" "${stub}" ${checked} ${bitcode_libraries})
    antic_runtime_lib_file("${library}" "${stub}" ${checked}
        ${bitcode_libraries})
    antic_coverage_runtime_objects("${target}" "${level}"
        anti_rt_${target}_${level} ${objects})
endfunction()

function(antic_cross_runtime target triple)
    antic_cpu_levels(levels "${target}")
    foreach(level IN LISTS levels)
        antic_cross_runtime_at("${target}" "${triple}" "${level}"
            "${ANTIC_RUNTIME_DIR}" ${ARGN})
    endforeach()
    antic_faults_runtime("${target}" "${triple}" ${ARGN})
endfunction()

# The resource directory of the C compiler, with its builtins and its
# sanitizer runtimes. The cross builds of the runtime and of the native
# libraries and the tests read it, and the test host_names refuses a
# second question for it.
set(ANTIC_CLANG_RESOURCE_DIR "")
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    execute_process(COMMAND "${CMAKE_C_COMPILER}" -print-resource-dir
        OUTPUT_VARIABLE ANTIC_CLANG_RESOURCE_DIR
        OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    # The runtime of a coverage tree takes the members of the profile
    # runtime of the pinned clang, so ANTIC_PROFILE_RUNTIME_<target> names
    # that file before the cross builds below. It is one file per target,
    # for every level of the target: compiler-rt builds it for the triple
    # alone. Each Linux target takes the build of its own C library, musl
    # or glibc, and both macOS targets the one universal file. The runtime
    # archive carries none of them.
    set(profile_macos-arm64 darwin libclang_rt.profile_osx.a)
    set(profile_macos-x86_64 darwin libclang_rt.profile_osx.a)
    foreach(target linux-x86_64 linux-arm64 linux-x86_64-glibc
            linux-arm64-glibc)
        antic_target_triple(triple "${target}")
        set(profile_${target} "${triple}" libclang_rt.profile.a)
    endforeach()
    set(profile_windows-x86_64 x86_64-pc-windows-msvc clang_rt.profile.lib)
    set(profile_windows-arm64 aarch64-pc-windows-msvc clang_rt.profile.lib)
    foreach(target IN LISTS ANTIC_TARGETS ANTIC_GLIBC_TARGETS)
        set(profile ${profile_${target}})
        list(POP_FRONT profile dir)
        set(ANTIC_PROFILE_RUNTIME_${target} "")
        if(EXISTS "${ANTIC_CLANG_RESOURCE_DIR}/lib/${dir}/${profile}")
            set(ANTIC_PROFILE_RUNTIME_${target}
                "${ANTIC_CLANG_RESOURCE_DIR}/lib/${dir}/${profile}")
        endif()
    endforeach()
endif()

# The two code options that every C library of a Linux target takes, the
# runtime and the native libraries of src/native/ with the glue of
# anti.regex alike, by Q6 of "Answers of 2026-10-24" in docs/decisions.md.
# Empty for any other target.
#
# [provisional] DESIGN: a library of ARM64 Linux names no outline atomics.
# For a triple that names glibc, the bitcode of every Linux target among
# them, the clang driver of a Linux host that finds a GCC of the host adds
# +outline-atomics, where a Mac adds nothing. The runtime then differed by
# host, against the rule that one target's runtime is the same bytes
# whichever host built it, and its atomics at armv8.0 were calls of
# __aarch64_*. The tests runtime_hosts and native_hosts read every library
# and member.
#
# [provisional] DESIGN: a library of Linux keeps the frame record of every
# function that calls another, as every Anti function does on Linux, since
# anti_rt_trace_walk follows the records through the frames. clang omits the
# frame pointer at -O2 on x86_64 Linux, and on a GitHub runner of x86_64 the
# trace stopped at the C main of the runtime. A native library that calls
# back into Anti then stopped the trace at its frame. ARM64 keeps the
# records already, and macOS keeps them on both processors. The tests
# runtime_frames and native_frames read them.
function(antic_linux_code_options out target)
    set(options "")
    if(target MATCHES "^linux-arm64")
        list(APPEND options -mno-outline-atomics)
    endif()
    if(target MATCHES "^linux-")
        list(APPEND options -fno-omit-frame-pointer -momit-leaf-frame-pointer)
    endif()
    set(${out} "${options}" PARENT_SCOPE)
endfunction()

# DESIGN: every compile of the runtime and of a native library of
# src/native/ takes ANTIC_FP_OPTIONS, on all six targets, at every level
# and in the bitcode of the runtime. -ffp-contract=off fuses no multiply
# and add into one instruction, so each gives the same results on every
# target, as antic does, which never fuses them. Eddie decided this by Q7
# of "Answers of 2026-11-01" for the native libraries and by Q1 of
# "Answers of 2026-11-02" for the runtime, in docs/decisions.md. It is no
# warning flag, so tools/warnings.cmake does not hold it. The C that a
# test compiles as the reference of an Anti result takes it as well. The
# tests native_fp_contract and runtime_fp_contract read every compile,
# and names_once refuses the flag spelled in another CMake file.
set(ANTIC_FP_OPTIONS -ffp-contract=off)

# The libm of musl that the runtime of every target carries.
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    include(src/native/libm.cmake)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    foreach(target IN LISTS ANTIC_TARGETS ANTIC_GLIBC_TARGETS)
        set(sysroot "${ANTIC_RUNTIME_DIR}/sysroot/${target}")
        if(NOT EXISTS "${sysroot}")
            continue()
        endif()
        antic_linux_code_options(code_options "${target}")
        antic_target_triple(triple "${target}")
        antic_target_c_options(c_options "${target}" "${sysroot}"
            "${ANTIC_CLANG_RESOURCE_DIR}")
        antic_cross_runtime(${target} ${triple} ${c_options} ${code_options}
            ${ANTIC_FP_OPTIONS})
    endforeach()
endif()

# DESIGN: --memory-checks links the runtime of AddressSanitizer of the
# pinned clang, which the runtime archive carries in lib/<target>/ beside
# the native libraries. macOS takes the dynamic library. The glibc mode of
# Linux takes the static archives, the list of the names they export and
# libunwind.a, which the runtime unwinds the stack with. windows-x86_64
# takes the DLL, its import library and the thunk. compiler-rt builds none
# for windows-arm64, and musl has no AddressSanitizer. The MEMCHECK_ names
# of src/antic/linker.h spell the same files.
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    set(asan_macos-arm64 darwin libclang_rt.asan_osx_dynamic.dylib)
    set(asan_macos-x86_64 darwin libclang_rt.asan_osx_dynamic.dylib)
    foreach(target linux-x86_64-glibc linux-arm64-glibc)
        antic_target_triple(triple "${target}")
        set(asan_${target} "${triple}" libclang_rt.asan.a
            libclang_rt.asan_static.a libclang_rt.asan.a.syms libunwind.a)
    endforeach()
    set(asan_windows-x86_64 x86_64-pc-windows-msvc clang_rt.asan_dynamic.lib
        clang_rt.asan_dynamic.dll clang_rt.asan_dynamic_runtime_thunk.lib)
    foreach(target macos-arm64 macos-x86_64 linux-x86_64-glibc
            linux-arm64-glibc windows-x86_64)
        list(POP_FRONT asan_${target} dir)
        foreach(file IN LISTS asan_${target})
            if(EXISTS "${ANTIC_CLANG_RESOURCE_DIR}/lib/${dir}/${file}")
                file(COPY "${ANTIC_CLANG_RESOURCE_DIR}/lib/${dir}/${file}"
                    DESTINATION "${ANTIC_RUNTIME_DIR}/lib/${target}")
                antic_runtime_lib_file(
                    "${ANTIC_RUNTIME_DIR}/lib/${target}/${file}")
            endif()
        endforeach()
    endforeach()
endif()

# bin/ of the runtime archive: the LLVM tools of tools/llvm-version, which
# antic runs and tools/pack-anti.cmake copies into the package of this
# machine. tools/check-llvm.cmake checks the directory that
# tools/get-llvm.cmake installed, and tools/copy-llvm.cmake copies the
# tools from it.
add_custom_target(llvm_tools ALL
    COMMAND "${CMAKE_COMMAND}" "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
        -P "${PROJECT_SOURCE_DIR}/tools/check-llvm.cmake"
    COMMAND "${CMAKE_COMMAND}" "-DLLVM_BIN=${ANTIC_LLVM_DIR}/bin"
        "-DDEST=${ANTIC_RUNTIME_DIR}/bin"
        -P "${PROJECT_SOURCE_DIR}/tools/copy-llvm.cmake")

# The standard library in src/std/, written as library files into std/ of the
# runtime archive, where antic finds the modules under anti. without -I.
set(ANTIC_STD_MODULES lang mem text os io license regex time fs random json collection args math thread)
set(ANTIC_STD_SOURCE_DIR "${PROJECT_SOURCE_DIR}/src/std/anti")
include(tools/std-modules.cmake)
set(std_files "")
foreach(module IN LISTS ANTIC_STD_MODULES)
    set(output "${ANTIC_RUNTIME_DIR}/std/anti/${module}.antl")
    get_filename_component(output_dir "${output}" DIRECTORY)
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
        COMMAND antic -c --anti-internal -I "${PROJECT_SOURCE_DIR}/src/std"
            -I "${ANTIC_RUNTIME_DIR}/std"
            --license 0BSD --license-text "${PROJECT_SOURCE_DIR}/src/std/LICENSE"
            -o "${output}" "${ANTIC_STD_SOURCE_DIR}/${module}.anti"
        DEPENDS antic "${ANTIC_STD_SOURCE_DIR}/${module}.anti"
            ${std_files}
        VERBATIM)
    list(APPEND std_files "${output}")
endforeach()
add_custom_target(anti_std ALL DEPENDS ${std_files})

# The pre-commit hook of tools/hooks, installed in the checkout.
include(tools/git-hooks.cmake)

enable_testing()
# The directory of the test runners, run_*.cmake, by decision 13 of
# "Decisions of 2026-10-11". tests/ and src/native/ name a runner through
# it alone.
set(ANTIC_RUNNERS "${PROJECT_SOURCE_DIR}/tests/runners")
add_subdirectory(tests)
# The native libraries of the runtime archive and their tests.
add_subdirectory(src/native)
# The names of C that the runtime and the native libraries call, read from
# their finished libraries of every target, so the rule stands after both.
# antic refuses an `export fn` with one of them, by P-11.
get_property(antic_runtime_files GLOBAL PROPERTY ANTIC_RUNTIME_LIB_FILES)
antic_c_names_libraries(antic_c_names_from ${antic_runtime_files})
if(antic_c_names_from)
    antic_c_names_file(antic_c_names)
    set(antic_c_names "${ANTIC_RUNTIME_DIR}/lib/${antic_c_names}")
    set(antic_c_names_list "${CMAKE_BINARY_DIR}/c-names-from.txt")
    list(JOIN antic_c_names_from "\n" text)
    file(GENERATE OUTPUT "${antic_c_names_list}" CONTENT "${text}\n")
    add_custom_command(OUTPUT "${antic_c_names}"
        COMMAND "${CMAKE_COMMAND}"
            "-DREADOBJ=${ANTIC_LLVM_DIR}/bin/llvm-readobj${CMAKE_EXECUTABLE_SUFFIX}"
            "-DLIST=${antic_c_names_list}" "-DOUT=${antic_c_names}"
            -P "${PROJECT_SOURCE_DIR}/tools/c-names.cmake"
        DEPENDS ${antic_c_names_from} "${antic_c_names_list}"
            "${PROJECT_SOURCE_DIR}/tools/c-names.cmake"
            "${PROJECT_SOURCE_DIR}/src/antic/shared.h"
        VERBATIM)
    add_custom_target(anti_rt_c_names ALL DEPENDS "${antic_c_names}")
    # The libraries belong to targets of their own. Without the order two
    # makes would write one library at a time.
    foreach(target IN LISTS ANTIC_TARGETS ANTIC_GLIBC_TARGETS)
        antic_cpu_levels(levels "${target}")
        foreach(level IN LISTS levels)
            if(TARGET anti_rt_${target}_${level})
                add_dependencies(anti_rt_c_names anti_rt_${target}_${level})
            endif()
        endforeach()
        foreach(library IN ITEMS pcre2 miniaudio raylib)
            if(TARGET ${library}_${target})
                add_dependencies(anti_rt_c_names ${library}_${target})
            endif()
        endforeach()
    endforeach()
    antic_runtime_lib_file("${antic_c_names}")
endif()
# The dev objects of every module for every target, after the modules that
# src/native/ adds.
antic_std_add_dev_objects("${ANTIC_RUNTIME_DIR}/std"
    ${ANTIC_STD_MODULES} ${ANTIC_STD_NATIVE_MODULES})
add_dependencies(anti_std_objects anti_std llvm_tools)
foreach(target raylib_module graphics_module)
    if(TARGET ${target})
        add_dependencies(anti_std_objects ${target})
    endif()
endforeach()
# A tree that was built before a module was deleted holds its library file.
antic_std_remove_stale("${ANTIC_RUNTIME_DIR}/std"
    ${ANTIC_STD_MODULES} ${ANTIC_STD_NATIVE_MODULES})
# So does one that was built before a rule of the runtime was deleted.
antic_runtime_lib_finish("${ANTIC_RUNTIME_DIR}" "${ANTIC_RUNTIME_LIB_LIST}")

# The targets and the test environment of a coverage tree, after the last
# directory that instruments a program.
antic_coverage_finish()
# The runtime archive of the fault tests, after every target that writes
# into runtime/.
antic_faults_finish()
